#pragma once

#include <stddef.h>
#include <stdint.h>
#include <WString.h>

namespace CommandLine {
  void begin();
  void loop();
  void flushSerialInput();
  String readInput();
  bool isAbortCommand(const String& s);
  bool confirm(const char* prompt);
  int readInt(int minVal, int maxVal);
  void printHexByte(uint8_t b);
  int parseHexBytes(const String& line, uint8_t* out, size_t maxLen, int& invalid);
  int readHexRange(int maxVal, const char* promptErr);

  extern String currentMode;
  extern String currentShell;
}
