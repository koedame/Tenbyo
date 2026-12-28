// Editors for values that a ruler cannot handle: times, addresses, PINs and text.
// SPDX-License-Identifier: MIT
#pragma once
#include "Tenbyo.h"

namespace tenbyo {
enum class Entry : uint8_t { Editing, Done, Cancelled };

struct Field { int16_t v, lo, hi; uint8_t digits; };
// Edits several numbers in turn: 23:59, 2026-12-25, 192.168.0.1, a 4-digit PIN...
// OK goes to the next field and finishes after the last; Back goes to the previous one.
class FieldEntry {
 public:
  // seps: one character between neighbouring fields, e.g. ":" or "--" or "...". Space leaves a gap.
  void begin(Field* fields, int count, const char* seps, bool secret = false);
  Entry update(const Keys& k);
  void draw(Canvas& c, float dtMs);
  int current() const { return at_; }
 private:
  Field* f_ = nullptr; const char* s_ = ""; int8_t n_ = 0, at_ = 0; bool secret_ = false; float x_ = -1, w_ = 0;
};

// Types text with a wheel of characters. The wheel also holds "finish", "delete" and "next set".
class TextEntry {
 public:
  struct Set { const char* name; const char* chars; };     // UTF-8; name is shown in the 8px font
  // Edits buf in place (size includes the terminator). secret shows only the last character.
  void begin(char* buf, int size, bool secret = false);
  void sets(const Set* s, int count) { sets_ = s; count_ = count; }   // default: abc ABC 123 #+=
  Entry update(const Keys& k);
  void draw(Canvas& c, float dtMs);
 private:
  const Set* sets_; int count_; char* b_ = nullptr; int size_ = 0; int set_ = 0, at_ = 3; bool secret_ = false;
  float pos_ = 3;
  Elapsed blink_;
 public:
  TextEntry();
};
}  // namespace tenbyo
