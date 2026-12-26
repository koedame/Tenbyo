// Pin readers for Keys. Switches go between the pin and GND (internal pull-ups).
// SPDX-License-Identifier: MIT
#pragma once
#include <Arduino.h>
#include "Tenbyo.h"

namespace tenbyo {
inline bool pressed(int pin) { return digitalRead(pin) == LOW; }

void timePresses(int pin, PressClock& clock);

// Rotary encoder read by interrupts, so no detent is lost while a frame is being sent.
// One instance per sketch. Both pins must support interrupts.
class Encoder {
 public:
  // countsPerDetent: 4 for most modules (KY-040), 2 for half-step parts.
  bool begin(int pinA, int pinB, int countsPerDetent = 4) {
    state_.a = pinA; state_.b = pinB; per_ = countsPerDetent > 0 ? countsPerDetent : 4;
    pinMode(pinA, INPUT_PULLUP); pinMode(pinB, INPUT_PULLUP);
    state_.last = read(); state_.count = 0; rest_ = 0;
    attachInterrupt(digitalPinToInterrupt(pinA), isr, CHANGE);
    attachInterrupt(digitalPinToInterrupt(pinB), isr, CHANGE);
    return true;
  }
  int take() {                             // detents since the previous call, + is clockwise
    noInterrupts(); int n = state_.count; state_.count = 0; interrupts();
    rest_ += n;
    int d = rest_ / per_;
    rest_ -= d * per_;
    return d;
  }
 private:
  struct State { int a, b; uint8_t last; volatile int count; };
  static State state_;
  static uint8_t read() { return (digitalRead(state_.a) ? 2 : 0) | (digitalRead(state_.b) ? 1 : 0); }
  static void isr();                       // in the .cpp file: the ESP32 linker rejects an inline function in IRAM
  int per_ = 4, rest_ = 0;
};
}  // namespace tenbyo
