#include "PlatformHal.h"
#include "../CommandLine.h"
#include <Wire.h>
#include <SPI.h>

#if defined(ESP32)
  #include <Preferences.h>

  static const int kEsp32ValidPins[] = {
    0, 1, 2, 3, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19,
    21, 22, 23, 25, 26, 27, 32, 33, 34, 35, 36, 39
  };
  static const int kEsp32ScanPins[] = {
    0, 2, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19,
    21, 22, 23, 25, 26, 27, 32, 33, 34, 35, 36, 39
  };
  static const int kEsp32AdcPins[] = {
    32, 33, 34, 35, 36, 39, 0, 2, 4, 12, 13, 14, 15, 25, 26, 27
  };

  bool PlatformHal::isAdcPin(int pin) {
    for (size_t i = 0; i < sizeof(kEsp32AdcPins) / sizeof(kEsp32AdcPins[0]); i++) {
      if (kEsp32AdcPins[i] == pin) return true;
    }
    return false;
  }

  int PlatformHal::readAdcPin() {
    int pin = readPin(false);
    if (pin == -1) return -1;
    if (!isAdcPin(pin)) {
      Serial.print(F("Error: "));
      Serial.print(pinName(pin));
      Serial.println(F(" is not an ADC pin."));
      return -1;
    }
    return pin;
  }

  const int* PlatformHal::adcPins(size_t& count) {
    count = sizeof(kEsp32AdcPins) / sizeof(kEsp32AdcPins[0]);
    return kEsp32AdcPins;
  }

  int PlatformHal::readAdcRaw(int pin) {
    return analogRead(pin);
  }

  uint32_t PlatformHal::readAdcMillivolts(int pin) {
    return analogReadMilliVolts(pin);
  }

  bool PlatformHal::isValidPin(int pin) {
    for (size_t i = 0; i < sizeof(kEsp32ValidPins) / sizeof(kEsp32ValidPins[0]); i++) {
      if (kEsp32ValidPins[i] == pin) return true;
    }
    return false;
  }

  bool PlatformHal::isInputOnlyPin(int pin) {
    return pin >= 34 && pin <= 39;
  }

  bool PlatformHal::isPinRestricted(int pin) {
    return (pin >= 6 && pin <= 11) || isInputOnlyPin(pin) || pin == 0 || pin == 1 || pin == 3;
  }

  bool PlatformHal::confirmRestrictedPin(int pin) {
    if (!isPinRestricted(pin)) return true;

    const char* reason = "Restricted pin";
    if (pin >= 6 && pin <= 11) reason = "Internal flash pin";
    else if (pin == 0) reason = "Boot pin";
    else if (pin == 1) reason = "UART TX pin";
    else if (pin == 3) reason = "UART RX pin";
    else if (isInputOnlyPin(pin)) reason = "Input-only pin";

    Serial.print(F("Warning: GPIO"));
    Serial.print(pin);
    Serial.print(F(" ("));
    Serial.print(reason);
    Serial.println(F(")"));
    Serial.print(F("Continue anyway? (y/n): "));
    CommandLine::flushSerialInput();

    while (true) {
      while (!Serial.available()) { delay(10); }
      char c = Serial.read();
      if (c == 'y' || c == 'Y') { Serial.println('y'); return true; }
      if (c == 'n' || c == 'N' || c == 'e' || c == 'E') { Serial.println(c); return false; }
    }
  }

  int PlatformHal::readPin(bool requireOutput) {
    int pin = CommandLine::readInt(0, 39);
    if (pin == -1) return -1;
    if (!isValidPin(pin)) {
      Serial.print(F("Invalid pin: GPIO"));
      Serial.print(pin);
      Serial.println(F(" does not exist on ESP32 DevKit."));
      return -1;
    }
    if (requireOutput && isInputOnlyPin(pin)) {
      Serial.print(F("Error: GPIO"));
      Serial.print(pin);
      Serial.println(F(" is input-only and cannot drive outputs or internal pulls."));
      return -1;
    }
    if (!confirmRestrictedPin(pin)) return -1;
    return pin;
  }

  bool PlatformHal::isSafeNvsPin(int pin, bool requireOutput) {
    if (!isValidPin(pin)) return false;
    if (pin >= 6 && pin <= 11) return false;
    if (requireOutput && isInputOnlyPin(pin)) return false;
    return true;
  }

  String PlatformHal::pinName(int pin) {
    return String("GPIO") + String(pin);
  }

  bool PlatformHal::isPinOutput(int pin) {
    uint32_t enable = (pin < 32) ? REG_READ(GPIO_ENABLE_REG) : REG_READ(GPIO_ENABLE1_REG);
    int bit = (pin < 32) ? pin : (pin - 32);
    return (enable >> bit) & 1;
  }

  const int* PlatformHal::scanPins(size_t& count) {
    count = sizeof(kEsp32ScanPins) / sizeof(kEsp32ScanPins[0]);
    return kEsp32ScanPins;
  }

  void PlatformHal::printPinsTable() {
    Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
    Serial.println(F("║           NEXUS - DIO PINS (ESP32)           ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║  RESTRICTED                                  ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║ GPIO0        ║ Boot pin — use with caution   ║"));
    Serial.println(F("║ GPIO1        ║ UART TX — avoid               ║"));
    Serial.println(F("║ GPIO3        ║ UART RX — avoid               ║"));
    Serial.println(F("║ GPIO6-11     ║ Internal flash — never use    ║"));
    Serial.println(F("║ GPIO34-39    ║ Input only — no OUTPUT/PWM    ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║  INVALID (DO NOT EXIST)                      ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║ GPIO20, 24,  ║ Not present on ESP32 DevKit   ║"));
    Serial.println(F("║ 28, 29, 30,  ║                               ║"));
    Serial.println(F("║ 31           ║                               ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║ All other unlisted GPIOs are safe for general║"));
    Serial.println(F("║ use.                                         ║"));
    Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
  }

  bool PlatformHal::isValidUartPins(int tx, int rx) { return tx != rx; }
  bool PlatformHal::isValidI2cPins(int sda, int scl) { return sda != scl; }
  bool PlatformHal::isValidSpiPins(int mosi, int miso, int sck, int cs) {
    return mosi != miso && mosi != sck && mosi != cs && miso != sck && miso != cs && sck != cs;
  }

  void PlatformHal::uartBegin(NexusSerial& bus, int baud, uint32_t cfg, int rx, int tx) {
    bus.end();
    bus.setRxBufferSize(1024);
    bus.begin(baud, cfg, rx, tx);
  }

  void PlatformHal::i2cBegin(int sda, int scl, int speed) {
    Wire.end();
    Wire.begin(sda, scl, speed);
  }

  void PlatformHal::spiBegin(int sck, int miso, int mosi, int cs) {
    SPI.end();
    SPI.begin(sck, miso, mosi, cs);
  }

  void PlatformHal::pwmStart(int pin, int freq, int duty) {
    ledcAttach(pin, freq, 8);
    ledcWrite(pin, duty);
  }

  void PlatformHal::pwmStop(int pin) {
    ledcDetach(pin);
  }

  bool PlatformHal::loadUartConfig(UartConfig& cfg) {
    Preferences prefs;
    prefs.begin("nexus_uart", true);
    bool exists = prefs.isKey("tx");
    if (exists) {
      cfg.tx = prefs.getInt("tx", PIN_UART_TX);
      cfg.rx = prefs.getInt("rx", PIN_UART_RX);
      cfg.baud = prefs.getInt("baud", 9600);
      cfg.parity = prefs.getInt("parity", 0);
      cfg.stopBits = prefs.getInt("stop", 1);
    }
    prefs.end();
    return exists;
  }

  void PlatformHal::saveUartConfig(const UartConfig& cfg) {
    Preferences prefs;
    prefs.begin("nexus_uart", false);
    prefs.putInt("tx", cfg.tx);
    prefs.putInt("rx", cfg.rx);
    prefs.putInt("baud", cfg.baud);
    prefs.putInt("parity", cfg.parity);
    prefs.putInt("stop", cfg.stopBits);
    prefs.end();
  }

  bool PlatformHal::loadI2cConfig(I2cConfig& cfg) {
    Preferences prefs;
    prefs.begin("nexus_i2c", true);
    bool exists = prefs.isKey("sda");
    if (exists) {
      cfg.sda = prefs.getInt("sda", PIN_I2C_SDA);
      cfg.scl = prefs.getInt("scl", PIN_I2C_SCL);
      cfg.speed = prefs.getInt("speed", 100000);
    }
    prefs.end();
    return exists;
  }

  void PlatformHal::saveI2cConfig(const I2cConfig& cfg) {
    Preferences prefs;
    prefs.begin("nexus_i2c", false);
    prefs.putInt("sda", cfg.sda);
    prefs.putInt("scl", cfg.scl);
    prefs.putInt("speed", cfg.speed);
    prefs.end();
  }

  bool PlatformHal::loadSpiConfig(SpiConfig& cfg) {
    Preferences prefs;
    prefs.begin("nexus_spi", true);
    bool exists = prefs.isKey("mosi");
    if (exists) {
      cfg.mosi = prefs.getInt("mosi", PIN_SPI_MOSI);
      cfg.miso = prefs.getInt("miso", PIN_SPI_MISO);
      cfg.sck = prefs.getInt("sck", PIN_SPI_SCK);
      cfg.cs = prefs.getInt("cs", PIN_SPI_CS);
      cfg.clockSpeed = prefs.getInt("clk", 1000000);
      cfg.mode = prefs.getInt("mode", 0);
      cfg.msbFirst = prefs.getInt("msb", 1);
    }
    prefs.end();
    return exists;
  }

  void PlatformHal::saveSpiConfig(const SpiConfig& cfg) {
    Preferences prefs;
    prefs.begin("nexus_spi", false);
    prefs.putInt("mosi", cfg.mosi);
    prefs.putInt("miso", cfg.miso);
    prefs.putInt("sck", cfg.sck);
    prefs.putInt("cs", cfg.cs);
    prefs.putInt("clk", cfg.clockSpeed);
    prefs.putInt("mode", cfg.mode);
    prefs.putInt("msb", cfg.msbFirst);
    prefs.end();
  }

  void PlatformHal::wipeSavedConfigs() {
    const char* namespaces[] = {"nexus_uart", "nexus_i2c", "nexus_spi"};
    for (size_t i = 0; i < 3; i++) {
      Preferences prefs;
      prefs.begin(namespaces[i], false);
      prefs.clear();
      prefs.end();
    }
  }

  void PlatformHal::printSysInfo() {
    unsigned long sec = millis() / 1000;
    Serial.print(F("Chip:       "));
    Serial.print(ESP.getChipModel());
    Serial.print(F(" (rev "));
    Serial.print(ESP.getChipRevision());
    Serial.println(F(")"));
    Serial.print(F("CPU Clock:  "));
    Serial.print(ESP.getCpuFreqMHz());
    Serial.println(F(" MHz"));
    Serial.print(F("Free Heap:  "));
    Serial.print(ESP.getFreeHeap());
    Serial.println(F(" bytes"));
    Serial.print(F("Flash Size: "));
    Serial.print(ESP.getFlashChipSize() / 1024);
    Serial.println(F(" KB"));
    Serial.print(F("Uptime:     "));
    Serial.print(sec / 3600);
    Serial.print('h');
    Serial.print((sec % 3600) / 60);
    Serial.print('m');
    Serial.print(sec % 60);
    Serial.println('s');
  }

  void PlatformHal::rebootBoard() {
    ESP.restart();
  }

#elif defined(ARDUINO_ARCH_STM32)
  #include <EEPROM.h>

  struct PinEntry {
    int pin;
    const char* name;
  };

  static const PinEntry kStm32Pins[] = {
    {PA0, "PA0"}, {PA1, "PA1"}, {PA2, "PA2"}, {PA3, "PA3"},
    {PA4, "PA4"}, {PA5, "PA5"}, {PA6, "PA6"}, {PA7, "PA7"},
    {PA8, "PA8"}, {PA9, "PA9"}, {PA10, "PA10"}, {PA11, "PA11"},
    {PA12, "PA12"}, {PA13, "PA13"}, {PA14, "PA14"}, {PA15, "PA15"},
    {PB0, "PB0"}, {PB1, "PB1"}, {PB2, "PB2"}, {PB3, "PB3"},
    {PB4, "PB4"}, {PB5, "PB5"}, {PB6, "PB6"}, {PB7, "PB7"},
    {PB8, "PB8"}, {PB9, "PB9"}, {PB10, "PB10"}, {PB12, "PB12"},
    {PB13, "PB13"}, {PB14, "PB14"}, {PB15, "PB15"},
    {PC13, "PC13"}, {PC14, "PC14"}, {PC15, "PC15"}
  };

  static const int kStm32ScanPins[] = {
    PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7,
    PA8, PA9, PA10, PA15,
    PB0, PB1, PB2, PB3, PB4, PB5, PB6, PB7,
    PB8, PB9, PB10, PB12, PB13, PB14, PB15,
    PC13, PC14, PC15
  };
  static const int kStm32AdcPins[] = {
    PA0, PA1, PA2, PA3, PA4, PA5, PA6, PA7, PB0, PB1
  };

  bool PlatformHal::isAdcPin(int pin) {
    for (size_t i = 0; i < sizeof(kStm32AdcPins) / sizeof(kStm32AdcPins[0]); i++) {
      if (kStm32AdcPins[i] == pin) return true;
    }
    return false;
  }

  int PlatformHal::readAdcPin() {
    int pin = readPin(false);
    if (pin == -1) return -1;
    if (!isAdcPin(pin)) {
      Serial.print(F("Error: "));
      Serial.print(pinName(pin));
      Serial.println(F(" is not an ADC pin."));
      return -1;
    }
    return pin;
  }

  const int* PlatformHal::adcPins(size_t& count) {
    count = sizeof(kStm32AdcPins) / sizeof(kStm32AdcPins[0]);
    return kStm32AdcPins;
  }

  int PlatformHal::readAdcRaw(int pin) {
    analogReadResolution(12);
    return analogRead(pin);
  }

  uint32_t PlatformHal::readAdcMillivolts(int pin) {
    int raw = readAdcRaw(pin);
    return (uint32_t)((raw * 3300UL) / 4095UL);
  }

  struct StoredConfigs {
    uint32_t magic;
    uint8_t hasUart;
    uint8_t hasI2c;
    uint8_t hasSpi;
    uint8_t reserved;
    PlatformHal::UartConfig uart;
    PlatformHal::I2cConfig i2c;
    PlatformHal::SpiConfig spi;
  };
  static const uint32_t kStoreMagic = 0x4E585302;

  static StoredConfigs readStore() {
    StoredConfigs s;
    EEPROM.get(0, s);
    if (s.magic != kStoreMagic) {
      memset(&s, 0, sizeof(s));
      s.magic = kStoreMagic;
    }
    return s;
  }

  static void writeStore(const StoredConfigs& s) {
    EEPROM.put(0, s);
  }

  bool PlatformHal::isValidPin(int pin) {
    for (size_t i = 0; i < sizeof(kStm32Pins) / sizeof(kStm32Pins[0]); i++) {
      if (kStm32Pins[i].pin == pin) return true;
    }
    return false;
  }

  bool PlatformHal::isInputOnlyPin(int) {
    return false;
  }

  bool PlatformHal::isPinRestricted(int pin) {
    return pin == PA11 || pin == PA12 || pin == PA13 || pin == PA14 || pin == PC14 || pin == PC15;
  }

  bool PlatformHal::confirmRestrictedPin(int pin) {
    if (!isPinRestricted(pin)) return true;

    const char* reason = "Restricted pin";
    if (pin == PA11 || pin == PA12) reason = "USB D-/D+ pin";
    else if (pin == PA13 || pin == PA14) reason = "SWD debug pin";
    else if (pin == PC14 || pin == PC15) reason = "32.768 kHz LSE crystal pin";

    Serial.print(F("Warning: "));
    Serial.print(pinName(pin));
    Serial.print(F(" ("));
    Serial.print(reason);
    Serial.println(F(")"));
    Serial.print(F("Continue anyway? (y/n): "));
    CommandLine::flushSerialInput();

    while (true) {
      while (!Serial.available()) { delay(10); }
      char c = Serial.read();
      if (c == 'y' || c == 'Y') { Serial.println('y'); return true; }
      if (c == 'n' || c == 'N' || c == 'e' || c == 'E') { Serial.println(c); return false; }
    }
  }

  static int parseStm32Pin(const String& raw) {
    String s = raw;
    s.trim();
    s.toUpperCase();
    for (size_t i = 0; i < sizeof(kStm32Pins) / sizeof(kStm32Pins[0]); i++) {
      if (s == kStm32Pins[i].name) return kStm32Pins[i].pin;
    }
    return -1;
  }

  int PlatformHal::readPin(bool) {
    while (true) {
      String line = CommandLine::readInput();
      if (CommandLine::isAbortCommand(line)) return -1;
      int pin = parseStm32Pin(line);
      if (pin != -1) {
        if (!confirmRestrictedPin(pin)) return -1;
        return pin;
      }
      Serial.print(F("Enter pin (e.g. PA0..PA15, PB0..PB15, PC13..PC15): "));
    }
  }

  bool PlatformHal::isSafeNvsPin(int pin, bool) {
    return isValidPin(pin) && !isPinRestricted(pin);
  }

  String PlatformHal::pinName(int pin) {
    for (size_t i = 0; i < sizeof(kStm32Pins) / sizeof(kStm32Pins[0]); i++) {
      if (kStm32Pins[i].pin == pin) return String(kStm32Pins[i].name);
    }
    return String("P?") + String(pin);
  }

  bool PlatformHal::isPinOutput(int pin) {
    PinName pn = digitalPinToPinName(pin);
    if (pn == NC) return false;
    GPIO_TypeDef* port = get_GPIO_Port(STM_PORT(pn));
    uint32_t pinIdx = STM_PIN(pn);
    if (!port) return false;
    uint32_t mode = (port->MODER >> (pinIdx * 2)) & 0x3U;
    return mode == 0x1U; // General purpose output mode
  }

  const int* PlatformHal::scanPins(size_t& count) {
    count = sizeof(kStm32ScanPins) / sizeof(kStm32ScanPins[0]);
    return kStm32ScanPins;
  }

  void PlatformHal::printPinsTable() {
    Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
    Serial.println(F("║       NEXUS - DIO PINS (STM32F411)           ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║  RESTRICTED                                  ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║ PA11, PA12   ║ USB D-/D+ (CLI serial)        ║"));
    Serial.println(F("║ PA13, PA14   ║ SWD debug (SWDIO/SWCLK)       ║"));
    Serial.println(F("║ PC14, PC15   ║ 32.768 kHz LSE crystal        ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║  DEFAULT BUS PINS                            ║"));
    Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
    Serial.println(F("║ UART1        ║ TX=PA9, RX=PA10               ║"));
    Serial.println(F("║ I2C1         ║ SDA=PB7, SCL=PB6              ║"));
    Serial.println(F("║ SPI1         ║ MOSI=PA7 MISO=PA6 SCK=PA5     ║"));
    Serial.println(F("║ Onboard LED  ║ PC13 (active LOW)             ║"));
    Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
  }

  bool PlatformHal::isValidUartPins(int tx, int rx) {
    if (tx == rx) return false;
    bool tx1 = (tx == PA9 || tx == PB6);
    bool rx1 = (rx == PA10 || rx == PB7);
    if (tx1 && rx1) return true;
    if (tx == PA2 && rx == PA3) return true;
    if (tx == PA11 && rx == PA12) return true;
    Serial.println(F("Error: Valid UART pairs: PA9/PA10, PB6/PB7, PA2/PA3, PA11/PA12."));
    return false;
  }

  bool PlatformHal::isValidI2cPins(int sda, int scl) {
    if (sda == scl) return false;
    bool okSda = (sda == PB7 || sda == PB9);
    bool okScl = (scl == PB6 || scl == PB8);
    if (okSda && okScl) return true;
    Serial.println(F("Error: Valid I2C1 pins: SDA=PB7|PB9, SCL=PB6|PB8."));
    return false;
  }

  bool PlatformHal::isValidSpiPins(int mosi, int miso, int sck, int cs) {
    if (mosi == miso || mosi == sck || mosi == cs || miso == sck || miso == cs || sck == cs) {
      return false;
    }
    bool okSpi1 = (mosi == PA7 || mosi == PB5) &&
                  (miso == PA6 || miso == PB4) &&
                  (sck == PA5 || sck == PB3);
    if (okSpi1) return true;
    Serial.println(F("Error: Valid SPI1 pins: MOSI=PA7|PB5, MISO=PA6|PB4, SCK=PA5|PB3."));
    return false;
  }

  void PlatformHal::uartBegin(NexusSerial& bus, int baud, uint32_t cfg, int rx, int tx) {
    bus.end();
    bus.setRx(rx);
    bus.setTx(tx);
    bus.begin(baud, cfg);
  }

  void PlatformHal::i2cBegin(int sda, int scl, int speed) {
    Wire.end();
    Wire.setSDA(sda);
    Wire.setSCL(scl);
    Wire.begin();
    Wire.setClock(speed);
  }

  void PlatformHal::spiBegin(int sck, int miso, int mosi, int cs) {
    SPI.end();
    SPI.setSCLK(sck);
    SPI.setMISO(miso);
    SPI.setMOSI(mosi);
    SPI.begin();
    pinMode(cs, OUTPUT);
    digitalWrite(cs, HIGH);
  }

  void PlatformHal::pwmStart(int pin, int freq, int duty) {
    analogWriteFrequency(freq);
    analogWriteResolution(8);
    analogWrite(pin, duty);
  }

  void PlatformHal::pwmStop(int pin) {
    pinMode(pin, INPUT);
  }

  bool PlatformHal::loadUartConfig(UartConfig& cfg) {
    StoredConfigs s = readStore();
    if (!s.hasUart) return false;
    cfg = s.uart;
    return true;
  }

  void PlatformHal::saveUartConfig(const UartConfig& cfg) {
    StoredConfigs s = readStore();
    s.hasUart = 1;
    s.uart = cfg;
    writeStore(s);
  }

  bool PlatformHal::loadI2cConfig(I2cConfig& cfg) {
    StoredConfigs s = readStore();
    if (!s.hasI2c) return false;
    cfg = s.i2c;
    return true;
  }

  void PlatformHal::saveI2cConfig(const I2cConfig& cfg) {
    StoredConfigs s = readStore();
    s.hasI2c = 1;
    s.i2c = cfg;
    writeStore(s);
  }

  bool PlatformHal::loadSpiConfig(SpiConfig& cfg) {
    StoredConfigs s = readStore();
    if (!s.hasSpi) return false;
    cfg = s.spi;
    return true;
  }

  void PlatformHal::saveSpiConfig(const SpiConfig& cfg) {
    StoredConfigs s = readStore();
    s.hasSpi = 1;
    s.spi = cfg;
    writeStore(s);
  }

  void PlatformHal::wipeSavedConfigs() {
    StoredConfigs s;
    memset(&s, 0, sizeof(s));
    writeStore(s);
  }

  void PlatformHal::printSysInfo() {
    unsigned long sec = millis() / 1000;
    Serial.println(F("Chip:       STM32F411CEU6 (Cortex-M4F)"));
    Serial.print(F("CPU Clock:  "));
    Serial.print(F_CPU / 1000000UL);
    Serial.println(F(" MHz"));
    Serial.print(F("Flash Size: "));
    Serial.print((*(const uint16_t*)FLASHSIZE_BASE));
    Serial.println(F(" KB"));
    Serial.print(F("Uptime:     "));
    Serial.print(sec / 3600);
    Serial.print('h');
    Serial.print((sec % 3600) / 60);
    Serial.print('m');
    Serial.print(sec % 60);
    Serial.println('s');
  }

  void PlatformHal::rebootBoard() {
    NVIC_SystemReset();
  }
#endif
