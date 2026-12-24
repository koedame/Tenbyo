#pragma once
#include "Arduino.h"
struct TwoWire {
  FakePanel panel; uint8_t b[64]; int n = 0; size_t longest = 0;
  void begin() {} void setClock(uint32_t) {}
  void beginTransmission(int) { n = 0; }
  size_t write(uint8_t v) { b[n++] = v; return 1; }
  size_t write(const uint8_t* d, size_t k) { while (k--) b[n++] = *d++; return 0; }
  int endTransmission() {
    if ((size_t)n > longest) longest = n;
    if (n > 1 && b[0] == 0x40) for (int i = 1; i < n; i++) panel.data(b[i]);
    else if (n > 1) panel.cmd(b + 1, n - 1);
    return 0;
  }
};
inline TwoWire Wire;
