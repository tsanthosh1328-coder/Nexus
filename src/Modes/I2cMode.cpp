#include <Arduino.h>
#include <Wire.h>
#include "I2cMode.h"
#include "../config.h"
#include "../CommandLine.h"
#include "../Platform/PlatformHal.h"

static int currentSda = PIN_I2C_SDA;
static int currentScl = PIN_I2C_SCL;
static int currentSpeed = 100000;

static int readHex8() {
  return CommandLine::readHexRange(0x7F, "Enter hex (0x00-0x7F): ");
}

static int readHexByte() {
  return CommandLine::readHexRange(0xFF, "Enter hex (0x00-0xFF): ");
}

static int readSpeed() {
  while (true) {
    Serial.print(F("Clock speed (100000/400000/1000000): "));
    String line = CommandLine::readInput();
    if (CommandLine::isAbortCommand(line)) return -1;
    line.trim();
    bool ok = line.length() > 0;
    for (int i = 0; i < (int)line.length(); i++) {
      if (!isDigit(line[i])) { ok = false; break; }
    }
    if (ok) {
      int val = line.toInt();
      if (val == 100000 || val == 400000 || val == 1000000) return val;
    }
    Serial.println(F("Valid: 100000, 400000, 1000000"));
  }
}

using CommandLine::printHexByte;

static void cmdScan() {
  Serial.println(F("Scanning I2C bus..."));
  Serial.println(F("╔════════════╦══════════════════╗"));
  Serial.println(F("║ Address    ║ Device           ║"));
  Serial.println(F("╠════════════╬══════════════════╣"));
  int found = 0;
  for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
    Wire.beginTransmission(addr);
    uint8_t error = Wire.endTransmission();
    if (error == 0) {
      const char* devName = "";
      switch (addr) {
        case 0x68: devName = "MPU6050 (IMU)"; break;
        case 0x76: case 0x77: devName = "BMP280 (P/T)"; break;
        case 0x3C: case 0x3D: devName = "SSD1306 (OLED)"; break;
        case 0x27: case 0x3F: devName = "PCF8574 (LCD)"; break;
        case 0x40: devName = "PCA9685 (PWM)"; break;
        case 0x5A: devName = "MLX90614 (IR T)"; break;
        default:
          if (addr >= 0x50 && addr <= 0x57) {
            devName = "24xx EEPROM";
          } else {
            devName = "Unknown";
          }
          break;
      }
      Serial.print(F("║ 0x"));
      printHexByte(addr);
      Serial.print(F("       ║ "));
      Serial.print(devName);
      int pad = 17 - strlen(devName);
      for (int i = 0; i < pad; i++) Serial.print(' ');
      Serial.println(F("║"));
      found++;
    }
    delay(1);
  }
  if (found == 0) {
    Serial.println(F("║ (none found)                  ║"));
  }
  Serial.println(F("╚════════════╩══════════════════╝"));
}

static void cmdConfig() {
  Serial.print(F("SDA pin (current "));
  Serial.print(PlatformHal::pinName(currentSda));
  Serial.print(F("): "));
  int sda = PlatformHal::readPin(true);
  if (sda == -1) return;

  Serial.print(F("SCL pin (current "));
  Serial.print(PlatformHal::pinName(currentScl));
  Serial.print(F("): "));
  int scl = PlatformHal::readPin(true);
  if (scl == -1) return;
  if (!PlatformHal::isValidI2cPins(sda, scl)) {
    return;
  }

  Serial.print(F("Clock speed (current "));
  Serial.print(currentSpeed);
  Serial.println(F(")"));
  int speed = readSpeed();
  if (speed == -1) return;

  currentSda = sda;
  currentScl = scl;
  currentSpeed = speed;
  PlatformHal::i2cBegin(currentSda, currentScl, currentSpeed);

  Serial.print(F("Config applied for this session. Type 'save' to make it permanent.\nSDA="));
  Serial.print(PlatformHal::pinName(currentSda));
  Serial.print(F(", SCL="));
  Serial.print(PlatformHal::pinName(currentScl));
  Serial.print(F(", Speed="));
  Serial.println(currentSpeed);
}

static void cmdSave() {
  PlatformHal::I2cConfig cfg = {currentSda, currentScl, currentSpeed};
  PlatformHal::saveI2cConfig(cfg);
  Serial.print(F("Config saved: SDA="));
  Serial.print(PlatformHal::pinName(currentSda));
  Serial.print(F(", SCL="));
  Serial.print(PlatformHal::pinName(currentScl));
  Serial.print(F(", Speed="));
  Serial.println(currentSpeed);
}

static void cmdRead() {
  Serial.print(F("Device address (hex): "));
  int devAddr = readHex8();
  if (devAddr == -1) return;

  Serial.print(F("Register address (hex): "));
  int regAddr = readHexByte();
  if (regAddr == -1) return;

  Serial.print(F("Number of bytes: "));
  int numBytes = CommandLine::readInt(1, 32);
  if (numBytes == -1) return;

  Wire.beginTransmission(devAddr);
  Wire.write(regAddr);
  uint8_t error = Wire.endTransmission(false);
  if (error != 0) {
    Serial.print(F("I2C error: "));
    Serial.println(error);
    return;
  }

  uint8_t received = Wire.requestFrom((uint8_t)devAddr, (uint8_t)numBytes);
  Serial.print(F("Read: "));
  for (uint8_t i = 0; i < received; i++) {
    if (Wire.available()) {
      uint8_t b = Wire.read();
      Serial.print(F("0x"));
      printHexByte(b);
      Serial.print(' ');
    }
  }
  if (received < numBytes) {
    Serial.print(F("("));
    Serial.print(received);
    Serial.print(F("/"));
    Serial.print(numBytes);
    Serial.print(F(" bytes)"));
  }
  Serial.println();
}

static void cmdWrite() {
  Serial.print(F("Device address (hex): "));
  int devAddr = readHex8();
  if (devAddr == -1) return;

  Serial.print(F("Register address (hex): "));
  int regAddr = readHexByte();
  if (regAddr == -1) return;

  Serial.print(F("Byte value (hex): "));
  int val = readHexByte();
  if (val == -1) return;

  Wire.beginTransmission(devAddr);
  Wire.write(regAddr);
  Wire.write(val);
  uint8_t error = Wire.endTransmission();

  if (error == 0) {
    Serial.print(F("Wrote 0x"));
    printHexByte(val);
    Serial.print(F(" to reg 0x"));
    printHexByte(regAddr);
    Serial.print(F(" at device 0x"));
    printHexByte(devAddr);
    Serial.println();
  } else {
    Serial.print(F("I2C error: "));
    Serial.println(error);
  }
}

static void cmdDump() {
  Serial.print(F("Device address (hex): "));
  int devAddr = readHex8();
  if (devAddr == -1) return;

  Serial.println();
  Serial.println(F("╔════════════════════════════════════════════════════════════════════════════╗"));
  Serial.print(F("║ I2C DUMP - 0x"));
  printHexByte(devAddr);
  for (int i = 0; i < 60; i++) Serial.print(' ');
  Serial.println(F("║"));
  Serial.println(F("╠════════════════════════════════════════════════════════════════════════════╣"));

  char ascii[17];
  for (int row = 0; row < 16; row++) {
    int base = row * 16;
    Serial.print(F("║ "));
    if (base < 0x10) Serial.print('0');
    Serial.print(base, HEX);
    Serial.print(F(": "));

    for (int col = 0; col < 16; col++) {
      int reg = base + col;
      Wire.beginTransmission(devAddr);
      Wire.write(reg);
      uint8_t err = Wire.endTransmission(false);
      if (err == 0) {
        Wire.requestFrom(devAddr, (uint8_t)1);
        if (Wire.available()) {
          uint8_t b = Wire.read();
          printHexByte(b);
          Serial.print(' ');
          ascii[col] = (b >= 32 && b <= 126) ? b : '.';
        } else {
          Serial.print(F("-- "));
          ascii[col] = '.';
        }
      } else {
        Serial.print(F("-- "));
        ascii[col] = '.';
      }
      delay(1);
    }
    ascii[16] = '\0';
    Serial.print(F("    ║ "));
    Serial.print(ascii);
    Serial.println(F(" ║"));
  }
  Serial.println(F("╚════════════════════════════════════════════════════════════════════════════╝"));
}

static void cmdMonitor() {
  Serial.print(F("Device address (hex): "));
  int devAddr = readHex8();
  if (devAddr == -1) return;

  Serial.print(F("Register address (hex): "));
  int regAddr = readHexByte();
  if (devAddr == -1 || regAddr == -1) return;

  Serial.print(F("Poll interval (ms): "));
  int interval = CommandLine::readInt(10, 60000);
  if (interval == -1) return;

  Serial.print(F("Monitoring reg 0x"));
  printHexByte(regAddr);
  Serial.print(F(" at dev 0x"));
  printHexByte(devAddr);
  Serial.println(F(". Press any key to stop."));

  int lastVal = -1;
  while (true) {
    if (Serial.available()) {
      Serial.read();
      break;
    }
    Wire.beginTransmission(devAddr);
    Wire.write(regAddr);
    uint8_t err = Wire.endTransmission(false);
    if (err == 0) {
      Wire.requestFrom(devAddr, (uint8_t)1);
      if (Wire.available()) {
        int val = Wire.read();
        if (val != lastVal) {
          Serial.print(millis());
          Serial.print(F(" ms - reg 0x"));
          printHexByte(regAddr);
          Serial.print(F(": 0x"));
          printHexByte(val);
          Serial.print(F(" ("));
          Serial.print(val);
          Serial.println(F(")"));
          lastVal = val;
        }
      }
    }
    delay(interval);
  }
}

static void cmdRecover() {
  Serial.println(F("I2C Bus Recovery:"));
  Serial.print(F("SCL="));
  Serial.print(PlatformHal::pinName(currentScl));
  Serial.print(F(" (OUTPUT), SDA="));
  Serial.print(PlatformHal::pinName(currentSda));
  Serial.println(F(" (INPUT)"));

  pinMode(currentScl, OUTPUT);
  pinMode(currentSda, INPUT);
  digitalWrite(currentScl, HIGH);
  delayMicroseconds(10);

  bool recovered = false;
  for (int i = 0; i < 9; i++) {
    digitalWrite(currentScl, LOW);
    delayMicroseconds(10);
    digitalWrite(currentScl, HIGH);
    delayMicroseconds(10);

    int sdaState = digitalRead(currentSda);
    Serial.print(F("  Cycle "));
    Serial.print(i + 1);
    Serial.print(F(": SCL toggled, SDA="));
    Serial.println(sdaState == HIGH ? "HIGH" : "LOW");

    if (sdaState == HIGH && i >= 1) {
      recovered = true;
      break;
    }
  }

  pinMode(currentScl, INPUT);
  pinMode(currentSda, INPUT);
  PlatformHal::i2cBegin(currentSda, currentScl, currentSpeed);

  if (recovered) {
    Serial.println(F("Result: I2C bus recovered successfully."));
  } else {
    Serial.println(F("Result: Recovery attempted. Verify bus connections and pull-up resistors."));
  }
}

struct I2cEvent {
  uint8_t byte;
  uint8_t ack : 1;
  uint8_t isStop : 1;
};

static constexpr uint16_t I2C_SNIFF_BUF_SIZE = 256;
static volatile I2cEvent sniffBuf[I2C_SNIFF_BUF_SIZE];
static volatile uint16_t sniffHead = 0;
static volatile uint16_t sniffTail = 0;
static volatile uint32_t sniffDropped = 0;

static volatile uint8_t sniffByte = 0;
static volatile int sniffBitCount = 0;
static volatile bool sniffStartDetected = false;
static int sniffSdaPin = -1;
static int sniffSclPin = -1;

static inline __attribute__((always_inline)) void pushI2cEvent(uint8_t b, uint8_t ack, uint8_t isStop) {
  uint16_t head = __atomic_load_n(&sniffHead, __ATOMIC_RELAXED);
  uint16_t tail = __atomic_load_n(&sniffTail, __ATOMIC_ACQUIRE);
  uint16_t next = (head + 1) & (I2C_SNIFF_BUF_SIZE - 1);
  if (next == tail) {
    sniffDropped = sniffDropped + 1;
    return;
  }
  sniffBuf[head].byte = b;
  sniffBuf[head].ack = ack;
  sniffBuf[head].isStop = isStop;
  __atomic_store_n(&sniffHead, next, __ATOMIC_RELEASE);
}

static void IRAM_ATTR sniffSdaChange() {
  int sda = PlatformHal::fastDigitalRead(sniffSdaPin);
  int scl = PlatformHal::fastDigitalRead(sniffSclPin);
  if (scl == HIGH) {
    if (sda == LOW) {
      // Handles both START and repeated START
      sniffStartDetected = true;
      sniffByte = 0;
      sniffBitCount = 0;
    } else if (sniffStartDetected) {
      sniffStartDetected = false;
      sniffByte = 0;
      sniffBitCount = 0;
      pushI2cEvent(0, 0, 1);
    }
  }
}

static void IRAM_ATTR sniffSclRising() {
  if (!sniffStartDetected) return;
  int sda = PlatformHal::fastDigitalRead(sniffSdaPin);
  if (sniffBitCount < 8) {
    sniffByte = (sniffByte << 1) | (sda ? 1 : 0);
    sniffBitCount = sniffBitCount + 1;
  } else {
    pushI2cEvent(sniffByte, sda == 0 ? 1 : 0, 0);
    sniffBitCount = 0;
    sniffByte = 0;
  }
}

static void cmdSniff() {
  sniffSdaPin = currentSda;
  sniffSclPin = currentScl;

  int sdaIrq = digitalPinToInterrupt(sniffSdaPin);
  int sclIrq = digitalPinToInterrupt(sniffSclPin);
  if (sdaIrq == NOT_AN_INTERRUPT || sclIrq == NOT_AN_INTERRUPT) {
    Serial.println(F("Error: Configured I2C pins do not support interrupts."));
    return;
  }

  Serial.print(F("I2C Sniffing on SDA="));
  Serial.print(PlatformHal::pinName(sniffSdaPin));
  Serial.print(F(", SCL="));
  Serial.print(PlatformHal::pinName(sniffSclPin));
  Serial.println(F(" (INPUT). Press any key to stop."));
  Serial.println(F("NOTE: Buffered (256 events); very fast bursts may still drop events."));

  pinMode(sniffSdaPin, INPUT);
  pinMode(sniffSclPin, INPUT);

  sniffStartDetected = false;
  sniffByte = 0;
  sniffBitCount = 0;
  sniffHead = 0;
  sniffTail = 0;
  sniffDropped = 0;

  attachInterrupt(sdaIrq, sniffSdaChange, CHANGE);
  attachInterrupt(sclIrq, sniffSclRising, RISING);

  Serial.println(F("╔══════════════════════════════════════════════╗"));
  Serial.println(F("║ Waiting for I2C traffic...                   ║"));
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
      uint8_t byteVal = sniffBuf[tail].byte;
      uint8_t ackVal = sniffBuf[tail].ack;
      uint8_t isStop = sniffBuf[tail].isStop;
      __atomic_store_n(&sniffTail, (uint16_t)((tail + 1) & (I2C_SNIFF_BUF_SIZE - 1)), __ATOMIC_RELEASE);

      if (isStop) {
        Serial.println(F("[STOP]"));
      } else {
        Serial.print(F("0x"));
        printHexByte(byteVal);
        Serial.print(ackVal ? F("[ACK] ") : F("[NACK] "));
      }
    }
    if (!drained) {
      delay(1);
    }
  }

  detachInterrupt(sdaIrq);
  detachInterrupt(sclIrq);
  noInterrupts();
  uint32_t dropped = sniffDropped;
  interrupts();
  if (dropped > 0) {
    Serial.print(F("\nDropped events: "));
    Serial.println(dropped);
  }
  PlatformHal::i2cBegin(currentSda, currentScl, currentSpeed);
}

static uint8_t eepromAddr = 0x50;

static void printEepromHelp() {
  Serial.println(F("╔══════════════╦════════════════════════════════════╗"));
  Serial.println(F("║       NEXUS - I2C EEPROM SHELL                    ║"));
  Serial.println(F("╠══════════════╬════════════════════════════════════╣"));
  Serial.println(F("║ addr         ║ Set EEPROM I2C address (def 0x50)  ║"));
  Serial.println(F("║ read         ║ Read 1-256 bytes at 16-bit addr    ║"));
  Serial.println(F("║ write        ║ Write hex bytes at 16-bit addr     ║"));
  Serial.println(F("║ dump         ║ Dump 256 bytes (hex + ASCII grid)  ║"));
  Serial.println(F("║ exit         ║ Return to I2C mode                 ║"));
  Serial.println(F("╚══════════════╩════════════════════════════════════╝"));
}

static bool eepromReadBlock(uint16_t memAddr, uint8_t* out, int len) {
  if ((uint32_t)memAddr + (uint32_t)len > 0x10000U) {
    Serial.println(F("Error: address + length exceeds 16-bit EEPROM space (0xFFFF)."));
    return false;
  }
  int pos = 0;
  while (pos < len) {
    int chunk = len - pos;
    if (chunk > 32) chunk = 32;
    uint16_t cur = memAddr + pos;
    Wire.beginTransmission(eepromAddr);
    Wire.write((cur >> 8) & 0xFF);
    Wire.write(cur & 0xFF);
    uint8_t err = Wire.endTransmission(false);
    if (err != 0) {
      Serial.print(F("I2C error: "));
      Serial.println(err);
      return false;
    }
    uint8_t got = Wire.requestFrom(eepromAddr, (uint8_t)chunk);
    for (uint8_t i = 0; i < got && pos < len; i++) {
      out[pos++] = Wire.available() ? Wire.read() : 0xFF;
    }
    if (got < chunk) return false;
  }
  return true;
}

static void printHexGrid(uint16_t baseAddr, const uint8_t* buf, int len) {
  for (int i = 0; i < len; i += 16) {
    uint16_t a = baseAddr + i;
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

static void eepromCmdAddr() {
  Serial.print(F("EEPROM I2C address (current 0x"));
  printHexByte(eepromAddr);
  Serial.print(F("): "));
  int a = readHex8();
  if (a == -1) return;
  eepromAddr = (uint8_t)a;
  Serial.print(F("Target EEPROM set to 0x"));
  printHexByte(eepromAddr);
  Serial.println();
}

static void eepromCmdRead() {
  Serial.print(F("16-bit memory address (hex, e.g. 0x0000): "));
  int addr = CommandLine::readHexRange(0xFFFF, "Enter hex (0x0000-0xFFFF): ");
  if (addr == -1) return;
  Serial.print(F("Length (1-256): "));
  int len = CommandLine::readInt(1, 256);
  if (len == -1) return;

  static uint8_t buf[256];
  if (eepromReadBlock((uint16_t)addr, buf, len)) {
    printHexGrid((uint16_t)addr, buf, len);
  }
}

static void eepromCmdDump() {
  Serial.print(F("16-bit base address (hex, e.g. 0x0000): "));
  int addr = CommandLine::readHexRange(0xFFFF, "Enter hex (0x0000-0xFFFF): ");
  if (addr == -1) return;

  static uint8_t buf[256];
  if (eepromReadBlock((uint16_t)addr, buf, 256)) {
    printHexGrid((uint16_t)addr, buf, 256);
  }
}

static void eepromCmdWrite() {
  Serial.print(F("16-bit memory address (hex): "));
  int addr = CommandLine::readHexRange(0xFFFF, "Enter hex (0x0000-0xFFFF): ");
  if (addr == -1) return;
  Serial.print(F("Hex bytes (space-separated, max 32): "));
  String line = CommandLine::readInput();
  if (CommandLine::isAbortCommand(line)) return;

  uint8_t data[32];
  int invalid = 0;
  int count = CommandLine::parseHexBytes(line, data, sizeof(data), invalid);
  if (count == 0) { Serial.println(F("No valid bytes.")); return; }
  if ((uint32_t)addr + (uint32_t)count > 0x10000U) {
    Serial.println(F("Error: address + length exceeds 16-bit EEPROM space (0xFFFF)."));
    return;
  }
  if (!CommandLine::confirm("Write bytes to EEPROM?")) return;

  for (int i = 0; i < count; i++) {
    uint16_t cur = (uint16_t)(addr + i);
    Wire.beginTransmission(eepromAddr);
    Wire.write((cur >> 8) & 0xFF);
    Wire.write(cur & 0xFF);
    Wire.write(data[i]);
    uint8_t err = Wire.endTransmission();
    if (err != 0) {
      Serial.print(F("I2C write error: "));
      Serial.println(err);
      return;
    }
    delay(5);
  }
  Serial.print(F("Wrote "));
  Serial.print(count);
  Serial.println(F(" byte(s)."));
}

static void handleEepromShell(const String& command) {
  if (command == "help") printEepromHelp();
  else if (command == "addr") eepromCmdAddr();
  else if (command == "read") eepromCmdRead();
  else if (command == "write") eepromCmdWrite();
  else if (command == "dump") eepromCmdDump();
  else {
    Serial.print(F("[I2C/EEPROM] Unknown command: "));
    Serial.println(command);
  }
}

static void cmdProbe() {
  Serial.print(F("Device address (hex): "));
  int devAddr = readHex8();
  if (devAddr == -1) return;

  Wire.beginTransmission(devAddr);
  uint8_t err = Wire.endTransmission();
  Serial.print(F("0x"));
  printHexByte((uint8_t)devAddr);
  if (err == 0) {
    Serial.println(F(": ACK (device present)"));
  } else {
    Serial.print(F(": NACK (error "));
    Serial.print(err);
    Serial.println(')');
  }
}

static void cmdRaw() {
  Serial.print(F("Device address (hex): "));
  int devAddr = readHex8();
  if (devAddr == -1) return;

  Serial.print(F("TX hex bytes (blank for none, max 32): "));
  String line = CommandLine::readInput();
  if (CommandLine::isAbortCommand(line)) return;
  line.trim();

  uint8_t tx[32];
  int txLen = 0;
  if (line.length() > 0) {
    int invalid = 0;
    txLen = CommandLine::parseHexBytes(line, tx, sizeof(tx), invalid);
  }

  Serial.print(F("RX byte count (0-32): "));
  int rxLen = CommandLine::readInt(0, 32);
  if (rxLen == -1) return;

  if (txLen == 0 && rxLen == 0) {
    Serial.println(F("Nothing to send or read."));
    return;
  }

  uint8_t rx[32];
  uint8_t got = 0;

  if (txLen > 0) {
    Wire.beginTransmission(devAddr);
    for (int i = 0; i < txLen; i++) Wire.write(tx[i]);
    uint8_t err = Wire.endTransmission(rxLen == 0);
    if (err != 0) {
      Serial.print(F("I2C TX error: "));
      Serial.println(err);
      return;
    }
  }

  // Issue read immediately after repeated START before printing to Serial
  if (rxLen > 0) {
    uint8_t avail = Wire.requestFrom((uint8_t)devAddr, (uint8_t)rxLen);
    for (uint8_t i = 0; i < avail && got < sizeof(rx); i++) {
      if (Wire.available()) rx[got++] = Wire.read();
    }
  }

  if (txLen > 0) {
    Serial.print(F("TX ("));
    Serial.print(txLen);
    Serial.print(F("): "));
    for (int i = 0; i < txLen; i++) {
      printHexByte(tx[i]);
      Serial.print(' ');
    }
    Serial.println();
  }

  if (rxLen > 0) {
    Serial.print(F("RX ("));
    Serial.print(got);
    Serial.print(F("/"));
    Serial.print(rxLen);
    Serial.print(F("): "));
    for (uint8_t i = 0; i < got; i++) {
      printHexByte(rx[i]);
      Serial.print(' ');
    }
    Serial.println();
  }
}

static void printI2cHelp() {
  Serial.println(F("╔══════════════╦════════════════════════════════════╗"));
  Serial.println(F("║           NEXUS - I2C                             ║"));
  Serial.println(F("╠══════════════╬════════════════════════════════════╣"));
  Serial.println(F("║ scan         ║ Scan I2C bus for devices           ║"));
  Serial.println(F("║ probe        ║ Ping a single I2C address          ║"));
  Serial.println(F("║ config       ║ Configure I2C pins and speed       ║"));
  Serial.println(F("║ save         ║ Save config to NVS (persistent)    ║"));
  Serial.println(F("║ read         ║ Read from device register          ║"));
  Serial.println(F("║ write        ║ Write to device register           ║"));
  Serial.println(F("║ raw          ║ Raw write/read (no reg address)    ║"));
  Serial.println(F("║ dump         ║ Dump all registers (hex grid)      ║"));
  Serial.println(F("║ monitor      ║ Monitor register for changes       ║"));
  Serial.println(F("║ recover      ║ Recover stuck I2C bus              ║"));
  Serial.println(F("║ sniff        ║ Sniff I2C bus traffic              ║"));
  Serial.println(F("║ eeprom       ║ Enter 24Cxx EEPROM shell           ║"));
  Serial.println(F("╚══════════════╩════════════════════════════════════╝"));
}

void I2cMode::printConfig() {
  Serial.print(F("I2C:  SDA="));
  Serial.print(PlatformHal::pinName(currentSda));
  Serial.print(F(", SCL="));
  Serial.print(PlatformHal::pinName(currentScl));
  Serial.print(F(", "));
  Serial.print(currentSpeed);
  Serial.println(F(" Hz"));
}

void I2cMode::releasePins() {
  Wire.end();
  pinMode(currentSda, INPUT);
  pinMode(currentScl, INPUT);
}

void I2cMode::begin() {
  PlatformHal::I2cConfig cfg;
  if (PlatformHal::loadI2cConfig(cfg)) {
    if (PlatformHal::isSafeNvsPin(cfg.sda, true) && PlatformHal::isSafeNvsPin(cfg.scl, true) &&
        PlatformHal::isValidI2cPins(cfg.sda, cfg.scl) &&
        (cfg.speed == 100000 || cfg.speed == 400000 || cfg.speed == 1000000)) {
      currentSda = cfg.sda;
      currentScl = cfg.scl;
      currentSpeed = cfg.speed;
    } else {
      Serial.println(F("[I2C] Invalid saved config; using defaults."));
    }
  }
  PlatformHal::i2cBegin(currentSda, currentScl, currentSpeed);
}

void I2cMode::handle(const String& cmd) {
  String command = cmd;
  command.trim();

  if (CommandLine::currentShell == "eeprom") {
    handleEepromShell(command);
    return;
  }

  if (command == "help") {
    printI2cHelp();
  } else if (command == "scan") {
    cmdScan();
  } else if (command == "probe") {
    cmdProbe();
  } else if (command == "config") {
    cmdConfig();
  } else if (command == "save") {
    cmdSave();
  } else if (command == "read") {
    cmdRead();
  } else if (command == "write") {
    cmdWrite();
  } else if (command == "raw") {
    cmdRaw();
  } else if (command == "dump") {
    cmdDump();
  } else if (command == "monitor") {
    cmdMonitor();
  } else if (command == "recover") {
    cmdRecover();
  } else if (command == "sniff") {
    cmdSniff();
  } else if (command == "eeprom") {
    CommandLine::currentShell = "eeprom";
    printEepromHelp();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[I2C] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
