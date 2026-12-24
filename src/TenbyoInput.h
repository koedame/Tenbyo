// Pin readers for Keys. Switches go between the pin and GND (internal pull-ups).
// SPDX-License-Identifier: MIT
#pragma once
#include <Arduino.h>
#include "Tenbyo.h"
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif

namespace tenbyo {
inline bool pressed(int pin) { return digitalRead(pin) == LOW; }

// Rotary encoder read by interrupts, so no detent is lost while a frame is being sent.
// One instance per sketch. Both pins must support interrupts.
class Encoder {
 public:
  // countsPerDetent: 4 for most modules (KY-040), 2 for half-step parts.
  bool begin(int pinA, int pinB, int countsPerDetent = 4) {
    st().a = pinA; st().b = pinB; per_ = countsPerDetent > 0 ? countsPerDetent : 4;
    pinMode(pinA, INPUT_PULLUP); pinMode(pinB, INPUT_PULLUP);
    st().last = read(); st().count = 0; rest_ = 0;
    attachInterrupt(digitalPinToInterrupt(pinA), isr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(pinB), isr, CHANGE);
    return true;
  }
  int take() {                             // detents since the previous call, + is clockwise
    noInterrupts(); int n = st().count; st().count = 0; interrupts();
    rest_ += n;
    int d = rest_ / per_;
    rest_ -= d * per_;
    return d;
  }
 private:
  struct State { int a, b; uint8_t last; volatile int count; };
  static State& st() { return Holder<0>::s; }
  template <int N> struct Holder { static State s; };
  static uint8_t read() { return (digitalRead(st().a) ? 2 : 0) | (digitalRead(st().b) ? 1 : 0); }
  static void IRAM_ATTR isr() {
    // Index: previous AB << 2 | current AB. Invalid jumps (bounce) count as 0.
    State& s = st();
    uint8_t now = read();
    switch (s.last << 2 | now) {
      case 0x1: case 0x7: case 0xE: case 0x8: s.count = s.count - 1; break;
      case 0x2: case 0xB: case 0xD: case 0x4: s.count = s.count + 1; break;
    }
    s.last = now;
  }
  int per_ = 4, rest_ = 0;
};
template <int N> Encoder::State Encoder::Holder<N>::s = {0, 0, 0, 0};
}  // namespace tenbyo
