// Panel protocol shared by TenbyoI2C.h, TenbyoSPI.h, TenbyoIDF.h and TenbyoLinux.h. Include one of those instead.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <string.h>
#include "Tenbyo.h"

namespace tenbyo {
enum class Chip : uint8_t { SSD1306, SH1106 };

// Sends only the columns that changed since the previous show().
template <class Bus, Chip C>
class Panel {
 public:
  Bus bus;
  template <class... A> explicit Panel(A&&... a) : bus(static_cast<A&&>(a)...) {}

  // flip = true rotates the picture by 180 degrees. Returns false if nothing answers (I2C only).
  bool begin(bool flip = false) {
    if (!bus.probe()) return false;
    const uint8_t seg = flip ? 0xA0 : 0xA1, com = flip ? 0xC0 : 0xC8;
    if (C == Chip::SSD1306) {
      const uint8_t i[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00,
                           seg, com, 0xDA, 0x12, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E};
      bus.command(i, sizeof i);
    } else {
      const uint8_t i[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xAD, 0x8B,
                           seg, com, 0xDA, 0x12, 0x81, 0x80, 0xD9, 0x22, 0xDB, 0x35, 0xA4, 0xA6};
      bus.command(i, sizeof i);
    }
    for (int p = 0; p < 8; p++) { memset(sent_ + p * Width, 0, Width); send(p, 0, Width - 1); }
    power(true);
    return true;
  }
  void contrast(uint8_t v) { const uint8_t c[] = {0x81, v}; bus.command(c, 2); }
  void power(bool on) { const uint8_t c = on ? 0xAF : 0xAE; bus.command(&c, 1); }
  void show(const Canvas& c) {
    for (int p = 0; p < Height / 8; p++) {
      const uint8_t* n = c.buf + p * Width; uint8_t* o = sent_ + p * Width;
      int a = 0, b = Width - 1;
      while (a < Width && n[a] == o[a]) a++;
      if (a == Width) continue;
      while (n[b] == o[b]) b--;
      memcpy(o + a, n + a, b - a + 1);
      send(p, a, b);
    }
  }

 private:
  void send(int p, int a, int b) {
    if (C == Chip::SSD1306) {
      const uint8_t w[] = {0x21, (uint8_t)a, (uint8_t)b, 0x22, (uint8_t)p, (uint8_t)p};
      bus.command(w, sizeof w);
    } else {                               // 132 columns of RAM, the glass starts at column 2
      const uint8_t w[] = {(uint8_t)(0xB0 | p), (uint8_t)((a + 2) & 15), (uint8_t)(0x10 | (a + 2) >> 4)};
      bus.command(w, sizeof w);
    }
    bus.data(sent_ + p * Width + a, b - a + 1);
  }
  uint8_t sent_[Width * Height / 8];
};
}  // namespace tenbyo
