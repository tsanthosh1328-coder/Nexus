#include <Arduino.h>
#include "PinUtils.h"
#include "CommandLine.h"

bool PinUtils::isValidEsp32Pin(int pin) {
  static const int validPins[] = {
    0, 1, 2, 3, 4, 5, 12, 13, 14, 15, 16, 17, 18, 19,
    21, 22, 23, 25, 26, 27, 32, 33, 34, 35, 36, 39
  };
  for (int i = 0; i < (int)(sizeof(validPins) / sizeof(validPins[0])); i++) {
    if (validPins[i] == pin) return true;
  }
  return false;
}

bool PinUtils::isInputOnlyPin(int pin) {
  return pin >= 34 && pin <= 39;
}

bool PinUtils::isPinRestricted(int pin) {
  return (pin >= 6 && pin <= 11) || isInputOnlyPin(pin) || pin == 0 || pin == 1 || pin == 3;
}

bool PinUtils::confirmRestrictedPin(int pin) {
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
    if (c == 'y' || c == 'Y') {
      Serial.println('y');
      return true;
    } else if (c == 'n' || c == 'N' || c == 'e' || c == 'E') {
      Serial.println(c);
      return false;
    }
  }
}

int PinUtils::readValidPin(bool requireOutput) {
  int pin = CommandLine::readInt(0, 39);
  if (pin == -1) return -1;
  if (!isValidEsp32Pin(pin)) {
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
  return pin;
}

bool PinUtils::isSafeNvsPin(int pin, bool requireOutput) {
  if (!isValidEsp32Pin(pin)) return false;
  if (pin >= 6 && pin <= 11) return false;
  if (requireOutput && isInputOnlyPin(pin)) return false;
  return true;
}
