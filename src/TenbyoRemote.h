// Lets a PC read the screen of a running board and press its buttons, one line of text at a time.
// extras/remote.py is the PC side. Nothing here touches a serial port: you hand over the bytes,
// so it works with Serial, a UART on ESP-IDF, stdin on Linux or a socket.
//
// Requests:  "tb shot"   "tb key up|down|ok|back <ms>"   "tb turn <detents>"   "tb idle" (is everything released?)
// Replies:   "tb:shot <hex>"   "tb:ok"   "tb:busy"   "tb:err"
// SPDX-License-Identifier: MIT
#pragma once
#include <stdlib.h>
#include <string.h>
#include "Tenbyo.h"

namespace tenbyo {
class Remote {
 public:
  bool up = false, down = false, ok = false, back = false;  // held by the PC during this frame
  int turn = 0;                                             // encoder detents from the PC in this frame

  // Call once per frame, before reading the buttons.
  void frame(float dtMs) {
    const bool holding = left_ > 0;
    up = holding && key_ == 0; down = holding && key_ == 1; ok = holding && key_ == 2; back = holding && key_ == 3;
    if (holding) {                           // Keys counts a hold from the first frame it sees, so that frame takes no time
      if (seen_) left_ -= dtMs;
      seen_ = true;
    } else if (!turn_) busy_ = false;          // the sketch has seen a frame with everything released
    turn = turn_; turn_ = 0;
  }

  // Call for every byte received. write(const char*) sends the reply back. -1 (nothing received) is ignored.
  // Lines that do not start with "tb " are left alone, so the port can carry your own commands too.
  template <class Write> void feed(int ch, const Canvas& c, Write write) {
    if (ch < 0) return;
    if (ch != '\n' && ch != '\r') {
      if (len_ < MaxLine) line_[len_++] = (char)ch; else tooLong_ = true;
      return;
    }
    line_[len_] = 0;
    const bool request = !tooLong_ && !strncmp(line_, "tb ", 3);
    len_ = 0; tooLong_ = false;
    if (!request) return;
    const char* r = line_ + 3;
    if (!strcmp(r, "shot")) shot(c, write);
    else if (!strcmp(r, "idle")) write(busy_ ? "tb:busy\n" : "tb:ok\n");
    else write(press(r));
  }

 private:
  static constexpr int MaxLine = 31, MaxMs = 10000, MaxTurn = 100, ChunkBytes = 32;

  template <class Write> static void shot(const Canvas& c, Write write) {
    static const char digits[] = "0123456789abcdef";
    write("tb:shot ");
    for (int at = 0; at < (int)sizeof c.buf; at += ChunkBytes) {
      char hex[2 * ChunkBytes + 1];
      for (int i = 0; i < ChunkBytes; i++) {
        hex[2 * i] = digits[c.buf[at + i] >> 4];
        hex[2 * i + 1] = digits[c.buf[at + i] & 15];
      }
      hex[2 * ChunkBytes] = 0;
      write(hex);
    }
    write("\n");
  }

  static bool number(const char* s, long lo, long hi, long* out) {
    char* end;
    *out = strtol(s, &end, 10);
    return end != s && !*end && *out >= lo && *out <= hi;
  }

  const char* press(const char* r) {
    static const char* const names[] = {"up ", "down ", "ok ", "back "};
    long n;
    if (!strncmp(r, "turn ", 5)) {
      if (!number(r + 5, -MaxTurn, MaxTurn, &n) || !n) return "tb:err\n";
      if (busy_) return "tb:busy\n";
      turn_ = (int)n; busy_ = true;
      return "tb:ok\n";
    }
    if (!strncmp(r, "key ", 4))
      for (uint8_t k = 0; k < 4; k++) {
        const size_t len = strlen(names[k]);
        if (strncmp(r + 4, names[k], len)) continue;
        if (!number(r + 4 + len, 1, MaxMs, &n)) break;
        if (busy_) return "tb:busy\n";
        key_ = k; left_ = (float)n; busy_ = true; seen_ = false;
        return "tb:ok\n";
      }
    return "tb:err\n";
  }

  char line_[MaxLine + 1];
  int len_ = 0, turn_ = 0;
  float left_ = 0;
  uint8_t key_ = 0;
  bool busy_ = false, seen_ = false, tooLong_ = false;
};
}  // namespace tenbyo
