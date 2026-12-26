// Minimal host stand-in for the Arduino core.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
enum { LOW, HIGH, INPUT_PULLUP, OUTPUT, CHANGE };
#define constrain(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))
#define digitalPinToInterrupt(p) (p)
inline uint32_t g_ms = 0;
inline int g_level[64];
inline void (*g_isr)() = nullptr;
inline void pinMode(int p, int m) { if (m == INPUT_PULLUP) g_level[p] = 1; }
inline int digitalRead(int p) { return g_level[p]; }
inline void digitalWrite(int p, int v) { g_level[p] = v; }
inline uint32_t millis() { return g_ms; }
inline void delay(int) {}
inline void noInterrupts() {}
inline void interrupts() {}
inline void attachInterrupt(int, void (*f)(), int) { g_isr = f; }
struct FakeSerial { void begin(long) {} int available() { return 0; } int read() { return -1; } void print(const char*) {} };
inline FakeSerial Serial;

// Panel memory as the controller sees it: 132 columns, SSD1306 windowed or SH1106 paged.
struct FakePanel {
  bool sh = false; uint8_t ram[8][132]; int c = 0, p = 0, c0 = 0, c1 = 127, p0 = 0, p1 = 7; long bytes = 0;
  int seg = 0, com = 0, contrast = -1; bool on = false;
  FakePanel() { memset(ram, 0x5A, sizeof ram); }
  void data(uint8_t v) {
    bytes++;
    if (c < 132) ram[p][c] = v;
    c++;
    if (!sh && c > c1) { c = c0; if (++p > p1) p = p0; }
  }
  void cmd(const uint8_t* b, int n) {
    for (int i = 0; i < n; i++) {
      uint8_t k = b[i];
      if (k == 0x81 && i + 1 < n) contrast = b[i + 1];
      if (k == 0xAE || k == 0xAF) on = k == 0xAF;
      if (k == 0xA0 || k == 0xA1) seg = k;
      if (k == 0xC0 || k == 0xC8) com = k;
      if (k == 0xD5 || k == 0xA8 || k == 0xD3 || k == 0xDA || k == 0x81 || k == 0xD9 || k == 0xDB || k == 0xAD || k == 0x8D || (!sh && k == 0x20)) i++;
      else if (!sh && k == 0x21) { c0 = c = b[i + 1]; c1 = b[i + 2]; i += 2; }
      else if (!sh && k == 0x22) { p0 = p = b[i + 1]; p1 = b[i + 2]; i += 2; }
      else if (sh && k >= 0xB0 && k <= 0xB7) p = k & 7;
      else if (sh && k < 0x10) c = (c & 0xF0) | k;
      else if (sh && k < 0x20) c = (c & 15) | (k & 15) << 4;
    }
  }
  bool equals(const uint8_t* buf) const {
    for (int y = 0; y < 8; y++) if (memcmp(ram[y] + (sh ? 2 : 0), buf + y * 128, 128)) return false;
    return true;
  }
};
