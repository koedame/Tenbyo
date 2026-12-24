// 4-wire SPI panels. Call SPI.begin() before begin().
// SPDX-License-Identifier: MIT
#pragma once
#include <SPI.h>
#include "TenbyoPanel.h"

namespace tenbyo {
class SPIBus {
 public:
  SPIBus(int8_t cs, int8_t dc, int8_t rst = -1, uint32_t hz = 8000000, SPIClass& spi = SPI)
      : s_(spi), hz_(hz), cs_(cs), dc_(dc), rst_(rst) {}
  bool probe() {
    pinMode(cs_, OUTPUT); digitalWrite(cs_, HIGH);
    pinMode(dc_, OUTPUT);
    if (rst_ >= 0) {
      pinMode(rst_, OUTPUT);
      digitalWrite(rst_, HIGH); delay(1); digitalWrite(rst_, LOW); delay(10); digitalWrite(rst_, HIGH); delay(1);
    }
    return true;
  }
  void command(const uint8_t* c, int n) { send(LOW, c, n); }
  void data(const uint8_t* d, int n) { send(HIGH, d, n); }
 private:
  void send(uint8_t dc, const uint8_t* d, int n) {
    s_.beginTransaction(SPISettings(hz_, MSBFIRST, SPI_MODE0));
    digitalWrite(dc_, dc ? HIGH : LOW); digitalWrite(cs_, LOW);
    while (n--) s_.transfer(*d++);
    digitalWrite(cs_, HIGH);
    s_.endTransaction();
  }
  SPIClass& s_; uint32_t hz_; int8_t cs_, dc_, rst_;
};
using SSD1306_SPI = Panel<SPIBus, Chip::SSD1306>;
using SH1106_SPI = Panel<SPIBus, Chip::SH1106>;
}  // namespace tenbyo
