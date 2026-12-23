#pragma once

#include <stdint.h>
#include <WString.h>

namespace CommandLine {
  void begin();
  void loop();
  void flushSerialInput();
  String readInput();
  bool isAbortCommand(const String& s);
  int readInt(int minVal, int maxVal);
  void printHexByte(uint8_t b);

  extern String currentMode;
}
