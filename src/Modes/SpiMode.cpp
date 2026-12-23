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

using CommandLine::printHexByte;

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
  PlatformHal::SpiConfig cfg = {currentMosi, currentMiso, currentSck, currentCs, currentClockSpeed};
  PlatformHal::saveSpiConfig(cfg);
  Serial.print(F("Config saved: MOSI="));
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
  Serial.println(F("║ save         ║ Save config to NVS (persistent)    ║"));
  Serial.println(F("║ sniff        ║ Sniff SPI bus traffic              ║"));
  Serial.println(F("╚══════════════╩════════════════════════════════════╝"));
}

void SpiMode::begin() {
  PlatformHal::SpiConfig cfg;
  if (PlatformHal::loadSpiConfig(cfg)) {
    if (PlatformHal::isSafeNvsPin(cfg.mosi, true) && PlatformHal::isSafeNvsPin(cfg.miso) &&
        PlatformHal::isSafeNvsPin(cfg.sck, true) && PlatformHal::isSafeNvsPin(cfg.cs, true) &&
        PlatformHal::isValidSpiPins(cfg.mosi, cfg.miso, cfg.sck, cfg.cs) &&
        cfg.clockSpeed >= 100000 && cfg.clockSpeed <= 40000000) {
      currentMosi = cfg.mosi;
      currentMiso = cfg.miso;
      currentSck = cfg.sck;
      currentCs = cfg.cs;
      currentClockSpeed = cfg.clockSpeed;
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
  } else if (command == "save") {
    cmdSave();
  } else if (command == "sniff") {
    cmdSniff();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print("[SPI] ");
    Serial.print(upper);
    Serial.println(" \xe2\x80\x94 not implemented yet.");
  }
}
