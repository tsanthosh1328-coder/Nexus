#pragma once

#include <Arduino.h>
#include <stddef.h>
#include "../config.h"

#if defined(ESP32)
  #include <soc/gpio_reg.h>
#endif

namespace PlatformHal {
#if defined(ESP32)
  using NexusSerial = HardwareSerial;
#elif defined(ARDUINO_ARCH_STM32)
  using NexusSerial = Uart;
#else
  using NexusSerial = HardwareSerial;
#endif

  struct UartConfig {
    int tx;
    int rx;
    int baud;
    int parity;
    int stopBits;
  };

  struct I2cConfig {
    int sda;
    int scl;
    int speed;
  };

  struct SpiConfig {
    int mosi;
    int miso;
    int sck;
    int cs;
    int clockSpeed;
    int mode;
    int msbFirst;
  };

  // Pin helpers
  bool isValidPin(int pin);
  bool isInputOnlyPin(int pin);
  bool isPinRestricted(int pin);
  bool confirmRestrictedPin(int pin);
  int readPin(bool requireOutput = false);
  bool isSafeNvsPin(int pin, bool requireOutput = false);
  String pinName(int pin);
  bool isPinOutput(int pin);
  const int* scanPins(size_t& count);
  void printPinsTable();

  // ADC helpers
  bool isAdcPin(int pin);
  int readAdcPin();
  const int* adcPins(size_t& count);
  int readAdcRaw(int pin);
  uint32_t readAdcMillivolts(int pin);

  // Bus validation & initialization
  bool isValidUartPins(int tx, int rx);
  bool isValidI2cPins(int sda, int scl);
  bool isValidSpiPins(int mosi, int miso, int sck, int cs);
  void uartBegin(NexusSerial& bus, int baud, uint32_t cfg, int rx, int tx);
  void i2cBegin(int sda, int scl, int speed);
  void spiBegin(int sck, int miso, int mosi, int cs);

  // PWM
  void pwmStart(int pin, int freq, int duty);
  void pwmStop(int pin);

  // Persistent storage (NVS on ESP32, flash EEPROM on STM32)
  bool loadUartConfig(UartConfig& cfg);
  void saveUartConfig(const UartConfig& cfg);
  bool loadI2cConfig(I2cConfig& cfg);
  void saveI2cConfig(const I2cConfig& cfg);
  bool loadSpiConfig(SpiConfig& cfg);
  void saveSpiConfig(const SpiConfig& cfg);
  void wipeSavedConfigs();

  // System helpers
  void printSysInfo();
  void rebootBoard();

  // IRAM-safe fast GPIO read for sniffers
  static inline __attribute__((always_inline)) int fastDigitalRead(int pin) {
  #if defined(ESP32)
    if (pin < 32) {
      return (REG_READ(GPIO_IN_REG) >> pin) & 1;
    }
    return (REG_READ(GPIO_IN1_REG) >> (pin - 32)) & 1;
  #elif defined(ARDUINO_ARCH_STM32)
    return digitalReadFast(digitalPinToPinName(pin));
  #else
    return digitalRead(pin);
  #endif
  }
}
