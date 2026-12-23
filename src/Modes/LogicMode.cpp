#include <Arduino.h>
#include "LogicMode.h"
#include "../CommandLine.h"
#include "../Platform/PlatformHal.h"

static constexpr int MAX_CHANNELS = 4;
static constexpr int MAX_SAMPLES = 1024;
static constexpr uint64_t MAX_IRQ_MASK_US = 10000ULL;

enum class TriggerMode : uint8_t { none, rising, falling, high, low };

static int channelPins[MAX_CHANNELS] = {PIN_DIO_DEFAULT, 0, 0, 0};
static int channelCount = 1;
static int sampleCount = 256;
static uint32_t sampleIntervalUs = 100; // 10 kHz default
static int triggerChannel = 0;
static TriggerMode triggerMode = TriggerMode::none;
static int triggerTimeoutMs = 5000;

static uint8_t captureBuf[MAX_SAMPLES];
static int capturedCount = 0;
static uint32_t capturedElapsedUs = 0;

static const char* triggerLabel(TriggerMode mode) {
  switch (mode) {
    case TriggerMode::rising: return "RISING";
    case TriggerMode::falling: return "FALLING";
    case TriggerMode::high: return "HIGH";
    case TriggerMode::low: return "LOW";
    default: return "NONE";
  }
}

static void printLogicHelp() {
  Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
  Serial.println(F("║          NEXUS - LOGIC                       ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ config       ║ Channels, rate, samples, trig ║"));
  Serial.println(F("║ status       ║ Show current capture config   ║"));
  Serial.println(F("║ capture      ║ Wait for trigger & capture    ║"));
  Serial.println(F("║ stats        ║ Edges, duty, freq, pulse min  ║"));
  Serial.println(F("║ dump         ║ Print ASCII waveform          ║"));
  Serial.println(F("║ csv          ║ Export capture as CSV         ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
}

static void cmdStatus() {
  Serial.print(F("Channels ("));
  Serial.print(channelCount);
  Serial.print(F("): "));
  for (int i = 0; i < channelCount; i++) {
    if (i > 0) Serial.print(F(", "));
    Serial.print(F("CH"));
    Serial.print(i);
    Serial.print('=');
    Serial.print(PlatformHal::pinName(channelPins[i]));
  }
  Serial.println();
  Serial.print(F("Samples: "));
  Serial.print(sampleCount);
  Serial.print(F(", Interval: "));
  Serial.print(sampleIntervalUs);
  Serial.print(F(" us ("));
  Serial.print(1000000UL / sampleIntervalUs);
  Serial.println(F(" Hz)"));
  Serial.print(F("Trigger: "));
  Serial.print(triggerLabel(triggerMode));
  if (triggerMode != TriggerMode::none) {
    Serial.print(F(" on CH"));
    Serial.print(triggerChannel);
    Serial.print(F(" ("));
    Serial.print(PlatformHal::pinName(channelPins[triggerChannel]));
    Serial.print(F("), timeout "));
    Serial.print(triggerTimeoutMs);
    Serial.print(F(" ms"));
  }
  Serial.println();
  Serial.print(F("Last capture: "));
  Serial.print(capturedCount);
  Serial.println(F(" sample(s)"));
}

static void cmdConfig() {
  Serial.print(F("Number of channels (1-4): "));
  int n = CommandLine::readInt(1, MAX_CHANNELS);
  if (n == -1) return;

  int pins[MAX_CHANNELS];
  for (int i = 0; i < n; i++) {
    Serial.print(F("CH"));
    Serial.print(i);
    Serial.print(F(" pin: "));
    int p = PlatformHal::readPin(false);
    if (p == -1) return;
    pins[i] = p;
  }

  Serial.print(F("Sample count (16-1024): "));
  int samples = CommandLine::readInt(16, MAX_SAMPLES);
  if (samples == -1) return;

  Serial.print(F("Sample rate Hz (100-100000): "));
  int rate = CommandLine::readInt(100, 100000);
  if (rate == -1) return;

  Serial.print(F("Trigger (NONE/RISING/FALLING/HIGH/LOW): "));
  String trig = CommandLine::readInput();
  if (CommandLine::isAbortCommand(trig)) return;
  trig.trim();
  trig.toUpperCase();

  TriggerMode mode = TriggerMode::none;
  if (trig == "NONE" || trig == "N") mode = TriggerMode::none;
  else if (trig == "RISING" || trig == "R") mode = TriggerMode::rising;
  else if (trig == "FALLING" || trig == "F") mode = TriggerMode::falling;
  else if (trig == "HIGH" || trig == "H") mode = TriggerMode::high;
  else if (trig == "LOW" || trig == "L") mode = TriggerMode::low;
  else {
    Serial.println(F("Invalid trigger."));
    return;
  }

  int tCh = 0;
  int tMs = triggerTimeoutMs;
  if (mode != TriggerMode::none) {
    if (n > 1) {
      Serial.print(F("Trigger channel (0-"));
      Serial.print(n - 1);
      Serial.print(F("): "));
      tCh = CommandLine::readInt(0, n - 1);
      if (tCh == -1) return;
    }
    Serial.print(F("Trigger timeout ms (100-30000): "));
    tMs = CommandLine::readInt(100, 30000);
    if (tMs == -1) return;
  }

  channelCount = n;
  for (int i = 0; i < n; i++) channelPins[i] = pins[i];
  sampleCount = samples;
  sampleIntervalUs = 1000000UL / (uint32_t)rate;
  triggerMode = mode;
  triggerChannel = tCh;
  triggerTimeoutMs = tMs;
  capturedCount = 0;
  cmdStatus();
}

static bool waitForTrigger() {
  if (triggerMode == TriggerMode::none) return true;

  int tPin = channelPins[triggerChannel];
  int prev = PlatformHal::fastDigitalRead(tPin);
  unsigned long start = millis();

  Serial.print(F("Armed on CH"));
  Serial.print(triggerChannel);
  Serial.print(F(" ("));
  Serial.print(triggerLabel(triggerMode));
  Serial.println(F("). Press any key to abort."));

  while (millis() - start < (unsigned long)triggerTimeoutMs) {
    if (Serial.available()) {
      Serial.read();
      Serial.println(F("Aborted."));
      return false;
    }
    int cur = PlatformHal::fastDigitalRead(tPin);
    if ((triggerMode == TriggerMode::rising && prev == 0 && cur == 1) ||
        (triggerMode == TriggerMode::falling && prev == 1 && cur == 0) ||
        (triggerMode == TriggerMode::high && cur == 1) ||
        (triggerMode == TriggerMode::low && cur == 0)) {
      return true;
    }
    prev = cur;
  }

  Serial.println(F("Trigger timeout."));
  return false;
}

static void cmdCapture() {
  for (int i = 0; i < channelCount; i++) {
    pinMode(channelPins[i], INPUT);
  }
  if (!waitForTrigger()) return;

  const uint32_t interval = sampleIntervalUs;
  const bool maskIrq = ((uint64_t)sampleCount * interval) <= MAX_IRQ_MASK_US;
  const uint32_t t0 = micros();
  uint32_t nextTick = t0;

  if (maskIrq) noInterrupts();
  for (int i = 0; i < sampleCount; i++) {
    uint8_t val = 0;
    for (int ch = 0; ch < channelCount; ch++) {
      if (PlatformHal::fastDigitalRead(channelPins[ch])) {
        val |= (1U << ch);
      }
    }
    captureBuf[i] = val;
    nextTick += interval;
    while ((int32_t)(micros() - nextTick) < 0) {
      if (!maskIrq) {
        if (Serial.available()) {
          // allow early abort of long captures
          Serial.read();
          capturedCount = i + 1;
          capturedElapsedUs = micros() - t0;
          Serial.print(F("Capture stopped early at "));
          Serial.print(capturedCount);
          Serial.println(F(" sample(s)."));
          return;
        }
        // Yield & feed task watchdog when waiting >2 ms between samples
        if ((int32_t)(nextTick - micros()) > 2000) {
          delay(1);
        }
      }
    }
  }
  const uint32_t t1 = micros();
  if (maskIrq) interrupts();

  capturedCount = sampleCount;
  capturedElapsedUs = t1 - t0;

  Serial.print(F("Captured "));
  Serial.print(capturedCount);
  Serial.print(F(" samples in "));
  Serial.print(capturedElapsedUs);
  Serial.print(F(" us (eff. "));
  if (capturedElapsedUs > 0) {
    Serial.print((uint32_t)((uint64_t)capturedCount * 1000000ULL / capturedElapsedUs));
  } else {
    Serial.print(0);
  }
  Serial.println(F(" Hz). Use 'dump', 'stats', or 'csv'."));
}

static void cmdStats() {
  if (capturedCount == 0) {
    Serial.println(F("No capture data. Run 'capture' first."));
    return;
  }
  uint32_t stepUs = capturedCount > 1 ? (capturedElapsedUs / (uint32_t)capturedCount) : sampleIntervalUs;
  for (int ch = 0; ch < channelCount; ch++) {
    int highCount = 0;
    int rising = 0;
    int falling = 0;
    int prev = (captureBuf[0] >> ch) & 1;
    int runLen = 1;
    int minHigh = capturedCount + 1;
    int minLow = capturedCount + 1;

    if (prev) highCount++;
    for (int i = 1; i < capturedCount; i++) {
      int cur = (captureBuf[i] >> ch) & 1;
      if (cur) highCount++;
      if (cur == prev) {
        runLen++;
      } else {
        if (prev) {
          falling++;
          if (runLen < minHigh) minHigh = runLen;
        } else {
          rising++;
          if (runLen < minLow) minLow = runLen;
        }
        prev = cur;
        runLen = 1;
      }
    }
    if (prev) {
      if (runLen < minHigh) minHigh = runLen;
    } else {
      if (runLen < minLow) minLow = runLen;
    }

    uint32_t dutyPct = ((uint32_t)highCount * 100U) / (uint32_t)capturedCount;
    Serial.print(F("CH"));
    Serial.print(ch);
    Serial.print(F(" ("));
    Serial.print(PlatformHal::pinName(channelPins[ch]));
    Serial.print(F("): duty="));
    Serial.print(dutyPct);
    Serial.print(F("%, rise="));
    Serial.print(rising);
    Serial.print(F(", fall="));
    Serial.print(falling);
    if (rising > 0 && capturedElapsedUs > 0) {
      Serial.print(F(", ~freq="));
      Serial.print((uint32_t)((uint64_t)rising * 1000000ULL / capturedElapsedUs));
      Serial.print(F(" Hz"));
    }
    if (minHigh <= capturedCount) {
      Serial.print(F(", minH="));
      Serial.print((uint32_t)minHigh * stepUs);
      Serial.print(F("us"));
    }
    if (minLow <= capturedCount) {
      Serial.print(F(", minL="));
      Serial.print((uint32_t)minLow * stepUs);
      Serial.print(F("us"));
    }
    Serial.println();
  }
}

static void cmdDump() {
  if (capturedCount == 0) {
    Serial.println(F("No capture data. Run 'capture' first."));
    return;
  }
  const int width = 64;
  for (int offset = 0; offset < capturedCount; offset += width) {
    int end = offset + width;
    if (end > capturedCount) end = capturedCount;
    Serial.print(F("Samples "));
    Serial.print(offset);
    Serial.print('-');
    Serial.println(end - 1);

    for (int ch = 0; ch < channelCount; ch++) {
      Serial.print(F("CH"));
      Serial.print(ch);
      Serial.print(F(" | "));
      for (int i = offset; i < end; i++) {
        Serial.print(((captureBuf[i] >> ch) & 1) ? '#' : '_');
      }
      Serial.println();
    }
  }
}

static void cmdCsv() {
  if (capturedCount == 0) {
    Serial.println(F("No capture data. Run 'capture' first."));
    return;
  }
  Serial.print(F("time_us"));
  for (int ch = 0; ch < channelCount; ch++) {
    Serial.print(F(",CH"));
    Serial.print(ch);
  }
  Serial.println();

  uint32_t stepUs = capturedCount > 1 ? (capturedElapsedUs / (uint32_t)capturedCount) : sampleIntervalUs;
  for (int i = 0; i < capturedCount; i++) {
    Serial.print((uint32_t)i * stepUs);
    for (int ch = 0; ch < channelCount; ch++) {
      Serial.print(',');
      Serial.print((captureBuf[i] >> ch) & 1);
    }
    Serial.println();
  }
}

void LogicMode::handle(const String& cmd) {
  String command = cmd;
  command.trim();

  if (command == "help") {
    printLogicHelp();
  } else if (command == "config") {
    cmdConfig();
  } else if (command == "status") {
    cmdStatus();
  } else if (command == "capture") {
    cmdCapture();
  } else if (command == "stats") {
    cmdStats();
  } else if (command == "dump") {
    cmdDump();
  } else if (command == "csv") {
    cmdCsv();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[LOGIC] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
