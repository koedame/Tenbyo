// Use Tenbyo on top of a display library you already have.
// Both libraries keep a 1024-byte buffer in the same page format, so a copy is enough.
// SPDX-License-Identifier: MIT
#pragma once
#include <string.h>
#include "Tenbyo.h"

namespace tenbyo {
// U8g2: use a full-buffer constructor (..._F_...), 128x64, rotation U8G2_R0.
template <class U8g2> void showU8g2(U8g2& d, const Canvas& c) {
  memcpy(d.getBufferPtr(), c.buf, sizeof c.buf);
  d.sendBuffer();
}
// Adafruit_SSD1306 or Adafruit_SH1106G, 128x64, rotation 0.
template <class Adafruit> void showAdafruit(Adafruit& d, const Canvas& c) {
  d.clearDisplay();                       // also marks the whole panel as changed
  memcpy(d.getBuffer(), c.buf, sizeof c.buf);
  d.display();
}
}  // namespace tenbyo
