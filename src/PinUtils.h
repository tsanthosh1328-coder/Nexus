#pragma once

#include <Arduino.h>
#include <soc/gpio_reg.h>

namespace PinUtils {
  bool isValidEsp32Pin(int pin);
  bool isInputOnlyPin(int pin);
  bool isPinRestricted(int pin);
  bool confirmRestrictedPin(int pin);
  int readValidPin(bool requireOutput = false);
  bool isSafeNvsPin(int pin, bool requireOutput = false);

  static inline __attribute__((always_inline)) int fastDigitalRead(int pin) {
    if (pin < 32) {
      return (REG_READ(GPIO_IN_REG) >> pin) & 1;
    }
    return (REG_READ(GPIO_IN1_REG) >> (pin - 32)) & 1;
  }
}
