#include <Arduino.h>
#include "CommandLine.h"
#include "Modes/DioMode.h"
#include "Modes/I2cMode.h"
#include "Modes/SpiMode.h"
#include "Modes/UartMode.h"
#include "Modes/AdcMode.h"
#include "Modes/SysMode.h"
#include "Modes/LogicMode.h"

String CommandLine::currentMode = "";
String CommandLine::currentShell = "";

static String inputBuffer;
static unsigned long inputStartTime = 0;
static constexpr size_t MAX_INPUT_LEN = 256;

void CommandLine::printHexByte(uint8_t b) {
  if (b < 0x10) Serial.print('0');
  Serial.print(b, HEX);
}

int CommandLine::parseHexBytes(const String& line, uint8_t* out, size_t maxLen, int& invalid) {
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

int CommandLine::readHexRange(int maxVal, const char* promptErr) {
  while (true) {
    String line = readInput();
    if (isAbortCommand(line)) return -1;
    line.trim();
    if (line.startsWith("0x") || line.startsWith("0X")) {
      line = line.substring(2);
    }
    bool ok = line.length() > 0 && line.length() <= 6;
    for (int i = 0; ok && i < (int)line.length(); i++) {
      if (!isHexadecimalDigit(line[i])) ok = false;
    }
    if (ok) {
      long val = strtol(line.c_str(), nullptr, 16);
      if (val >= 0 && val <= maxVal) return (int)val;
    }
    Serial.print(promptErr);
  }
}

void CommandLine::flushSerialInput() {
  while (Serial.available()) {
    Serial.read();
    delay(1);
  }
  unsigned long start = millis();
  while (millis() - start < 50) {
    if (Serial.available()) {
      while (Serial.available()) Serial.read();
      start = millis();
    }
    delay(1);
  }
}

String CommandLine::readInput() {
  String line;
  while (true) {
    while (!Serial.available()) { delay(10); }
    char c = Serial.read();
    if (c == '\n') {
      Serial.println();
      return line;
    } else if (c == '\r') {
      // ignore
    } else if (c == '\b' || c == 127) {
      if (line.length() > 0) {
        line.remove(line.length() - 1);
        Serial.print(F("\b \b"));
      }
    } else if (c >= 32 && c <= 126) {
      if (line.length() < MAX_INPUT_LEN) {
        line += c;
        Serial.print(c);
      }
    }
  }
}

bool CommandLine::isAbortCommand(const String& s) {
  String t = s;
  t.toLowerCase();
  t.trim();
  return t == "exit" || t == "cancel" || t == "abort";
}

bool CommandLine::confirm(const char* prompt) {
  Serial.print(prompt);
  Serial.print(F(" (y/n): "));
  flushSerialInput();
  while (true) {
    while (!Serial.available()) { delay(10); }
    char c = Serial.read();
    if (c == 'y' || c == 'Y') { Serial.println('y'); return true; }
    if (c == 'n' || c == 'N' || c == 'e' || c == 'E') { Serial.println(c); return false; }
  }
}

int CommandLine::readInt(int minVal, int maxVal) {
  while (true) {
    String line = readInput();
    if (isAbortCommand(line)) return -1;
    line.trim();
    if (line.length() > 0 && line.length() <= 10) {
      long long val = 0;
      bool ok = true;
      for (int i = 0; i < (int)line.length(); i++) {
        if (!isDigit(line[i])) { ok = false; break; }
        val = val * 10 + (line[i] - '0');
        if (val > maxVal) { ok = false; break; }
      }
      if (ok && val >= minVal && val <= maxVal) return (int)val;
    }
    Serial.print(F("Enter "));
    Serial.print(minVal);
    Serial.print('-');
    Serial.print(maxVal);
    Serial.print(F(": "));
  }
}

static void printPrompt() {
  CommandLine::flushSerialInput();
  if (CommandLine::currentMode.length() > 0) {
    Serial.print(F("nexus/"));
    Serial.print(CommandLine::currentMode);
    if (CommandLine::currentShell.length() > 0) {
      Serial.print('/');
      Serial.print(CommandLine::currentShell);
    }
    Serial.print(F("> "));
  } else {
    Serial.print(F("nexus> "));
  }
}

static void printGlobalHelp() {
  Serial.println(F("╔══════════════╦═══════════════════════════════╗"));
  Serial.println(F("║            NEXUS - GLOBAL                    ║"));
  Serial.println(F("╠══════════════╬═══════════════════════════════╣"));
  Serial.println(F("║ uart         ║ UART protocol tools           ║"));
  Serial.println(F("║ i2c          ║ I2C protocol tools (+eeprom)  ║"));
  Serial.println(F("║ spi          ║ SPI protocol tools (+flash)   ║"));
  Serial.println(F("║ dio          ║ Digital I/O tools             ║"));
  Serial.println(F("║ adc          ║ Analog input (ADC) tools      ║"));
  Serial.println(F("║ logic        ║ Triggered logic capture       ║"));
  Serial.println(F("║ sys          ║ System info & config tools    ║"));
  Serial.println(F("╚══════════════╩═══════════════════════════════╝"));
  Serial.println(F("Type: mode <name>  (e.g. mode dio)  |  Global: hiz"));
}

static bool isValidMode(const String& name) {
  return name == "uart" || name == "i2c" || name == "spi" ||
         name == "dio" || name == "adc" || name == "logic" || name == "sys";
}

static bool dispatchToMode(const String& mode, const String& cmd) {
  if (mode == "dio") { DioMode::handle(cmd); return true; }
  if (mode == "i2c") { I2cMode::handle(cmd); return true; }
  if (mode == "spi") { SpiMode::handle(cmd); return true; }
  if (mode == "uart") { UartMode::handle(cmd); return true; }
  if (mode == "adc") { AdcMode::handle(cmd); return true; }
  if (mode == "logic") { LogicMode::handle(cmd); return true; }
  if (mode == "sys") { SysMode::handle(cmd); return true; }
  return false;
}

static void dispatchCommand(const String& cmd) {
  int spaceIdx = cmd.indexOf(' ');
  String command = (spaceIdx == -1) ? cmd : cmd.substring(0, spaceIdx);
  String args = (spaceIdx == -1) ? "" : cmd.substring(spaceIdx + 1);
  args.trim();
  command.toLowerCase();

  if (command == "help") {
    if (!dispatchToMode(CommandLine::currentMode, "help")) {
      printGlobalHelp();
    }
  } else if (command == "exit") {
    if (CommandLine::currentShell.length() > 0) {
      CommandLine::currentShell = "";
    } else if (CommandLine::currentMode.length() > 0) {
      CommandLine::currentMode = "";
    } else {
      Serial.println(F("Already at root. Use Ctrl+C to exit the serial monitor."));
    }
  } else if (command == "mode") {
    if (args.length() == 0) {
      Serial.println(F("Usage: mode <name>"));
    } else {
      args.toLowerCase();
      if (isValidMode(args)) {
        CommandLine::currentMode = args;
        CommandLine::currentShell = "";
      } else {
        Serial.print(F("Invalid mode: "));
        Serial.print(args);
        Serial.println(F(". Valid modes: uart, i2c, spi, dio, adc, logic, sys"));
      }
    }
  } else if (command == "hiz") {
    DioMode::hizAll();
  } else if (CommandLine::currentMode == "sys" && command == "config" && args.equalsIgnoreCase("reset")) {
    SysMode::handle("config reset");
  } else if (!dispatchToMode(CommandLine::currentMode, command)) {
    Serial.print(F("Unknown command: "));
    Serial.print(cmd);
    Serial.println(F(". Type 'help' for options."));
  }
}

void CommandLine::begin() {
  printPrompt();
}

void CommandLine::loop() {
  static unsigned long lastByteTime = 0;

  if (inputBuffer.length() == 0 && Serial.available()) {
    if (lastByteTime == 0) {
      lastByteTime = millis();
    } else if (millis() - lastByteTime > 200) {
      while (Serial.available()) Serial.read();
      lastByteTime = 0;
    }
  } else {
    lastByteTime = 0;
  }

  while (Serial.available()) {
    char c = Serial.read();

    if (c == '\n') {
      String line = inputBuffer;
      inputBuffer = String();
      inputStartTime = 0;
      Serial.println();

      line.trim();
      if (line.length() > 0) {
        dispatchCommand(line);
      }
      inputBuffer = String();
      printPrompt();
    } else if (c == '\r') {
      // ignore — \n handles processing
    } else if (c == '\b' || c == 127) {
      if (inputBuffer.length() > 0) {
        inputBuffer.remove(inputBuffer.length() - 1);
        Serial.print(F("\b \b"));
      }
    } else if (c >= 32 && c <= 126) {
      if (inputBuffer.length() < MAX_INPUT_LEN) {
        if (inputBuffer.length() == 0) {
          inputStartTime = millis();
        }
        inputBuffer += c;
        Serial.print(c);
      }
    }
  }

  if (inputBuffer.length() > 0 && inputStartTime > 0 &&
      millis() - inputStartTime > 60000) {
    inputBuffer = String();
    inputStartTime = 0;
    Serial.println();
    printPrompt();
  }
}
