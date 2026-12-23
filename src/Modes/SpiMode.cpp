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
using CommandLine::parseHexBytes;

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

void SpiMode::releasePins() {
  SPI.end();
  pinMode(currentMosi, INPUT);
  pinMode(currentMiso, INPUT);
  pinMode(currentSck, INPUT);
  pinMode(currentCs, INPUT);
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

enum class SpiEventType : uint8_t { data = 0, start = 1, stop = 2 };

struct SpiEvent {
  uint8_t mosi;
  uint8_t miso;
  SpiEventType type;
};

static constexpr uint16_t SPI_SNIFF_BUF_SIZE = 256;
static volatile SpiEvent sniffBuf[SPI_SNIFF_BUF_SIZE];
static volatile uint16_t sniffHead = 0;
static volatile uint16_t sniffTail = 0;
static volatile uint32_t sniffDropped = 0;

static volatile uint8_t sniffMosiAccum = 0;
static volatile uint8_t sniffMisoAccum = 0;
static volatile int sniffBitCount = 0;
static volatile bool sniffTransactionActive = false;

static inline __attribute__((always_inline)) void pushSpiEvent(uint8_t mosi, uint8_t miso, SpiEventType type) {
  uint16_t head = __atomic_load_n(&sniffHead, __ATOMIC_RELAXED);
  uint16_t tail = __atomic_load_n(&sniffTail, __ATOMIC_ACQUIRE);
  uint16_t next = (head + 1) & (SPI_SNIFF_BUF_SIZE - 1);
  if (next == tail) {
    sniffDropped = sniffDropped + 1;
    return;
  }
  sniffBuf[head].mosi = mosi;
  sniffBuf[head].miso = miso;
  sniffBuf[head].type = type;
  __atomic_store_n(&sniffHead, next, __ATOMIC_RELEASE);
}

static void IRAM_ATTR sniffSckRising() {
  if (!sniffTransactionActive) return;
  int mosi = PlatformHal::fastDigitalRead(currentMosi) ? 1 : 0;
  int miso = PlatformHal::fastDigitalRead(currentMiso) ? 1 : 0;
  sniffMosiAccum = (sniffMosiAccum << 1) | mosi;
  sniffMisoAccum = (sniffMisoAccum << 1) | miso;
  sniffBitCount = sniffBitCount + 1;
  if (sniffBitCount == 8) {
    pushSpiEvent(sniffMosiAccum, sniffMisoAccum, SpiEventType::data);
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
    pushSpiEvent(0, 0, SpiEventType::start);
  } else {
    sniffTransactionActive = false;
    pushSpiEvent(0, 0, SpiEventType::stop);
  }
}

static void cmdSniff() {
  int sckIrq = digitalPinToInterrupt(currentSck);
  int csIrq = digitalPinToInterrupt(currentCs);
  if (sckIrq == NOT_AN_INTERRUPT || csIrq == NOT_AN_INTERRUPT) {
    Serial.println(F("Error: Configured SCK/CS pins do not support interrupts."));
    return;
  }

  Serial.print(F("SPI Sniffing on MOSI="));
  Serial.print(PlatformHal::pinName(currentMosi));
  Serial.print(F(", MISO="));
  Serial.print(PlatformHal::pinName(currentMiso));
  Serial.print(F(", SCK="));
  Serial.print(PlatformHal::pinName(currentSck));
  Serial.print(F(", CS="));
  Serial.println(PlatformHal::pinName(currentCs));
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

  attachInterrupt(sckIrq, sniffSckRising, RISING);
  attachInterrupt(csIrq, sniffCsChange, CHANGE);

  Serial.println(F("╔══════════════════════════════════════════════╗"));
  Serial.println(F("║ Waiting for SPI traffic...                   ║"));
  Serial.println(F("╚══════════════════════════════════════════════╝"));

  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    bool drained = false;
    while (__atomic_load_n(&sniffTail, __ATOMIC_RELAXED) !=
           __atomic_load_n(&sniffHead, __ATOMIC_ACQUIRE)) {
      drained = true;
      uint16_t tail = __atomic_load_n(&sniffTail, __ATOMIC_RELAXED);
      uint8_t mosiVal = sniffBuf[tail].mosi;
      uint8_t misoVal = sniffBuf[tail].miso;
      SpiEventType type = sniffBuf[tail].type;
      __atomic_store_n(&sniffTail, (uint16_t)((tail + 1) & (SPI_SNIFF_BUF_SIZE - 1)), __ATOMIC_RELEASE);

      if (type == SpiEventType::start) {
        Serial.println(F("[START]"));
      } else if (type == SpiEventType::stop) {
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

  detachInterrupt(sckIrq);
  detachInterrupt(csIrq);
  noInterrupts();
  uint32_t dropped = sniffDropped;
  interrupts();
  if (dropped > 0) {
    Serial.print(F("Dropped events: "));
    Serial.println(dropped);
  }
  PlatformHal::spiBegin(currentSck, currentMiso, currentMosi, currentCs);
}

static constexpr uint8_t kFlashCmdWren   = 0x06;
static constexpr uint8_t kFlashCmdRdsr1  = 0x05;
static constexpr uint8_t kFlashCmdRdsr2  = 0x35;
static constexpr uint8_t kFlashCmdRead   = 0x03;
static constexpr uint8_t kFlashCmdPp     = 0x02;
static constexpr uint8_t kFlashCmdErase4k = 0x20;
static constexpr uint8_t kFlashCmdJedec  = 0x9F;
static constexpr uint32_t kFlashPageSize = 256U;
static constexpr uint32_t kFlashMaxAddr  = 0x1000000U;

static uint8_t flashReadStatus(uint8_t cmd) {
  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  SPI.transfer(cmd);
  uint8_t sr = SPI.transfer(0x00);
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();
  return sr;
}

static bool flashWaitReady(uint32_t timeoutMs) {
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    if ((flashReadStatus(kFlashCmdRdsr1) & 0x01) == 0) return true;
    delay(1);
  }
  Serial.println(F("Error: flash BUSY timeout."));
  return false;
}

static void flashWriteEnable() {
  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  SPI.transfer(kFlashCmdWren);
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();
}

static void printFlashHelp() {
  Serial.println(F("╔══════════════╦════════════════════════════════════╗"));
  Serial.println(F("║        NEXUS - SPI FLASH SHELL                    ║"));
  Serial.println(F("╠══════════════╬════════════════════════════════════╣"));
  Serial.println(F("║ id           ║ Read JEDEC ID (0x9F)               ║"));
  Serial.println(F("║ status       ║ Read SR1/SR2 status registers      ║"));
  Serial.println(F("║ read         ║ Read 1-256 bytes at 24-bit addr    ║"));
  Serial.println(F("║ write        ║ Write hex bytes at 24-bit addr     ║"));
  Serial.println(F("║ erase        ║ Erase 4 KB sector (0x20)           ║"));
  Serial.println(F("║ exit         ║ Return to SPI mode                 ║"));
  Serial.println(F("╚══════════════╩════════════════════════════════════╝"));
}

static void flashCmdId() {
  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  SPI.transfer(kFlashCmdJedec);
  uint8_t mfr = SPI.transfer(0x00);
  uint8_t type = SPI.transfer(0x00);
  uint8_t cap = SPI.transfer(0x00);
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();

  Serial.print(F("JEDEC ID: 0x"));
  printHexByte(mfr);
  Serial.print(F(" 0x"));
  printHexByte(type);
  Serial.print(F(" 0x"));
  printHexByte(cap);
  Serial.print(F("  ("));
  if (mfr == 0xEF) Serial.print(F("Winbond"));
  else if (mfr == 0xC2) Serial.print(F("Macronix"));
  else if (mfr == 0xC8) Serial.print(F("GigaDevice"));
  else if (mfr == 0x20) Serial.print(F("Micron"));
  else if (mfr == 0x00 || mfr == 0xFF) Serial.print(F("No chip / floating MISO"));
  else Serial.print(F("Unknown vendor"));
  if (cap >= 0x10 && cap <= 0x1A) {
    Serial.print(F(", "));
    Serial.print((1UL << (cap - 10)));
    Serial.print(F(" KB"));
  }
  Serial.println(')');
}

static void flashCmdStatus() {
  uint8_t sr1 = flashReadStatus(kFlashCmdRdsr1);
  uint8_t sr2 = flashReadStatus(kFlashCmdRdsr2);
  Serial.print(F("SR1=0x"));
  printHexByte(sr1);
  Serial.print(F(" (BUSY="));
  Serial.print((sr1 & 0x01) ? 1 : 0);
  Serial.print(F(", WEL="));
  Serial.print((sr1 & 0x02) ? 1 : 0);
  Serial.print(F(")  SR2=0x"));
  printHexByte(sr2);
  Serial.println();
}

static void flashCmdRead() {
  Serial.print(F("24-bit address (hex, e.g. 0x000000): "));
  int addr = CommandLine::readHexRange(0xFFFFFF, "Enter hex (0x000000-0xFFFFFF): ");
  if (addr == -1) return;

  Serial.print(F("Length (1-256): "));
  int len = CommandLine::readInt(1, 256);
  if (len == -1) return;
  if ((uint32_t)addr + (uint32_t)len > kFlashMaxAddr) {
    Serial.println(F("Error: address + length exceeds 24-bit flash space (0xFFFFFF)."));
    return;
  }

  static uint8_t buf[256];
  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  SPI.transfer(kFlashCmdRead);
  SPI.transfer((addr >> 16) & 0xFF);
  SPI.transfer((addr >> 8) & 0xFF);
  SPI.transfer(addr & 0xFF);
  for (int i = 0; i < len; i++) {
    buf[i] = SPI.transfer(0x00);
  }
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();

  for (int i = 0; i < len; i += 16) {
    uint32_t a = (uint32_t)(addr + i);
    printHexByte((a >> 16) & 0xFF);
    printHexByte((a >> 8) & 0xFF);
    printHexByte(a & 0xFF);
    Serial.print(F(": "));
    for (int j = 0; j < 16; j++) {
      if (i + j < len) { printHexByte(buf[i + j]); Serial.print(' '); }
      else Serial.print(F("   "));
      if (j == 7) Serial.print(' ');
    }
    Serial.print(' ');
    for (int j = 0; j < 16 && i + j < len; j++) {
      uint8_t b = buf[i + j];
      Serial.print((b >= 32 && b <= 126) ? (char)b : '.');
    }
    Serial.println();
  }
}

static void flashCmdWrite() {
  Serial.print(F("24-bit address (hex): "));
  int addr = CommandLine::readHexRange(0xFFFFFF, "Enter hex (0x000000-0xFFFFFF): ");
  if (addr == -1) return;

  Serial.print(F("Hex bytes (space-separated, max 128): "));
  String line = CommandLine::readInput();
  if (CommandLine::isAbortCommand(line)) return;

  uint8_t data[128];
  int invalid = 0;
  int count = parseHexBytes(line, data, sizeof(data), invalid);
  if (count == 0) { Serial.println(F("No valid bytes.")); return; }
  if ((uint32_t)addr + (uint32_t)count > kFlashMaxAddr) {
    Serial.println(F("Error: address + length exceeds 24-bit flash space (0xFFFFFF)."));
    return;
  }
  if (!CommandLine::confirm("Program flash bytes (must be pre-erased)?")) return;

  int offset = 0;
  while (offset < count) {
    uint32_t cur = (uint32_t)addr + (uint32_t)offset;
    uint32_t pageRem = kFlashPageSize - (cur & (kFlashPageSize - 1));
    int chunk = count - offset;
    if ((uint32_t)chunk > pageRem) chunk = (int)pageRem;

    flashWriteEnable();
    SPI.beginTransaction(getSpiSettings());
    pinMode(currentCs, OUTPUT);
    digitalWrite(currentCs, LOW);
    SPI.transfer(kFlashCmdPp);
    SPI.transfer((cur >> 16) & 0xFF);
    SPI.transfer((cur >> 8) & 0xFF);
    SPI.transfer(cur & 0xFF);
    for (int i = 0; i < chunk; i++) SPI.transfer(data[offset + i]);
    digitalWrite(currentCs, HIGH);
    SPI.endTransaction();

    if (!flashWaitReady(2000)) return;
    offset += chunk;
  }

  Serial.print(F("Programmed "));
  Serial.print(count);
  Serial.println(F(" byte(s)."));
}

static void flashCmdErase() {
  Serial.print(F("24-bit sector address (4 KB aligned hex): "));
  int addr = CommandLine::readHexRange(0xFFFFFF, "Enter hex (0x000000-0xFFFFFF): ");
  if (addr == -1) return;
  if (!CommandLine::confirm("Erase 4 KB sector?")) return;

  flashWriteEnable();
  SPI.beginTransaction(getSpiSettings());
  pinMode(currentCs, OUTPUT);
  digitalWrite(currentCs, LOW);
  SPI.transfer(kFlashCmdErase4k);
  SPI.transfer((addr >> 16) & 0xFF);
  SPI.transfer((addr >> 8) & 0xFF);
  SPI.transfer(addr & 0xFF);
  digitalWrite(currentCs, HIGH);
  SPI.endTransaction();

  if (flashWaitReady(3000)) {
    Serial.println(F("Sector erased."));
  }
}

static void handleFlashShell(const String& command) {
  if (command == "help") printFlashHelp();
  else if (command == "id") flashCmdId();
  else if (command == "status") flashCmdStatus();
  else if (command == "read") flashCmdRead();
  else if (command == "write") flashCmdWrite();
  else if (command == "erase") flashCmdErase();
  else {
    Serial.print(F("[SPI/FLASH] Unknown command: "));
    Serial.println(command);
  }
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
  Serial.println(F("║ flash        ║ Enter SPI NOR flash shell          ║"));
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

  if (CommandLine::currentShell == "flash") {
    handleFlashShell(command);
    return;
  }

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
  } else if (command == "flash") {
    CommandLine::currentShell = "flash";
    printFlashHelp();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[SPI] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
