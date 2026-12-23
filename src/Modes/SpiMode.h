#pragma once

#include <WString.h>

namespace SpiMode {
  void begin();
  void handle(const String& cmd);
  void printConfig();
  void releasePins();
}
