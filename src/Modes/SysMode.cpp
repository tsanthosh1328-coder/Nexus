#include <Arduino.h>
#include "SysMode.h"
#include "UartMode.h"
#include "I2cMode.h"
#include "SpiMode.h"
#include "../CommandLine.h"
#include "../Platform/PlatformHal.h"

static bool confirmAction(const char* prompt) {
  Serial.print(prompt);
  Serial.print(F(" (y/n): "));
  CommandLine::flushSerialInput();
  while (true) {
    while (!Serial.available()) { delay(10); }
    char c = Serial.read();
    if (c == 'y' || c == 'Y') { Serial.println('y'); return true; }
    if (c == 'n' || c == 'N' || c == 'e' || c == 'E') { Serial.println(c); return false; }
  }
}

static void printSysHelp() {
  Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
  Serial.println(F("║           NEXUS - SYS                        ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ info         ║ Chip, clock, heap, flash, up  ║"));
  Serial.println(F("║ pins         ║ Active UART/I2C/SPI summary   ║"));
  Serial.println(F("║ config reset ║ Wipe saved NVS/EEPROM configs ║"));
  Serial.println(F("║ wipe         ║ Alias for config reset        ║"));
  Serial.println(F("║ reset        ║ Reboot the board              ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
}

static void cmdPins() {
  Serial.println(F("Active Bus Configurations:"));
  UartMode::printConfig();
  I2cMode::printConfig();
  SpiMode::printConfig();
}

static void cmdWipe() {
  if (!confirmAction("Wipe all saved UART/I2C/SPI configs from flash?")) return;
  PlatformHal::wipeSavedConfigs();
  Serial.println(F("Saved configs wiped. Reboot (sys reset) to load defaults."));
}

static void cmdReset() {
  if (!confirmAction("Reboot board now?")) return;
  Serial.println(F("Rebooting..."));
  Serial.flush();
  delay(100);
  PlatformHal::rebootBoard();
}

void SysMode::handle(const String& cmd) {
  String command = cmd;
  command.trim();

  if (command == "help") {
    printSysHelp();
  } else if (command == "info") {
    PlatformHal::printSysInfo();
  } else if (command == "pins") {
    cmdPins();
  } else if (command == "wipe" || command == "config reset") {
    cmdWipe();
  } else if (command == "reset") {
    cmdReset();
  } else {
    String upper = command;
    upper.toUpperCase();
    Serial.print(F("[SYS] "));
    Serial.print(upper);
    Serial.println(F(" — not implemented yet."));
  }
}
