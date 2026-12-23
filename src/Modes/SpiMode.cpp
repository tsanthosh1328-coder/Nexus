#include <Arduino.h>
#include <SPI.h>
#include "SpiMode.h"
#include "../config.h"
#include "../CommandLine.h"
#include "../Platform/PlatformHal.h"

static int currentMosi = PIN_SPI_MOSI;
static int currentMiso = PIN_SPI_MISO;
static int currentSck = PIN_SPI_SCK;
static int currentCs = PIN_SPI_CS;
static int currentClockSpeed = 1000000;
static int currentSpiMode = 0;
static bool currentMsbFirst = true;

using CommandLine::printHexByte;

static uint8_t spiModeConst(int mode) {
  switch (mode) {
    case 1: return SPI_MODE1;
    case 2: return SPI_MODE2;
    case 3: return SPI_MODE3;
    default: return SPI_MODE0;
  }
}

static SPISettings getSpiSettings() {
  return SPISettings(currentClockSpeed, currentMsbFirst ? MSBFIRST : LSBFIRST, spiModeConst(currentSpiMode));
}

static int parseHexBytes(const String& line, uint8_t* out, size_t maxLen, int& invalid) {
  int count = 0;
  invalid = 0;
  int start = 0;
  while (start < (int)line.length()) {
    while (start < (int)line.length() && line[start] == ' ') start++;
    if (start >= (int)line.length()) break;
    int end = start;
    while (end < (int)line.length() && line[end] != ' ') end++;
    String byteStr = line.substring(start, end);
    byteStr.trim();
    if (byteStr.startsWith("0x") || byteStr.startsWith("0X")) {
      byteStr = byteStr.substring(2);
    }
    bool ok = byteStr.length() > 0 && byteStr.length() <= 2;
    for (int i = 0; ok && i < (int)byteStr.length(); i++) {
      if (!isHexadecimalDigit(byteStr[i])) ok = false;
    }
    if (ok && (size_t)count < maxLen) {
      out[count++] = (uint8_t)(strtol(byteStr.c_str(), nullptr, 16) & 0xFF);
    } else if (!ok) {
      Serial.print(F("Skipping invalid hex token: "));
      Serial.println(byteStr);
      invalid++;
    }
    start = end;
  }
  return count;
}

void SpiMode::printConfig() {
  Serial.print(F("SPI:  MOSI="));
  Serial.print(PlatformHal::pinName(currentMosi));
  Serial.print(F(", MISO="));
  Serial.print(PlatformHal::pinName(currentMiso));
  Serial.print(F(", SCK="));
  Serial.print(PlatformHal::pinName(currentSck));
  Serial.print(F(", CS="));
  Serial.print(PlatformHal::pinName(currentCs));
  Serial.print(F(", "));
  Serial.print(currentClockSpeed);
  Serial.print(F(" Hz, MODE"));
  Serial.print(currentSpiMode);
  Serial.print(F(", "));
  Serial.println(currentMsbFirst ? F("MSB") : F("LSB"));
}

static void cmdConfig() {
  Serial.print(F("MOSI pin (current "));
  Serial.print(PlatformHal::pinName(currentMosi));
  Serial.print(F("): "));
  int mosi = PlatformHal::readPin(true);
  if (mosi == -1) return;

  Serial.print(F("MISO pin (current "));
  Serial.print(PlatformHal::pinName(currentMiso));
  Serial.print(F("): "));
  int miso = PlatformHal::readPin();
  if (miso == -1) return;

  Serial.print(F("SCK pin (current "));
  Serial.print(PlatformHal::pinName(currentSck));
  Serial.print(F("): "));
  int sck = PlatformHal::readPin(true);
  if (sck == -1) return;

  Serial.print(F("CS pin (current "));
  Serial.print(PlatformHal::pinName(currentCs));
  Serial.print(F("): "));
  int cs = PlatformHal::readPin(true);
  if (cs == -1) return;

  if (!PlatformHal::isValidSpiPins(mosi, miso, sck, cs)) {
    return;
  }

  Serial.print(F("Clock speed (100000-40000000, current "));
  Serial.print(currentClockSpeed);
  Serial.println(F("): "));
  int speed = CommandLine::readInt(100000, 40000000);
  if (speed == -1) return;

  currentMosi = mosi;
  currentMiso = miso;
  currentSck = sck;
  currentCs = cs;
  currentClockSpeed = speed;

  PlatformHal::spiBegin(currentSck, currentMiso, currentMosi, currentCs);

  Serial.print(F("Config applied for this session. Type 'save' to make it permanent.\nMOSI="));
  Serial.print(PlatformHal::pinName(currentMosi));
  Serial.print(F(", MISO="));
  Serial.print(PlatformHal::pinName(currentMiso));
  Serial.print(F(", SCK="));
  Serial.print(PlatformHal::pinName(currentSck));
  Serial.print(F(", CS="));
  Serial.print(PlatformHal::pinName(currentCs));
  Serial.print(F(", Clock="));
  Serial.println(currentClockSpeed);
}

static void cmdSave() {
  PlatformHal::SpiConfig cfg = {
    currentMosi, currentMiso, currentSck, currentCs, currentClockSpeed,
    currentSpiMode, currentMsbFirst ? 1 : 0
  };
  PlatformHal::saveSpiConfig(cfg);
  Serial.print(F("Config saved: "));
  SpiMode::printConfig();
}

static void cmdMode() {
  Serial.print(F("SPI mode 0-3 (current "));
  Serial.print(currentSpiMode);
  Serial.print(F("): "));
  int mode = CommandLine::readInt(0, 3);
  if (mode == -1) return;

  Serial.print(F("Bit order (MSB/LSB, current "));
  Serial.print(currentMsbFirst ? F("MSB") : F("LSB"));
  Serial.print(F("): "));
  String order = CommandLine::readInput();
  if (CommandLine::isAbortCommand(order)) return;
  order.trim();
  order.toUpperCase();
  if (order == "MSB" || order == "M") currentMsbFirst = true;
  else if (order == "LSB" || order == "L") currentMsbFirst = false;
  else {
    Serial.println(F("Invalid bit order. Use MSB or LSB."));
    return;
  }

  currentSpiMode = mode;
  Serial.print(F("Applied: MODE"));
  Serial.print(currentSpiMode);
  Serial.print(F(", "));
  Serial.println(currentMsbFirst ? F("MSB first") : F("LSB first"));
}

static void cmdTransfer() {
  Serial.print(F("Hex bytes to transfer (space-separated, e.g. 9F 00 00 00): "));
  String line = CommandLine::readInput();
  if (CommandLine::isAbortCommand(line)) return;

  uint8_t tx[128];
  uint8_t rx[128];
  int invalid = 0;
  int count = parseHexBytes(line, tx, sizeof(tx), invalid);
  if (count == 0) {
    Serial.println(F("No valid bytes to transfer."));
    return;
  }

  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  for (int i = 0; i < count; i++) {
    rx[i] = SPI.transfer(tx[i]);
  }
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();

  Serial.print(F("TX: "));
  for (int i = 0; i < count; i++) { printHexByte(tx[i]); Serial.print(' '); }
  Serial.println();
  Serial.print(F("RX: "));
  for (int i = 0; i < count; i++) { printHexByte(rx[i]); Serial.print(' '); }
  Serial.println();
}

static void cmdWrite() {
  Serial.print(F("Hex bytes to write (space-separated, e.g. 06 02 00): "));
  String line = CommandLine::readInput();
  if (CommandLine::isAbortCommand(line)) return;

  uint8_t tx[128];
  int invalid = 0;
  int count = parseHexBytes(line, tx, sizeof(tx), invalid);
  if (count == 0) {
    Serial.println(F("No valid bytes to write."));
    return;
  }

  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  for (int i = 0; i < count; i++) {
    SPI.transfer(tx[i]);
  }
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();

  Serial.print(F("Wrote "));
  Serial.print(count);
  Serial.println(F(" byte(s)."));
}

static void cmdRead() {
  Serial.print(F("Number of bytes (1-256): "));
  int count = CommandLine::readInt(1, 256);
  if (count == -1) return;

  Serial.print(F("Dummy byte hex (default 00): "));
  String line = CommandLine::readInput();
  if (CommandLine::isAbortCommand(line)) return;
  line.trim();
  uint8_t dummy = 0x00;
  if (line.length() > 0) {
    int invalid = 0;
    if (parseHexBytes(line, &dummy, 1, invalid) == 0) return;
  }

  static uint8_t rx[256];
  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  for (int i = 0; i < count; i++) {
    rx[i] = SPI.transfer(dummy);
  }
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();

  for (int i = 0; i < count; i += 16) {
    printHexByte((uint8_t)i);
    Serial.print(F(": "));
    for (int j = 0; j < 16; j++) {
      if (i + j < count) { printHexByte(rx[i + j]); Serial.print(' '); }
      else Serial.print(F("   "));
      if (j == 7) Serial.print(' ');
    }
    Serial.print(F(" "));
    for (int j = 0; j < 16 && i + j < count; j++) {
      uint8_t b = rx[i + j];
      Serial.print((b >= 32 && b <= 126) ? (char)b : '.');
    }
    Serial.println();
  }
}

struct SpiEvent {
  uint8_t mosi;
  uint8_t miso;
  uint8_t type; // 0 = data, 1 = start, 2 = stop
};

static const uint16_t SPI_SNIFF_BUF_SIZE = 256;
static volatile SpiEvent sniffBuf[SPI_SNIFF_BUF_SIZE];
static volatile uint16_t sniffHead = 0;
static volatile uint16_t sniffTail = 0;
static volatile uint32_t sniffDropped = 0;

static volatile uint8_t sniffMosiAccum = 0;
static volatile uint8_t sniffMisoAccum = 0;
static volatile int sniffBitCount = 0;
static volatile bool sniffTransactionActive = false;

static inline __attribute__((always_inline)) void pushSpiEvent(uint8_t mosi, uint8_t miso, uint8_t type) {
  uint16_t head = sniffHead;
  uint16_t next = (head + 1) & (SPI_SNIFF_BUF_SIZE - 1);
  if (next == sniffTail) {
    sniffDropped = sniffDropped + 1;
    return;
  }
  sniffBuf[head].mosi = mosi;
  sniffBuf[head].miso = miso;
  sniffBuf[head].type = type;
  sniffHead = next;
}

static void IRAM_ATTR sniffSckRising() {
  if (!sniffTransactionActive) return;
  int mosi = PlatformHal::fastDigitalRead(currentMosi) ? 1 : 0;
  int miso = PlatformHal::fastDigitalRead(currentMiso) ? 1 : 0;
  sniffMosiAccum = (sniffMosiAccum << 1) | mosi;
  sniffMisoAccum = (sniffMisoAccum << 1) | miso;
  sniffBitCount = sniffBitCount + 1;
  if (sniffBitCount == 8) {
    pushSpiEvent(sniffMosiAccum, sniffMisoAccum, 0);
    sniffBitCount = 0;
    sniffMosiAccum = 0;
    sniffMisoAccum = 0;
  }
}

static void IRAM_ATTR sniffCsChange() {
  int cs = PlatformHal::fastDigitalRead(currentCs);
  sniffBitCount = 0;
  sniffMosiAccum = 0;
  sniffMisoAccum = 0;
  if (cs == LOW) {
    sniffTransactionActive = true;
    pushSpiEvent(0, 0, 1);
  } else {
    sniffTransactionActive = false;
    pushSpiEvent(0, 0, 2);
  }
}

static void cmdSniff() {
  Serial.print(F("SPI Sniffing on MOSI=GPIO"));
  Serial.print(currentMosi);
  Serial.print(F(", MISO=GPIO"));
  Serial.print(currentMiso);
  Serial.print(F(", SCK=GPIO"));
  Serial.print(currentSck);
  Serial.print(F(", CS=GPIO"));
  Serial.println(currentCs);
  Serial.println(F("NOTE: Buffered (256 events); very fast bursts may still drop events."));

  SPI.end();

  pinMode(currentMosi, INPUT);
  pinMode(currentMiso, INPUT);
  pinMode(currentSck, INPUT);
  pinMode(currentCs, INPUT);

  sniffTransactionActive = false;
  sniffBitCount = 0;
  sniffMosiAccum = 0;
  sniffMisoAccum = 0;
  sniffHead = 0;
  sniffTail = 0;
  sniffDropped = 0;

  attachInterrupt(digitalPinToInterrupt(currentSck), sniffSckRising, RISING);
  attachInterrupt(digitalPinToInterrupt(currentCs), sniffCsChange, CHANGE);

  Serial.println(F("╔══════════════════════════════════════════════╗"));
  Serial.println(F("║ Waiting for SPI traffic...                   ║"));
  Serial.println(F("╚══════════════════════════════════════════════╝"));

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    bool drained = false;
    while (sniffTail != sniffHead) {
      drained = true;
      uint16_t tail = sniffTail;
      uint8_t mosiVal = sniffBuf[tail].mosi;
      uint8_t misoVal = sniffBuf[tail].miso;
      uint8_t type = sniffBuf[tail].type;
      sniffTail = (tail + 1) & (SPI_SNIFF_BUF_SIZE - 1);

      if (type == 1) {
        Serial.println(F("[START]"));
      } else if (type == 2) {
        Serial.println(F("[STOP]"));
      } else {
        Serial.print(F("MOSI: 0x"));
        printHexByte(mosiVal);
        Serial.print(F("  MISO: 0x"));
        printHexByte(misoVal);
        Serial.println();
      }
    }
    if (!drained) {
      delay(1);
    }
  }

  detachInterrupt(digitalPinToInterrupt(currentSck));
  detachInterrupt(digitalPinToInterrupt(currentCs));
  noInterrupts();
  uint32_t dropped = sniffDropped;
  interrupts();
  if (dropped > 0) {
    Serial.print(F("Dropped events: "));
    Serial.println(dropped);
  }
  PlatformHal::spiBegin(currentSck, currentMiso, currentMosi, currentCs);
}

static void printSpiHelp() {
  Serial.println(F("╔══════════════╦════════════════════════════════════╗"));
  Serial.println(F("║           NEXUS - SPI                             ║"));
  Serial.println(F("╠══════════════╬════════════════════════════════════╣"));
  Serial.println(F("║ config       ║ Configure SPI pins and speed       ║"));
  Serial.println(F("║ mode         ║ Set SPI mode (0-3) & bit order     ║"));
  Serial.println(F("║ save         ║ Save config to flash (persistent)  ║"));
  Serial.println(F("║ transfer     ║ Full-duplex hex transfer (TX/RX)   ║"));
  Serial.println(F("║ read         ║ Read bytes with dummy clock-out    ║"));
  Serial.println(F("║ write        ║ Write hex bytes to SPI             ║"));
  Serial.println(F("║ sniff        ║ Sniff SPI bus traffic              ║"));
  Serial.println(F("╚══════════════╩════════════════════════════════════╝"));
}

void SpiMode::begin() {
  PlatformHal::SpiConfig cfg;
  if (PlatformHal::loadSpiConfig(cfg)) {
    if (PlatformHal::isSafeNvsPin(cfg.mosi, true) && PlatformHal::isSafeNvsPin(cfg.miso) &&
        PlatformHal::isSafeNvsPin(cfg.sck, true) && PlatformHal::isSafeNvsPin(cfg.cs, true) &&
        PlatformHal::isValidSpiPins(cfg.mosi, cfg.miso, cfg.sck, cfg.cs) &&
        cfg.clockSpeed >= 100000 && cfg.clockSpeed <= 40000000 &&
        cfg.mode >= 0 && cfg.mode <= 3) {
      currentMosi = cfg.mosi;
      currentMiso = cfg.miso;
      currentSck = cfg.sck;
      currentCs = cfg.cs;
      currentClockSpeed = cfg.clockSpeed;
      currentSpiMode = cfg.mode;
      currentMsbFirst = (cfg.msbFirst != 0);
    } else {
      Serial.println(F("[SPI] Invalid saved config; using defaults."));
    }
  }
  PlatformHal::spiBegin(currentSck, currentMiso, currentMosi, currentCs);
}

void SpiMode::handle(const String& cmd) {
  String command = cmd;
  command.trim();

  if (command == "help") {
    printSpiHelp();
  } else if (command == "config") {
    cmdConfig();
  } else if (command == "mode") {
    cmdMode();
  } else if (command == "save") {
    cmdSave();
  } else if (command == "transfer") {
    cmdTransfer();
  } else if (command == "read") {
    cmdRead();
  } else if (command == "write") {
    cmdWrite();
  } else if (command == "sniff") {
    cmdSniff();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[SPI] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
