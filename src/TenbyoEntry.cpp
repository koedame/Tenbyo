// SPDX-License-Identifier: MIT
#include "TenbyoEntry.h"
#include <string.h>

namespace tenbyo {
static int rnd(float f) { return f < 0 ? -(int)(0.5f - f) : (int)(f + 0.5f); }
static int wrap(int v, int n) { return (v % n + n) % n; }

void FieldEntry::begin(Field* f, int n, const char* s, bool secret) {
  f_ = f; n_ = n; s_ = s ? s : ""; at_ = 0; secret_ = secret; x_ = -1;
  for (int i = 0; i < n; i++) { if (f[i].v < f[i].lo) f[i].v = f[i].lo; if (f[i].v > f[i].hi) f[i].v = f[i].hi; }
}
Entry FieldEntry::update(const Keys& k) {
  if (!f_ || n_ <= 0) return Entry::Cancelled;
  Field& f = f_[at_];
  if (k.value) f.v = (int16_t)(f.lo + wrap(f.v - f.lo + k.value, f.hi - f.lo + 1));
  if (k.back) { if (at_ == 0) return Entry::Cancelled; at_--; }
  else if (k.ok) { if (at_ + 1 >= n_) return Entry::Done; at_++; }
  return Entry::Editing;
}
void FieldEntry::draw(Canvas& c, float dt) {
  if (!f_ || n_ <= 0) return;
  const int seps = (int)strlen(s_);
  const Font* font = &font::numM; int total = 0;
  for (int pass = 0; pass < 2; pass++) {                   // big numerals when they fit
    int dw = textWidth("0", *font); total = 0;
    for (int i = 0; i < n_; i++) {
      total += f_[i].digits * dw;
      if (i + 1 < n_ && i < seps) { char t[2] = {s_[i], 0}; total += s_[i] == ' ' ? 5 : textWidth(t, *font) + 1; }
    }
    if (total <= Width - 4) break;
    font = &font::body;
  }
  const bool big = font == &font::numM;
  const int y = big ? 31 : 35, h = big ? 17 : 10, dw = textWidth("0", *font);
  int x = 64 - total / 2, sx = 0, sw = 0;
  for (int i = 0; i < n_; i++) {
    int w = f_[i].digits * dw;
    if (i == at_) { sx = x; sw = w; }
    if (secret_ && i != at_) for (int d = 0; d < f_[i].digits; d++) c.rect(x + d * dw + dw / 2 - 3, y + h / 2 - 2, 5, 5);
    else {
      int32_t v = f_[i].v; bool neg = v < 0; if (neg) v = -v;
      char t[8]; int n = f_[i].digits < 7 ? f_[i].digits : 7; t[n] = 0;
      for (int d = n - 1; d >= 0; d--) { t[d] = '0' + v % 10; v /= 10; }
      if (neg) t[0] = '-';
      detail::say(c, t, x, y, *font);
      const auto heard = c.onText; c.onText = nullptr;
      for (int d = 0; d < n; d++) { char o[2] = {t[d], 0}; c.text(x + d * dw + (dw - textWidth(o, *font)) / 2, y, o, *font); }
      c.onText = heard;
    }
    x += w;
    if (i + 1 < n_ && i < seps) {
      if (s_[i] == ' ') x += 5;
      else { char t[2] = {s_[i], 0}; x = c.text(x, y, t, *font) + 1; }
    }
  }
  if (x_ < 0) { x_ = sx; w_ = sw; }
  x_ = approach(x_, sx, dt); w_ = approach(w_, sw, dt);
  const int a = rnd(x_) - 2, w = rnd(w_) + (big ? 2 : 3), m = a + w / 2;
  if (currentTheme().select == Theme::Select::Marker) c.rect(a, y + h + 2, w, 2);
  else c.rect(a, y - 3, w, h + 6, Ink::Invert);
  for (int i = 0; i < 4; i++) { c.rect(m - i, y - 10 + i, 1 + 2 * i, 1); c.rect(m - i, y + h + 9 - i, 1 + 2 * i, 1); }
}

// ---- Text ------------------------------------------------------------------
static const TextEntry::Set kSets[] = {
  {"abc", "abcdefghijklmnopqrstuvwxyz"}, {"ABC", "ABCDEFGHIJKLMNOPQRSTUVWXYZ"}, {"123", "0123456789"},
  {"#+=", " -_.@!?#$%&*+/=:;,'\"()[]{}<>\\|^`~"}};
enum { DONE, DEL, NEXT, FIRST };

static int u8len(const char* s) { uint8_t a = *s; int n = a < 0x80 ? 1 : a < 0xE0 ? 2 : a < 0xF0 ? 3 : 4, i = 1; while (i < n && s[i]) i++; return i; }
static int count(const char* s) { int n = 0; while (*s) { s += u8len(s); n++; } return n; }
static const char* at(const char* s, int i) { while (i-- > 0 && *s) s += u8len(s); return s; }

TextEntry::TextEntry() : sets_(kSets), count_(4) {}
void TextEntry::begin(char* b, int size, bool secret) { b_ = b; size_ = size; secret_ = secret; set_ = 0; at_ = FIRST; pos_ = FIRST; blink_.reset(); }
Entry TextEntry::update(const Keys& k) {
  if (!b_) return Entry::Cancelled;
  const int n = FIRST + count(sets_[set_].chars);
  if (k.step) at_ = wrap(at_ + k.step, n);
  if (k.back) return Entry::Cancelled;
  if (!k.ok) return Entry::Editing;
  int len = (int)strlen(b_);
  if (at_ == DONE) return Entry::Done;
  if (at_ == DEL) { if (len) { do len--; while (len && (b_[len] & 0xC0) == 0x80); b_[len] = 0; } }
  else if (at_ == NEXT) { set_ = (set_ + 1) % count_; }
  else {
    const char* p = at(sets_[set_].chars, at_ - FIRST); int m = u8len(p);
    if (len + m < size_) { memcpy(b_ + len, p, m); b_[len + m] = 0; }
  }
  blink_.reset();
  return Entry::Editing;
}
static void space(Canvas& c, int x, int y, Ink k) { c.rect(x - 3, y + 8, 7, 1, k); c.rect(x - 3, y + 6, 1, 2, k); c.rect(x + 3, y + 6, 1, 2, k); }
void TextEntry::draw(Canvas& c, float dt) {
  if (!b_) return;
  // the text so far, always showing its end
  const int y = HeadH + 3; int w = 0;
  if (secret_) { int n = count(b_); w = n ? (n - 1) * 6 + textWidth(at(b_, n - 1)) : 0; }
  else w = textWidth(b_);
  int x = w > 118 ? 119 - w : 2;
  const Canvas::Clip was = c.getClip();
  c.clipInside(0, HeadH, Width, 16);
  if (secret_) { int n = count(b_); for (int i = 0; i + 1 < n; i++) c.rect(x + i * 6 + 1, y + 3, 4, 4); if (n) c.text(x + (n - 1) * 6, y, at(b_, n - 1)); }
  else c.text(x, y, b_);
  c.setClip(was);
  blink_.add(dt);
  if (blink_.wrapped(900) < 450) c.rect(x + w + 1, y - 1, 1, 12);
  for (int i = 0; i < Width; i += 2) c.px(i, 32);
  if ((int)strlen(b_) + 1 >= size_) c.dither(122, HeadH + 3, 6, 10);   // full
  // the wheel
  const char* set = sets_[set_].chars; const int n = FIRST + count(set), cell = 14, wy = 37;
  if (at_ - pos_ > n / 2.0f) pos_ += n;
  if (pos_ - at_ > n / 2.0f) pos_ -= n;
  pos_ = approach(pos_, at_, dt, 40);
  const int near = rnd(pos_), reach = n > 9 ? 5 : (n - 1) / 2;
  for (int i = near - reach; i <= near + reach; i++) {
    int cx = 64 + rnd((i - pos_) * cell), k = wrap(i, n);
    if (k < FIRST) c.icon(cx - 4, wy + 1, k == DONE ? Icon::Check : k == DEL ? Icon::Backspace : Icon::Shift);
    else {
      const char* p = at(set, k - FIRST); char t[5]; int m = u8len(p); memcpy(t, p, m); t[m] = 0;
      if (t[0] == ' ') space(c, cx, wy, Ink::On); else c.text(cx - (textWidth(t) - 1) / 2, wy, t);
    }
  }
  if (currentTheme().select == Theme::Select::Marker) c.rect(58, wy + 12, 13, 2); else c.rect(57, wy - 3, 15, 15, Ink::Invert);
  // which set is active
  int tw = 0; for (int i = 0; i < count_; i++) tw += textWidth(sets_[i].name, font::small) + 8;
  x = 64 - (tw - 8) / 2;
  for (int i = 0; i < count_; i++) {
    int e = c.text(x, 54, sets_[i].name, font::small);
    if (i == set_) c.rect(x, 63, e - x - 1, 1);
    x = e + 8;
  }
}
}  // namespace tenbyo
