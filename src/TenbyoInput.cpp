// SPDX-License-Identifier: MIT
#if __has_include(<Arduino.h>)             // the browser build has no pins
#include "TenbyoInput.h"
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif

namespace tenbyo {
static PressClock* g_clock = nullptr;
static int g_clockPin = 0;
static void IRAM_ATTR pressEdge() { g_clock->edge(digitalRead(g_clockPin) == LOW, millis()); }
void timePresses(int pin, PressClock& clock) {
  g_clock = &clock; g_clockPin = pin;
  pinMode(pin, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(pin), pressEdge, CHANGE);
}

Encoder::State Encoder::state_ = {0, 0, 0, 0};

void IRAM_ATTR Encoder::isr() {
  // Index: previous AB << 2 | current AB. Invalid jumps (bounce) count as 0.
  State& s = state_;
  uint8_t now = read();
  switch (s.last << 2 | now) {
    case 0x1: case 0x7: case 0xE: case 0x8: s.count = s.count - 1; break;
    case 0x2: case 0xB: case 0xD: case 0x4: s.count = s.count + 1; break;
  }
  s.last = now;
}
}  // namespace tenbyo
#endif
