// Panel protocol shared by TenbyoI2C.h, TenbyoSPI.h, TenbyoIDF.h and TenbyoLinux.h. Include one of those instead.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>
#include <string.h>
#include "Tenbyo.h"

namespace tenbyo {
enum class Chip : uint8_t { SSD1306, SH1106 };

// Sends only the columns that changed since the previous show(). Every send reports whether the bus took it, and the
// record of what the panel shows is updated only for what really arrived, so a failed send is repeated by the next show().
template <class Bus, Chip C>
class Panel {
 public:
  Bus bus;
  template <class... A> explicit Panel(A&&... a) : bus(static_cast<A&&>(a)...) { memset(sent_, 0, sizeof sent_); }

  // flip = true rotates the picture by 180 degrees. Returns false if nothing answers or any send fails; call it again.
  bool begin(bool flip = false) {
    if (!bus.probe()) return false;
    stale_ = 0xFF;
    const uint8_t seg = flip ? 0xA0 : 0xA1, com = flip ? 0xC0 : 0xC8;
    bool ok;
    if (C == Chip::SSD1306) {
      const uint8_t i[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x00,
                           seg, com, 0xDA, 0x12, 0x81, 0x8F, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E};
      ok = bus.command(i, sizeof i);
    } else {
      const uint8_t i[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xAD, 0x8B,
                           seg, com, 0xDA, 0x12, 0x81, 0x80, 0xD9, 0x22, 0xDB, 0x35, 0xA4, 0xA6};
      ok = bus.command(i, sizeof i);
    }
    if (!ok) return false;
    uint8_t blank[Width];
    memset(blank, 0, sizeof blank);
    for (int p = 0; p < Height / 8; p++) if (!put(p, 0, Width - 1, blank)) return false;
    return power(true);
  }
  bool contrast(uint8_t v) { const uint8_t c[] = {0x81, v}; return bus.command(c, 2); }
  bool power(bool on) { const uint8_t c = on ? 0xAF : 0xAE; return bus.command(&c, 1); }
  // Returns false if a send failed. Showing again repeats what did not arrive, so it is enough to keep calling it.
  bool show(const Canvas& c) {
    for (int p = 0; p < Height / 8; p++) {
      const uint8_t* n = c.buf + p * Width; const uint8_t* o = sent_ + p * Width;
      int a = 0, b = Width - 1;
      if (!(stale_ >> p & 1)) {
        while (a < Width && n[a] == o[a]) a++;
        if (a == Width) continue;
        while (n[b] == o[b]) b--;
      }
      if (!put(p, a, b, n)) return false;
    }
    return true;
  }

 private:
  bool put(int p, int a, int b, const uint8_t* row) {
    if (!window(p, a, b) || !bus.data(row + a, b - a + 1)) { stale_ |= 1 << p; return false; }
    memcpy(sent_ + p * Width + a, row + a, (size_t)(b - a + 1));
    if (a == 0 && b == Width - 1) stale_ &= ~(1 << p);
    return true;
  }
  bool window(int p, int a, int b) {
    if (C == Chip::SSD1306) {
      const uint8_t w[] = {0x21, (uint8_t)a, (uint8_t)b, 0x22, (uint8_t)p, (uint8_t)p};
      return bus.command(w, sizeof w);
    }                                      // SH1106: 132 columns of RAM, the glass starts at column 2
    const uint8_t w[] = {(uint8_t)(0xB0 | p), (uint8_t)((a + 2) & 15), (uint8_t)(0x10 | (a + 2) >> 4)};
    return bus.command(w, sizeof w);
  }
  uint8_t sent_[Width * Height / 8];
  uint8_t stale_ = 0xFF;
};
}  // namespace tenbyo
