// QR codes for 64px panels: up to 53 bytes, drawn at 2x2 px per module.
// SPDX-License-Identifier: MIT
#pragma once
#include "Tenbyo.h"

namespace tenbyo {
class QR {
 public:
  static constexpr int MaxBytes = 53;
  bool make(const char* text);             // false if the text is longer than MaxBytes
  int size() const { return n_; }          // modules per side: 21, 25 or 29
  bool module(int x, int y) const { return rows_[y] >> x & 1; }
  void draw(Canvas& c, int x) const;       // a lit 64x64 square with dark modules, left edge at x
 private:
  uint32_t rows_[29]; uint8_t n_ = 0;
};
// Builds "WIFI:T:WPA;S:...;P:...;;" with escaping. Empty password = open network. False if it does not fit.
bool wifiText(char* out, int size, const char* ssid, const char* password);
}  // namespace tenbyo
