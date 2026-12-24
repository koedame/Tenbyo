#pragma once
#include "Arduino.h"
enum { MSBFIRST, SPI_MODE0 };
struct SPISettings { SPISettings(uint32_t, int, int) {} };
struct SPIClass {
  FakePanel panel; int dc = 0; uint8_t b[256]; int n = 0, was = 0;
  void begin() {} void beginTransaction(SPISettings) { n = 0; }
  uint8_t transfer(uint8_t v) { was = g_level[dc]; b[n++] = v; return 0; }
  void endTransaction() { if (was) for (int i = 0; i < n; i++) panel.data(b[i]); else panel.cmd(b, n); }
};
inline SPIClass SPI;
