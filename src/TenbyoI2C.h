// I2C panels. Call Wire.begin() and Wire.setClock(400000) before begin().
// SPDX-License-Identifier: MIT
#pragma once
#include <Wire.h>
#include "TenbyoPanel.h"

namespace tenbyo {
class I2CBus {
 public:
  explicit I2CBus(TwoWire& w = Wire, uint8_t address = 0x3C) : w_(w), a_(address) {}
  bool probe() { w_.beginTransmission(a_); return w_.endTransmission() == 0; }
  bool command(const uint8_t* c, int n) { return send(0x00, c, n); }
  bool data(const uint8_t* d, int n) { return send(0x40, d, n); }
 private:
  bool send(uint8_t kind, const uint8_t* d, int n) {
    while (n > 0) {                        // 31 bytes fit the smallest Wire buffer (32)
      int k = n < 30 ? n : 30;
      w_.beginTransmission(a_);
      const bool queued = w_.write(kind) == 1 && w_.write(d, (size_t)k) == (size_t)k;
      if (w_.endTransmission() != 0 || !queued) return false;
      d += k; n -= k;
    }
    return true;
  }
  TwoWire& w_; uint8_t a_;
};
using SSD1306_I2C = Panel<I2CBus, Chip::SSD1306>;
using SH1106_I2C = Panel<I2CBus, Chip::SH1106>;
}  // namespace tenbyo
