#include <Arduino.h>
#include "AdcMode.h"
#include "../CommandLine.h"
#include "../Platform/PlatformHal.h"

static void printAdcHelp() {
  Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
  Serial.println(F("║           NEXUS - ADC                        ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ read         ║ Read raw value & voltage (mV) ║"));
  Serial.println(F("║ monitor      ║ Stream pin with min/max/avg   ║"));
  Serial.println(F("║ scan         ║ Read all ADC-capable pins     ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
}

static void printVoltage(uint32_t mv) {
  Serial.print(mv);
  Serial.print(F(" mV ("));
  Serial.print(mv / 1000);
  Serial.print('.');
  uint32_t frac = mv % 1000;
  if (frac < 100) Serial.print('0');
  if (frac < 10) Serial.print('0');
  Serial.print(frac);
  Serial.print(F(" V)"));
}

static void cmdRead() {
  Serial.print(F("ADC pin: "));
  int pin = PlatformHal::readAdcPin();
  if (pin == -1) return;

  int raw = PlatformHal::readAdcRaw(pin);
  uint32_t mv = PlatformHal::readAdcMillivolts(pin);

  Serial.print(PlatformHal::pinName(pin));
  Serial.print(F(": raw="));
  Serial.print(raw);
  Serial.print(F("  "));
  printVoltage(mv);
  Serial.println();
}

static void cmdMonitor() {
  Serial.print(F("ADC pin: "));
  int pin = PlatformHal::readAdcPin();
  if (pin == -1) return;

  Serial.print(F("Poll interval (ms, 10-60000): "));
  int interval = CommandLine::readInt(10, 60000);
  if (interval == -1) return;

  String name = PlatformHal::pinName(pin);
  Serial.print(F("Monitoring "));
  Serial.print(name);
  Serial.println(F(". Press any key to stop."));

  uint32_t minMv = UINT32_MAX;
  uint32_t maxMv = 0;
  uint64_t sumMv = 0;
  uint32_t samples = 0;

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    int raw = PlatformHal::readAdcRaw(pin);
    uint32_t mv = PlatformHal::readAdcMillivolts(pin);
    if (mv < minMv) minMv = mv;
    if (mv > maxMv) maxMv = mv;
    sumMv += mv;
    samples++;

    Serial.print(millis());
    Serial.print(F(" ms - "));
    Serial.print(name);
    Serial.print(F(": raw="));
    Serial.print(raw);
    Serial.print(F("  "));
    printVoltage(mv);
    Serial.println();

    unsigned long start = millis();
    while (millis() - start < (unsigned long)interval) {
      if (Serial.available()) break;
      delay(10);
    }
  }

  if (samples > 0) {
    Serial.print(F("Summary ("));
    Serial.print(samples);
    Serial.print(F(" samples): min="));
    Serial.print(minMv);
    Serial.print(F(" mV, max="));
    Serial.print(maxMv);
    Serial.print(F(" mV, avg="));
    Serial.print((uint32_t)(sumMv / samples));
    Serial.println(F(" mV"));
  }
}

static void cmdScan() {
  size_t count = 0;
  const int* pins = PlatformHal::adcPins(count);
  const int COL1 = 14;
  const int COL2 = 12;
  const int COL3 = 20;

  Serial.println(F("╔══════════════╦════════════╦════════════════════╗"));
  Serial.println(F("║ PIN          ║ RAW        ║ VOLTAGE            ║"));
  Serial.println(F("╠══════════════╬════════════╬════════════════════╣"));

  for (size_t i = 0; i < count; i++) {
    int pin = pins[i];
    int raw = PlatformHal::readAdcRaw(pin);
    uint32_t mv = PlatformHal::readAdcMillivolts(pin);

    String pinStr = PlatformHal::pinName(pin);
    Serial.print(F("║ "));
    Serial.print(pinStr);
    for (int j = pinStr.length(); j < COL1 - 1; j++) Serial.print(' ');
    Serial.print(F("║ "));

    String rawStr = String(raw);
    Serial.print(rawStr);
    for (int j = rawStr.length(); j < COL2 - 1; j++) Serial.print(' ');
    Serial.print(F("║ "));

    String mvStr = String(mv) + " mV";
    Serial.print(mvStr);
    for (int j = mvStr.length(); j < COL3 - 1; j++) Serial.print(' ');
    Serial.println(F("║"));
  }

  Serial.println(F("╚══════════════╩════════════╩════════════════════╝"));
}

void AdcMode::handle(const String& cmd) {
  String command = cmd;
  command.trim();

  if (command == "help") {
    printAdcHelp();
  } else if (command == "read") {
    cmdRead();
  } else if (command == "monitor") {
    cmdMonitor();
  } else if (command == "scan") {
    cmdScan();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[ADC] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
