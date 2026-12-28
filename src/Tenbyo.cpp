// SPDX-License-Identifier: MIT
#include "Tenbyo.h"
#include <string.h>
#include "TenbyoFont.h"

namespace tenbyo {
constexpr int RAIL = 125;    // left edge of the scroll rail
constexpr int BAR_W = 119;   // width of the selection bar

namespace theme {
const Theme link = {Theme::Head::Leader, Theme::Select::Link, true};
const Theme band = {Theme::Head::Band, Theme::Select::Bar, true};
const Theme quiet = {Theme::Head::Rule, Theme::Select::Marker, false};
}
static Theme T = {Theme::Head::Leader, Theme::Select::Link, true};
void setTheme(const Theme& t) { T = t; }
const Theme& currentTheme() { return T; }
static const uint8_t (*extraIcons)[8] = nullptr;
static uint8_t extraIconCount = 0;
void setExtraIcons(const uint8_t (*i)[8], uint8_t n) { extraIcons = i; extraIconCount = n; }
static const Font *extraSmall = nullptr, *extraBody = nullptr;
void setExtraFonts(const Font* a, const Font* b) { extraSmall = a; extraBody = b; }

static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int rnd(float f) { return f < 0 ? -(int)(0.5f - f) : (int)(f + 0.5f); }

void Canvas::clear() { memset(buf, 0, sizeof buf); }
static int endOf(int a, int len) { return (int)((long long)a + len > 0x3FFFFFFF ? 0x3FFFFFFF : (long long)a + len); }
void Canvas::clip(int x, int y, int w, int h) {
  x0_ = imax(0, x); y0_ = imax(0, y); x1_ = imin(Width, endOf(x, w)); y1_ = imin(Height, endOf(y, h));
}
void Canvas::setClip(const Clip& k) { x0_ = imax(0, k.x0); y0_ = imax(0, k.y0); x1_ = imin(Width, k.x1); y1_ = imin(Height, k.y1); }
void Canvas::clipInside(int x, int y, int w, int h) {
  x0_ = imax(x0_, x); y0_ = imax(y0_, y); x1_ = imin(x1_, endOf(x, w)); y1_ = imin(y1_, endOf(y, h));
}
void Canvas::px(int x, int y, Ink k) {
  if (x < x0_ || x >= x1_ || y < y0_ || y >= y1_) return;
  uint8_t& b = buf[(y >> 3) * Width + x];
  uint8_t m = 1 << (y & 7);
  if (k == Ink::On) b |= m; else if (k == Ink::Off) b &= ~m; else b ^= m;
}
bool Canvas::get(int x, int y) const { if (x < 0 || x >= Width || y < 0 || y >= Height) return false;
  return buf[(y >> 3) * Width + x] >> (y & 7) & 1; }
void Canvas::rect(int x, int y, int w, int h, Ink k) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) px(i, j, k);
}
void Canvas::frame(int x, int y, int w, int h, Ink k) {
  if (w <= 0 || h <= 0) return;
  rect(x, y, w, 1, k); rect(x, y + h - 1, w, 1, k);
  rect(x, y + 1, 1, h - 2, k); rect(x + w - 1, y + 1, 1, h - 2, k);
}
template <class F> static void walk(int x0, int y0, int x1, int y1, F at) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
  int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
  for (;;) {
    at(x0, y0);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * e;
    if (e2 >= dy) { e += dy; x0 += sx; }
    if (e2 <= dx) { e += dx; y0 += sy; }
  }
}
void Canvas::line(int x0, int y0, int x1, int y1, int dash) {
  int n = 0;
  walk(x0, y0, x1, y1, [&](int x, int y) { if (!dash || n++ % dash == 0) px(x, y); });
}
void Canvas::dither(int x, int y, int w, int h) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) if (((i + j) & 1) == 0) px(i, j);
}

static uint16_t utf8(const char*& s) {
  uint8_t a = *s++;
  if (a < 0x80) return a;
  int n = a < 0xE0 ? 1 : a < 0xF0 ? 2 : 3;
  uint32_t r = a & (0x3F >> n);
  while (n-- && (*s & 0xC0) == 0x80) r = r << 6 | (*s++ & 63);
  return r > 0xFFFF ? 0xFFFD : r;
}
static const Glyph* search(const Font& f, uint16_t cp) {
  int lo = 0, hi = f.count - 1;
  while (lo <= hi) {
    int m = (lo + hi) / 2;
    if (f.glyphs[m].cp == cp) return &f.glyphs[m];
    if (f.glyphs[m].cp < cp) lo = m + 1; else hi = m - 1;
  }
  return nullptr;
}
// Looks in f first, then in the extra font registered for that size.
static const Glyph* find(const Font& f, uint16_t cp, const uint8_t*& bits) {
  const Glyph* g = search(f, cp);
  bits = f.bits;
  const Font* e = &f == &font::small ? extraSmall : &f == &font::body ? extraBody : nullptr;
  if (!g && e) { g = search(*e, cp); bits = e->bits; }
  return g;
}
int textWidth(const char* s, const Font& f) {
  int w = 0;
  const uint8_t* b;
  while (*s) { const Glyph* g = find(f, utf8(s), b); w += g ? g->adv : f.height / 2 + 1; }
  return w;
}
void detail::say(const Canvas& c, const char* s, int x, int y, const Font& f, int scale) {
  if (!c.onText || !*s) return;
  const Canvas::Clip k = c.getClip();
  if (imax(x, k.x0) < imin(x + scale * textWidth(s, f), k.x1) && imax(y, k.y0) < imin(y + scale * f.height, k.y1)) c.onText(s, x, y);
}
int Canvas::text(int x, int y, const char* s, const Font& f, Ink k) {
  detail::say(*this, s, x, y, f);
  while (*s) {
    const uint8_t* b;
    const Glyph* g = find(f, utf8(s), b);
    if (!g) { frame(x, y + 1, f.height / 2, f.height - 2, k); x += f.height / 2 + 1; continue; }  // missing glyph
    b += g->off;
    int stride = (g->w + 7) / 8;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++)
        if (b[j * stride + (i >> 3)] & (0x80 >> (i & 7))) px(x + g->x + i, y + g->y + j, k);
    x += g->adv;
  }
  return x;
}
static void bigText(Canvas& c, int x, int y, const char* s) {
  detail::say(c, s, x, y, font::body, 2);
  while (*s) {
    const uint8_t* b;
    const Glyph* g = find(font::body, utf8(s), b);
    if (!g) { c.frame(x, y + 2, font::body.height, 2 * (font::body.height - 2)); x += font::body.height + 2; continue; }
    b += g->off;
    const int stride = (g->w + 7) / 8;
    for (int j = 0; j < g->h; j++)
      for (int i = 0; i < g->w; i++)
        if (b[j * stride + (i >> 3)] & (0x80 >> (i & 7))) c.rect(x + 2 * (g->x + i), y + 2 * (g->y + j), 2, 2);
    x += 2 * g->adv;
  }
}
int Canvas::textR(int xr, int y, const char* s, const Font& f, Ink k) {
  int x = xr - textWidth(s, f) + 1; text(x, y, s, f, k); return x;
}
int Canvas::textC(int xc, int y, const char* s, const Font& f, Ink k) {
  return text(xc - textWidth(s, f) / 2, y, s, f, k);
}
void Canvas::icon(int x, int y, Icon ic, Ink k, uint8_t sc) {
  const uint8_t* b;
  uint8_t i = (uint8_t)ic;
  if (i < (uint8_t)Icon::Count) b = ICONS[i];
  else if (i >= CustomIconBase && i - CustomIconBase < extraIconCount) b = extraIcons[i - CustomIconBase];
  else return;
  for (int j = 0; j < 8; j++) for (int n = 0; n < 8; n++)
    if (b[j] & (0x80 >> n)) rect(x + n * sc, y + j * sc, sc, sc, k);
}
void Canvas::image(int x, int y, int w, int h, const uint8_t* b, Ink k) {
  const int stride = (w + 7) / 8;
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
    if (b[j * stride + (i >> 3)] & (0x80 >> (i & 7))) px(x + i, y + j, k);
}
char* format(int32_t v, uint8_t dec, char* o) {
  if (v == NoValue) return append(o, "--");
  uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
  if (v < 0) *o++ = '-';
  char t[10]; int n = 0;
  if (dec > 9) dec = 9;
  do { t[n++] = '0' + u % 10; u /= 10; } while (u || n <= dec);
  while (n) { *o++ = t[--n]; if (n == dec && n) *o++ = '.'; }
  *o = 0; return o;
}
char* append(char* e, const char* s) { while (s && *s) *e++ = *s++; *e = 0; return e; }
char* append(char* e, const char* s, const char* limit) {
  if (e >= limit) return e;
  while (s && *s) {
    const uint8_t b = (uint8_t)*s;
    int n = b < 0xC0 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 4;
    if (e + n >= limit) break;
    for (int i = 0; i < n; i++) if (!s[i]) { n = i; break; }
    for (int i = 0; i < n; i++) *e++ = *s++;
    if (!n) break;
  }
  *e = 0; return e;
}
char* formatTime(int32_t s, char* o) {
  if (s == NoValue) return format(s, 0, o);
  if (s < 0) { *o++ = '-'; s = -s; }
  int32_t h = s / 3600; int m = s / 60 % 60;
  if (h) { o = format(h, 0, o); *o++ = ':'; }
  *o++ = '0' + m / 10; *o++ = '0' + m % 10; *o++ = ':';
  *o++ = '0' + s % 60 / 10; *o++ = '0' + s % 10; *o = 0;
  return o;
}
char* formatAge(int32_t s, char* o) {
  if (s == NoValue) return format(s, 0, o);
  if (s < 0) s = 0;
  const bool m = s >= 60, h = s >= 3600, d = s >= 86400;
  return append(format(d ? s / 86400 : h ? s / 3600 : m ? s / 60 : s, 0, o), d ? "d" : h ? "h" : m ? "m" : "s");
}
static int charWidth(uint16_t cp, const Font& f) {
  const uint8_t* b; const Glyph* g = find(f, cp, b);
  return g ? g->adv : f.height / 2 + 1;
}
static bool noLineStart(uint16_t c) {
  static const uint16_t k[] = {'!', ')', ',', '.', ':', ';', '?', '%', 0x2026, 0x3001, 0x3002, 0x300D, 0x300F, 0x30FC, 0x3063, 0x30C3,
                               0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x30A1, 0x30A3, 0x30A5, 0x30A7, 0x30A9, 0x3083, 0x3085, 0x3087, 0x30E3, 0x30E5, 0x30E7, 0xFF01, 0xFF09, 0xFF1F, 0x2103};
  for (uint16_t x : k) if (x == c) return true;
  return false;
}
const char* wrapLine(const char* s, int w, const char** next, const Font& f) {
  const char *p = s, *brk = nullptr, *brkNext = nullptr;   // last place where the line may end
  int x = 0; uint16_t prev = 0;
  while (*p) {
    const char* q = p; uint16_t cp = utf8(q);
    if (cp == '\n') { *next = q; return p; }
    if (p > s && cp != ' ' && (cp >= 0x2E80 || prev >= 0x2E80) && !noLineStart(cp)) { brk = p; brkNext = p; }
    if (cp == ' ') { brk = p; brkNext = q; }
    x += charWidth(cp, f);
    if (x - 1 > w && cp != ' ' && p > s) {                 // the trailing pixel of a glyph is blank
      if (!brk || brk == s) brk = brkNext = p;             // one word wider than the line: cut it
      *next = brkNext; return brk;
    }
    prev = cp; p = q;
  }
  *next = p; return p;
}
static float fmodF(float a, float b) {
  const float n = a / b;
  if (!(n > 0 && n < 2e9f)) return 0;
  const float r = a - b * (int32_t)n;
  return r > 0 && r < b ? r : 0;
}
void Elapsed::add(float dt) {
  if (!(dt > 0)) return;
  underOneMs += dt;
  const uint32_t whole = underOneMs < 4e9f ? (uint32_t)underOneMs : 4000000000u;
  underOneMs = underOneMs < 4e9f ? underOneMs - whole : 0;
  const uint32_t before = ms;
  ms += whole;
  if (ms < before) ms = (0u - PingPongPeriod) | (ms % PingPongPeriod);
}
float Elapsed::pingPong() const {
  const uint32_t phase = ms % PingPongPeriod;
  return (float)(ms < PingPongPeriod ? ms : phase < PingPongPeriod / 2 ? PingPongPeriod - phase : phase);
}
float approach(float cur, float target, float dt, float tau) {
  float k = dt / (tau + dt);
  cur += (target - cur) * k;
  float d = target - cur;
  return d < 0.02f && d > -0.02f ? target : cur;
}

// ---- Components ------------------------------------------------------------
void header(Canvas& c, const char* title, const char* status, Icon ic) {
  const bool band = T.head == Theme::Head::Band;
  const Ink k = band ? Ink::Off : Ink::On;
  if (band) c.rect(0, 0, Width, 14);
  int r = Width - (band ? 2 : 0);
  if (ic != Icon::None) { r -= 8; c.icon(r, 3, ic, k); r -= 2; }
  if (status) r = c.textR(r - 1, 2, status, font::body, k) - 1;
  const Canvas::Clip was = c.getClip();
  c.clipInside(0, 0, r - 2, HeadH);        // the status wins over a long title
  int l = c.text(band ? 3 : 1, 2, title, font::body, k) + 2;
  c.setClip(was);
  if (T.head == Theme::Head::Leader) for (int x = (l + 3) & ~3; x < r - 2; x += 4) c.px(x, 7);
  if (T.head == Theme::Head::Rule) c.rect(0, 14, Width, 1);
}

// Draws the spinner, battery, signal and text from the right; returns the x where they start.
static int status(Canvas& c, const Status& s, int r, Ink k) {
  if (s.busy >= 0) { r -= 8; spinner(c, r, 3, s.busy, k); r -= 3; }
  if (s.battery >= 0) { r -= 13; battery(c, r, 3, s.battery, s.charging, k); r -= 3; }
  if (s.signal >= 0) { r -= 9; signal(c, r, 3, s.signal, k); r -= 3; }
  if (s.text) r = c.textR(r - 1, 2, s.text, font::body, k) - 1;
  return r;
}
void header(Canvas& c, const char* title, const Status& s, Icon ic) {
  // Same frame as the simple header: measure with the status, then draw it on top.
  const bool band = T.head == Theme::Head::Band;
  const Ink k = band ? Ink::Off : Ink::On;
  if (band) c.rect(0, 0, Width, 14);
  int r = status(c, s, Width - (band ? 2 : 0), k);
  if (ic != Icon::None) { r -= 8; c.icon(r, 3, ic, k); r -= 2; }
  const Canvas::Clip was = c.getClip();
  c.clipInside(0, 0, r - 2, HeadH);
  int l = c.text(band ? 3 : 1, 2, title, font::body, k) + 2;
  c.setClip(was);
  if (T.head == Theme::Head::Leader) for (int x = (l + 3) & ~3; x < r - 2; x += 4) c.px(x, 7);
  if (T.head == Theme::Head::Rule) c.rect(0, 14, Width, 1);
}

void toggle(Canvas& c, int x, int y, bool on) {
  if (on) { c.rect(x, y, 15, 8); c.rect(x + 9, y + 2, 4, 4, Ink::Off); }
  else    { c.frame(x, y, 15, 8); c.rect(x + 2, y + 2, 4, 4); }
}

void List::move(int d, int n) { if (n > 0) sel = ((sel + d) % n + n) % n; }
void List::draw(Canvas& c, const Item* it, int n, float dt) {
  draw(c, [](int i, const void* p) { return static_cast<const Item*>(p)[i]; }, it, n, dt);
}
void List::draw(Canvas& c, Item (*at)(int, const void*), const void* ctx, int n, float dt) {
  const int vis = BodyH / RowH;
  if (n <= 0) return;
  if (sel >= n) sel = n - 1;
  if (sel < 0) sel = 0;
  // First visible row to settle on; only the travel towards it is fractional.
  int want = (int)(top_ + 0.999f);
  if (sel > want + vis - 1) want = sel - vis + 1;
  if (want > sel) want = sel;
  want = imax(0, imin(want, n - vis));
  if (first_) { top_ = want; pos_ = sel; first_ = false; }
  top_ = approach(top_, want, dt); pos_ = approach(pos_, sel, dt);

  if (sel == was_) still_.add(dt); else still_.reset();
  was_ = sel;
  const bool marker = T.select == Theme::Select::Marker;
  const Canvas::Clip was = c.getClip();
  for (int i = 0; i < n; i++) {
    int y = HeadH + rnd((i - top_) * RowH);
    if (y <= HeadH - RowH || y >= Height) continue;
    const Item it = at(i, ctx);
    c.setClip(was); c.clipInside(0, HeadH, Width, BodyH);
    int x = marker ? 5 : 3, r = BAR_W;
    if (it.icon != Icon::None) { c.icon(x, y + 2, it.icon); x += 12; }
    int left = 0;
    if (it.level >= 0) { signal(c, 107, y + 2, it.level); left = 11; r = 105; }
    if (it.toggle) { toggle(c, 100 - left, y + 2, *it.toggle); r = 98 - left; }
    else {
      int end = 115 - left;
      if (it.mark != Icon::None) { c.icon(107 - left, y + 2, it.mark); r = end = 105 - left; }
      if (it.value) r = c.textR(end, y + 1, it.value) - 2;
    }
    c.setClip(was); c.clipInside(0, HeadH, r, BodyH);   // the value wins over a long label
    if (i == sel) marquee(c, x, y + 1, r - x - 1, it.label, still_.wrapped());
    else c.text(x, y + 1, it.label);
  }
  c.setClip(was); c.clipInside(0, HeadH, Width, BodyH);
  const int th = imax(8, BodyH * vis / imax(n, vis));
  const int ty = HeadH + (n > 1 ? rnd(pos_ * (BodyH - th) / (n - 1)) : 0);
  const int by = HeadH + rnd((pos_ - top_) * RowH);
  if (n <= vis) {                          // nothing to scroll: no rail, full-width bar
    if (!marker) c.rect(0, by, Width, RowH, Ink::Invert);
    else { c.rect(0, by + 1, 3, RowH - 2); for (int x = 5; x < Width; x += 2) c.px(x, by + RowH - 1); }
    c.setClip(was);
    return;
  }
  for (int y = HeadH + 1; y < Height; y += 3) c.px(126, y);
  if (marker) {
    c.rect(126, ty, 1, th);
    c.rect(0, by + 1, 3, RowH - 2);
    for (int x = 5; x < BAR_W; x += 2) c.px(x, by + RowH - 1);
  } else {
    c.rect(RAIL, ty, 3, th);
    c.rect(0, by, BAR_W, RowH, Ink::Invert);
  }
  if (T.select == Theme::Select::Link) {   // bar, wedge and thumb read as one shape
    const int span = RAIL - BAR_W;
    for (int i = 0; i < span; i++) {
      int a = by + (ty - by) * (i + 1) / (span + 1);
      int b = by + RowH + (ty + th - by - RowH) * (i + 1) / (span + 1);
      c.rect(BAR_W + i, a, 1, b - a);
    }
  }
  c.setClip(was);
}

void readout(Canvas& c, int x, int y, int32_t v, const char* unit, const Font& f, uint8_t dec) {
  char t[14]; format(v, dec, t);
  int e = c.text(x, y, t, f);
  if (unit) c.text(e + 1, y, unit);
}

void ruler(Canvas& c, float v, int lo, int hi, int step, const char* unit, uint8_t dec) {
  if (step <= 0) return;
  char t[14]; format(rnd(v), dec, t);
  int w = textWidth(t, font::numM), x = 64 - w / 2;
  c.text(x, HeadH + 3, t, font::numM);
  if (unit) c.text(x + w + 2, HeadH + 3, unit);
  const int gap = 6, y = 45, near = (int)(v / step);
  for (int i = near - 12; i <= near + 12; i++) {
    int tv = i * step;
    if (tv < lo || tv > hi) continue;
    int tx = 64 + rnd((tv - v) * gap / step);
    bool major = i % 5 == 0;
    c.rect(tx, y, 1, major ? 8 : 4);
    if (major) { format(tv, dec, t); c.textC(tx + 1, y + 10, t, font::small); }
  }
  // Beyond the limits the scale becomes a checkered wall.
  int wl = 64 + rnd((lo - v) * gap / step), wr = 64 + rnd((hi - v) * gap / step);
  c.dither(0, y, imax(0, wl - 1), 8);
  c.dither(imax(0, wr + 2), y, imax(0, Width - wr - 2), 8);
  for (int i = 0; i < 4; i++) c.rect(61 + i, y - 6 + i, 7 - 2 * i, 1);
  c.rect(64, y - 2, 1, 10);
}

void spark(Canvas& c, int x, int y, int w, int h, const uint8_t* v, int n, int ref) {
  if (ref >= 0) { int ry = y + h - 1 - ref * (h - 1) / 255; for (int i = x; i < x + w; i += 3) c.px(i, ry); }
  if (n <= 0 || w <= 1) return;
  int px = 0, py = 0;
  for (int i = 0; i < n; i++) {
    int cx = x + i * (w - 1) / imax(1, n - 1), cy = y + h - 1 - v[i] * (h - 1) / 255;
    if (i) c.line(px, py, cx, cy);
    px = cx; py = cy;
  }
  c.rect(px - 1, py - 1, 3, 3);
}

void meter(Canvas& c, int x, int y, int w, int cells, float v) {
  if (cells <= 0) return;
  float f = (v < 0 ? 0 : v > 1 ? 1 : v) * cells;
  int cw = (w + 1) / cells;
  for (int i = 0; i < cells; i++) {
    int cx = x + i * cw;
    if (f >= i + 1) c.rect(cx, y, cw - 1, 8);
    else { c.rect(cx, y + 7, cw - 1, 1); if (f > i) c.rect(cx, y, imax(1, rnd((f - i) * (cw - 1))), 8); }
  }
}

void profile(Canvas& c, const Knot* k, int n, float sec, const char* unit) {
  if (n < 2 || k[n - 1].sec == 0) return;
  if (sec < 0) sec = 0;
  if (sec > k[n - 1].sec) sec = k[n - 1].sec;
  const int top = 30, bot = 63;
  int total = k[n - 1].sec, mx = 1;
  for (int i = 0; i < n; i++) mx = imax(mx, k[i].val);
  int cur = rnd(sec * (Width - 1) / total), seg = 1, py = bot, curY = bot, curV = 0;
  for (int x = 0; x < Width; x++) {
    float s = (float)x * total / (Width - 1);
    while (seg < n - 1 && s > k[seg].sec) seg++;
    int d = k[seg].sec - k[seg - 1].sec;
    float a = d > 0 ? (s - k[seg - 1].sec) / d : 1;
    float v = k[seg - 1].val + a * ((int)k[seg].val - (int)k[seg - 1].val);
    int y = bot - rnd(v * (bot - top) / mx);
    if (x == cur) { curY = y; curV = rnd(v); }
    if (x <= cur) { c.dither(x, y, 1, bot - y); if (x) c.line(x - 1, py, x, y); }
    else if (x % 3 == 0) c.px(x, y);
    py = y;
  }
  c.rect(0, bot, Width, 1);
  c.rect(cur, curY, 1, bot - curY); c.rect(cur - 2, curY - 2, 5, 5, Ink::Off); c.rect(cur - 1, curY - 1, 3, 3);
  int st = 1; while (st < n - 1 && sec > k[st].sec) st++;
  int e = c.text(1, HeadH + 1, k[st].stage ? k[st].stage : "");
  char t[24]; append(format(curV, 0, t), unit, t + sizeof t);
  c.text(e + 4, HeadH + 1, t);
  int rest = imax(0, total - (int)sec);
  char* p = format(rest / 60, 0, t); *p++ = ':'; *p++ = '0' + rest % 60 / 10; *p++ = '0' + rest % 60 % 10; *p = 0;
  c.textR(Width - 1, HeadH + 1, t);
}

bool Hold::update(bool down, float dt, float ms) {
  if (!down) armed_ = true;
  float was = v;
  if (down && armed_) v += dt / ms; else v -= dt / 250;
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  return v >= 1 && was < 1;
}
void Hold::draw(Canvas& c, const char* a, const char* b, const char* action) const {
  c.text(1, HeadH + 2, a);
  if (b) c.text(1, HeadH + 15, b);
  const int y = 46, h = 18;
  c.frame(0, y, Width, h);
  c.textC(64, y + 4, action);
  c.rect(1, y + 1, rnd(v * (Width - 2)), h - 2, Ink::Invert);
}

void Toast::level(Icon i, int v, int lo, int hi, const char* unit, uint8_t dec, float ms) {
  level_ = true; i_ = i; v_ = v; lo_ = lo; hi_ = hi; unit_ = unit; dec_ = dec; left_ = ms;
}
void Toast::drawLevel(Canvas& c, int y) const {
  char t[24], a[14], b[14];
  append(format(v_, dec_, t), unit_, t + sizeof t); format(lo_, dec_, a); format(hi_, dec_, b);
  const int widest = imax(textWidth(t), imax(textWidth(a), textWidth(b)) + (unit_ ? textWidth(unit_) : 0));
  const int cells = imax(1, (Width - 5 - widest - 4 - 16) / 7);
  c.icon(4, y + 4, i_);
  meter(c, 16, y + 4, cells * 7, cells, hi_ == lo_ ? 0 : ((float)v_ - lo_) / ((float)hi_ - lo_));
  c.textR(Width - 5, y + 3, t);
}
void Toast::draw(Canvas& c, float dt) {
  left_ -= dt;
  y_ = approach(y_, left_ > 0 ? 16.0f : 0.0f, dt, 40);
  int h = rnd(y_);
  if ((!s_ && !level_) || h <= 0) return;
  int y = Height - h;
  const Ink k = T.solidToast ? Ink::Off : Ink::On;
  c.rect(0, y - 1, Width, 1, Ink::Off);
  if (level_) {
    c.rect(0, y, Width, h, Ink::Off);
    drawLevel(c, y);
    if (T.solidToast) c.rect(0, y, Width, h, Ink::Invert); else c.frame(0, y, Width, 16);
    return;
  }
  c.rect(0, y, Width, h, T.solidToast ? Ink::On : Ink::Off);
  if (!T.solidToast) c.frame(0, y, Width, 16);
  c.icon(4, y + 4, i_, k);
  c.text(16, y + 3, s_, font::body, k);
}

void marquee(Canvas& c, int x, int y, int w, const char* s, float ms, const Font& f, Ink k) {
  int tw = textWidth(s, f);
  Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, f.height + 1);
  if (tw - 1 <= w) c.text(x, y, s, f, k);
  else {
    detail::say(c, s, x, y, f);
    const auto heard = c.onText; c.onText = nullptr;
    const int span = tw + 18;                              // gap before the text comes round again
    int d = (int)(fmodF(ms, 1000 + span * 28) - 1000) / 28;   // rests 1s, then 1px every 28ms
    if (d < 0) d = 0;
    c.text(x - d, y, s, f, k);
    c.text(x - d + span, y, s, f, k);
    c.onText = heard;
  }
  c.setClip(was);
}

void Carousel::move(int d, int n) { if (n > 0) sel = ((sel + d) % n + n) % n; }
void Carousel::draw(Canvas& c, const Item* it, int n, float dt) {
  if (n <= 0) return;
  sel = imax(0, imin(sel, n - 1));
  if (first_) { pos_ = sel; first_ = false; }
  if (sel - pos_ > n / 2.0f) pos_ += n;                    // take the short way round
  if (pos_ - sel > n / 2.0f) pos_ -= n;
  pos_ = approach(pos_, sel, dt, 55);
  const int near = rnd(pos_);
  for (int i = near - 2; i <= near + 2; i++) {
    if (n < 3 && (i < 0 || i >= n)) continue;
    float d = i - pos_, a = d < 0 ? -d : d;
    int sc = a < 0.5f ? 3 : a < 1.6f ? 2 : 1;
    c.icon(64 + rnd(d * 42) - 4 * sc, 32 - 4 * sc, it[((i % n) + n) % n].icon, Ink::On, sc);
  }
  const char* s = it[sel].label;
  int w = imin(textWidth(s) - 1, Width - 6);
  if (T.select != Theme::Select::Marker) { c.rect(64 - w / 2 - 3, 48, w + 6, 12); marquee(c, 64 - w / 2, 49, w, s, 0, font::body, Ink::Off); }
  else { marquee(c, 64 - w / 2, 48, w, s, 0); c.rect(64 - w / 2, 59, w, 1); }
  if (n <= 12) for (int i = 0; i < n; i++) c.rect(64 - n * 3 + i * 6, 62, i == sel ? 5 : 2, 1);
}

void spinner(Canvas& c, int x, int y, float ms, Ink k) {
  static const uint8_t ring[20][2] = {{4, 0}, {5, 0}, {6, 1}, {7, 2}, {7, 3}, {7, 4}, {7, 5}, {6, 6}, {5, 7}, {4, 7},
                                      {3, 7}, {2, 7}, {1, 6}, {0, 5}, {0, 4}, {0, 3}, {0, 2}, {1, 1}, {2, 0}, {3, 0}};
  const int head = (int)(fmodF(ms, 720) / 36);
  for (int i = 0; i < 14; i++) {
    const uint8_t* p = ring[(head + 40 - i) % 20];
    c.px(x + p[0], y + p[1], k);
  }
}
void busy(Canvas& c, const char* label, float ms, const char* detail) {
  c.textC(64, HeadH + 5, label);
  const int cells = 14, cw = 9, x = 1;                     // the same cells as meter()
  float p = fmodF(ms / 75, 2 * (cells + 1)); if (p > cells + 1) p = 2 * (cells + 1) - p;
  int h = (int)p - 1;
  for (int i = 0; i < cells; i++) {
    bool on = i >= h && i < h + 2;
    c.rect(x + i * cw, on ? 35 : 42, cw - 1, on ? 8 : 1);
  }
  if (detail) c.textC(64, 50, detail);
}
static void rail(Canvas& c, float pos, int vis, int total) {
  const int th = imax(8, BodyH * vis / total);
  for (int y = HeadH + 1; y < Height; y += 3) c.px(126, y);
  c.rect(RAIL, HeadH + rnd(pos * (BodyH - th) / (total - vis)), 3, th);
}
void Message::draw(Canvas& c, const char* text, float dt) {
  const int vis = BodyH / RowH;
  int total = 0;
  for (const char *p = text, *n; *p; p = n) { wrapLine(p, 122, &n); total++; }
  if (top_ > total - vis) top_ = total - vis;
  if (top_ < 0) top_ = 0;
  end_ = top_ >= total - vis;
  pos_ = approach(pos_, top_, dt);
  const Canvas::Clip was = c.getClip();
  c.clipInside(0, HeadH, Width, BodyH);
  int i = 0;
  for (const char *p = text, *n; *p; p = n, i++) {
    const char* e = wrapLine(p, 122, &n);
    int y = HeadH + rnd((i - pos_) * RowH) + 1;
    if (y <= HeadH - RowH || y >= Height) continue;
    char t[128]; int k = imin(e - p, sizeof t - 1);
    memcpy(t, p, k); t[k] = 0;
    c.text(1, y, t);
  }
  if (total > vis) rail(c, pos_, vis, total);
  c.setClip(was);
}
void choice(Canvas& c, int y, const char* const* l, int n, int sel) {
  if (n <= 0) return;
  for (int i = 0; i < n; i++) {
    int x = i * Width / n, w = (i + 1) * Width / n - x;
    bool on = i == sel, fill = on && T.select != Theme::Select::Marker;
    if (fill) c.rect(x, y, w, 14);
    else if (on) c.frame(x, y, w, 14);
    else for (int k = x + 2; k < x + w - 2; k += 2) c.px(k, y + 13);
    Canvas::Clip was = c.getClip(); c.clipInside(x + 2, y, w - 4, 14);
    c.textC(x + w / 2, y + 2, l[i], font::body, fill ? Ink::Off : Ink::On);
    c.setClip(was);
  }
}
static void lineC(Canvas& c, int y, const char* s, const char* end) {
  char t[128]; const int k = imin(end - s, sizeof t - 1);
  memcpy(t, s, k); t[k] = 0;
  c.textC(64, y, t);
}
void dialog(Canvas& c, const char* text, const char* const* labels, int n, int sel) {
  const int pitch = 11, room = 3, w = 124;
  int lines = 0;
  for (const char *p = text, *next; *p && lines < room; p = next) { wrapLine(p, w, &next); lines++; }
  int y = HeadH + 1 + (room - lines) * pitch / 2;
  for (const char* p = text; lines > 0; lines--, y += pitch) { const char *next, *e = wrapLine(p, w, &next); lineC(c, y, p, e); p = next; }
  choice(c, Height - 14, labels, n, sel);
}
void alarm(Canvas& c, Icon ic, const char* title, const char* line, float ms) {
  int s = (int)(fmodF(ms, 720) / 60);                   // moving hazard stripes
  for (int y = 0; y < 7; y++) for (int x = 0; x < Width; x++)
    if ((x + y + s) % 12 < 6) { c.px(x, y); c.px(x, Height - 1 - y); }
  int w = textWidth(title) + 20, x = 64 - w / 2;
  if ((int)(fmodF(ms, 1600) / 400) != 3) c.icon(x, 14, ic, Ink::On, 2);
  c.text(x + 20, 17, title);
  if (line) {
    const char* n; const char* e = wrapLine(line, 124, &n);
    if (!*n) lineC(c, 38, line, e);
    else { lineC(c, 33, line, e); marquee(c, imax(2, 64 - textWidth(n) / 2), 44, 124, n, ms); }
  }
}
void empty(Canvas& c, Icon ic, const char* a, const char* b) {
  c.icon(56, HeadH + 2, ic, Ink::On, 2);
  c.textC(64, 37, a);
  if (b) c.textC(64, 50, b);
}
void softkeys(Canvas& c, const char* l, const char* m, const char* r) {
  const int y = Height - RowH;
  c.rect(0, y, Width, RowH, Ink::Off);
  for (int x = 0; x < Width; x += 2) c.px(x, y);
  if (l) c.text(1, y + 2, l);
  if (m) c.textC(64, y + 2, m);
  if (r) c.textR(Width - 1, y + 2, r);
}
void pager(Canvas& c, int y, int page, int n) {
  int x = 64 - (n * 6 + 3) / 2;
  for (int i = 0; i < n; i++) { int w = i == page ? 7 : 3; c.rect(x, y, w, i == page ? 3 : 1); x += w + 3; }
}
static void leaderRow(Canvas& c, int y, const char* label, const char* value, int right) {
  int r = c.textR(right, y, value) - 3;
  Canvas::Clip was = c.getClip(); c.clipInside(0, y, r, RowH);
  int l = c.text(1, y, label) + 2;
  for (int x = (l + 3) & ~3; x < r; x += 4) c.px(x, y + 8);
  c.setClip(was);
}
void row(Canvas& c, int i, const char* label, const char* value) { leaderRow(c, HeadH + i * RowH + 1, label, value, Width - 1); }

static void headingRow(Canvas& c, int y, const char* label, int right) {
  const int w = textWidth(label), x = imax(1, (right + 1 - w) / 2), gap = w ? 3 : 0;
  const Canvas::Clip was = c.getClip(); c.clipInside(0, y, right, RowH);
  c.text(x, y, label);
  if (x - gap > 1) c.rect(1, y + 5, x - gap - 1, 1);
  if (right - x - w > gap) c.rect(x + w + gap, y + 5, right - x - w - gap, 1);
  c.setClip(was);
}

static int wrappedRow(Canvas* c, const Row& r, int y, int right) {
  auto shown = [](int at) { return at > HeadH - RowH && at < Height; };
  if (r.head) { if (c && shown(y)) headingRow(*c, y + 1, r.label, right); return 1; }
  const bool beside = !*r.value || (!strchr(r.value, '\n') && textWidth(r.value) <= right - textWidth(r.label) - 2);
  if (beside) { if (c && shown(y)) leaderRow(*c, y + 1, r.label, r.value, right); return 1; }
  if (c && shown(y)) {
    const Canvas::Clip was = c->getClip(); c->clipInside(0, y + 1, right, RowH);
    c->text(1, y + 1, r.label);
    c->setClip(was);
  }
  int lines = 1;
  for (const char *p = r.value, *n; *p; p = n, lines++) {
    const char* e = wrapLine(p, right - 1, &n);
    if (!c || !shown(y + lines * RowH)) continue;
    char t[128]; int k = imin(e - p, sizeof t - 1);
    while (k && p[k - 1] == ' ') k--;
    memcpy(t, p, k); t[k] = 0;
    c->textR(right, y + lines * RowH + 1, t);
  }
  return lines;
}

void InfoList::move(int d, int count) {
  const int n = wrap && lines_ ? lines_ : count;
  const int ends = imax(1, n - BodyH / RowH + 1);
  top = ((top + d) % ends + ends) % ends;
}
void InfoList::draw(Canvas& c, const Row* rows, int n, float dt) {
  draw(c, [](int i, const void* p) { return static_cast<const Row*>(p)[i]; }, rows, n, dt);
}
void InfoList::draw(Canvas& c, Row (*at)(int, const void*), const void* ctx, int n, float dt) {
  const int vis = BodyH / RowH;
  lines_ = 0;
  if (n <= 0) return;
  int total = n;
  if (wrap) {
    int wide = 0, narrow = 0;
    for (int i = 0; i < n; i++) {
      const Row r = at(i, ctx);
      wide += wrappedRow(nullptr, r, 0, Width - 1);
      narrow += wrappedRow(nullptr, r, 0, RAIL - 3);
    }
    total = lines_ = wide > vis ? narrow : wide;
  }
  top = imax(0, imin(top, total - vis));
  if (first_) { pos_ = top; first_ = false; }
  pos_ = approach(pos_, top, dt);
  const Canvas::Clip was = c.getClip();
  c.clipInside(0, HeadH, Width, BodyH);
  const int right = total > vis ? RAIL - 3 : Width - 1;
  for (int i = 0, line = 0; i < n; i++) {
    const int y = HeadH + rnd((line - pos_) * RowH);
    if (y >= Height) break;
    if (!wrap) { line++; if (y <= HeadH - RowH) continue; }
    const Row r = at(i, ctx);
    if (wrap) line += wrappedRow(&c, r, y, right);
    else if (r.head) headingRow(c, y + 1, r.label, right);
    else leaderRow(c, y + 1, r.label, r.value, right);
  }
  if (total > vis) rail(c, pos_, vis, total);
  c.setClip(was);
}

void bars(Canvas& c, int x, int y, int w, int h, const uint8_t* v, int n, int sel, const uint8_t* peak) {
  if (n <= 0) return;
  for (int i = 0; i < n; i++) {
    int a = x + i * (w + 1) / n, bw = imax(1, x + (i + 1) * (w + 1) / n - a - 1), bh = v[i] * (h - 1) / 255;
    if (sel < 0 || i == sel) c.rect(a, y + h - 1 - bh, bw, bh);
    else { c.dither(a, y + h - 1 - bh, bw, bh); if (bh) c.rect(a, y + h - 1 - bh, bw, 1); }
    const int ph = peak ? peak[i] * (h - 1) / 255 : 0;
    if (ph > bh) c.rect(a, y + h - 1 - ph, bw, 1);
  }
  c.rect(x, y + h - 1, w, 1);
}
static float unit(float v) { return v > 0 ? (v > 1 ? 1 : v) : 0; }
void gauge(Canvas& c, int x, int y, int w, float v, float lo, float hi) {
  int a = x + rnd(unit(lo) * (w - 1)), b = x + rnd(unit(hi) * (w - 1)), p = x + rnd(unit(v) * (w - 1));
  c.rect(x, y + 10, w, 1); c.rect(x, y + 7, 1, 6); c.rect(x + w - 1, y + 7, 1, 6);
  if (b > a) c.rect(a, y + 8, b - a + 1, 5);
  for (int i = 0; i < 4; i++) c.rect(p - 3 + i, y + 2 + i, 7 - 2 * i, 1);
  c.rect(p - 3, y, 7, 2);
}
void balance(Canvas& c, int x, int y, int w, float v) {
  v = v < -1 ? -1 : v > 1 ? 1 : v;
  int m = x + w / 2, d = rnd(v * (w / 2 - 2));
  for (int i = -4; i <= 4; i++) c.rect(m + i * (w / 2 - 1) / 4, y + 6, 1, 2);
  c.rect(x, y + 7, w, 1);
  if (d > 0) c.rect(m + 1, y, d, 5); else if (d < 0) c.rect(m + d, y, -d, 5);
  c.rect(m, y - 1, 1, 9);
}
void battery(Canvas& c, int x, int y, int pct, bool charging, Ink k) {
  pct = pct < 0 ? 0 : pct > 100 ? 100 : pct;
  c.frame(x, y, 12, 8, k); c.rect(x + 12, y + 2, 1, 4, k);
  if (charging) {
    static const uint8_t b[] = {0x10, 0x30, 0x7C, 0x18};   // small bolt
    for (int j = 0; j < 4; j++) for (int i = 0; i < 8; i++) if (b[j] & (0x80 >> i)) c.px(x + 2 + i, y + 2 + j, k);
  } else c.rect(x + 2, y + 2, pct ? imax(1, (pct * 8 + 50) / 100) : 0, 4, k);
}
void signal(Canvas& c, int x, int y, int lv, Ink k) {
  for (int i = 0; i < 4; i++) { int h = i < lv ? 2 + i * 2 : 1; c.rect(x + i * 2, y + 8 - h, 1, h, k); }
  if (lv <= 0) for (int i = 0; i < 4; i++) { c.px(x + 2 + i, y + i, k); c.px(x + 5 - i, y + i, k); }
}

void Log::add(const char* s) {
  char* d = t_[head_];
  int n = 0;
  while (s[n] && n < Chars - 1) { d[n] = s[n]; n++; }
  if (s[n]) while (n && (s[n] & 0xC0) == 0x80) n--;        // never cut inside a UTF-8 character
  d[n] = 0;
  head_ = (head_ + 1) % Lines;
  if (n_ < Lines) n_++;
  if (back_) back_++;                                      // keep the view still while reading back
}
void Log::draw(Canvas& c) {
  back_ = imax(0, imin(back_, n_ - 4));
  int first = imax(0, n_ - 4 - back_);
  for (int i = 0; i < 4 && first + i < n_; i++)
    c.text(1, HeadH + i * RowH + 1, t_[(head_ + Lines - n_ + first + i) % Lines]);
  if (back_) c.icon(119, 55, Icon::Down);
}

static int plotY(int32_t v, int32_t lo, int32_t hi, int y, int h) {
  if (hi == lo) return y + h / 2;
  return y + h - 1 - (int)(((int64_t)v - lo) * (h - 1) / ((int64_t)hi - lo));
}
struct Plot {
  int x, y, w, h;
  int32_t lo = NoValue, hi = NoValue;
  Plot(int x_, int y_, int w_, int h_) : x(x_), y(y_), w(w_), h(h_) {}
  void fit(int32_t v) {
    if (v == NoValue) return;
    if (lo == NoValue || v < lo) lo = v;
    if (hi == NoValue || v > hi) hi = v;
  }
  void fit(const int32_t* v, int n) { for (int i = 0; i < n; i++) fit(v[i]); }
  int at(int32_t v) const { return plotY(v, lo, hi, y, h); }
  bool axis(Canvas& c, uint8_t dec) {
    char top[14], bottom[14]; format(hi, dec, top); format(lo, dec, bottom);
    const int line = x + imax(textWidth(top, font::small), textWidth(bottom, font::small)) + 2;
    if (line + 4 > x + w || h < 3) return false;
    c.textR(line - 3, y, top, font::small);
    if (lo != hi && h >= 16) c.textR(line - 3, y + h - 8, bottom, font::small);
    for (int j = y; j < y + h; j += 2) c.px(line, j);
    w = x + w - 1 - (line + 2); x = line + 2; y++; h -= 2;
    return lo != NoValue;
  }
};
static void trendLine(Canvas& c, const Plot& p, const int32_t* v, int n, bool dashed = false) {
  int px = 0, py = 0, step = 0; bool joined = false;
  for (int i = 0; i < n; i++) {
    if (v[i] == NoValue) { joined = false; continue; }
    const int cx = p.x + (int)((int64_t)i * (p.w - 1) / imax(1, n - 1)), cy = p.at(v[i]);
    if (!joined) c.px(cx, cy);
    else if (!dashed) c.line(px, py, cx, cy);
    else { walk(px, py, cx, cy, [&](int x, int y) { if (step++ % 4 < 2) c.px(x, y); }); step--; }
    px = cx; py = cy; joined = true;
  }
  if (!joined) return;
  c.rect(px - 1, py - 1, 3, 3);
  if (dashed) c.px(px, py, Ink::Off);
}
void trend(Canvas& c, int x, int y, int w, int h, const int32_t* v, int n, uint8_t dec, int32_t limit) {
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  Plot p(x, y, w, h); p.fit(v, n);
  if (p.axis(c, dec)) {
    if (limit != NoValue && limit >= p.lo && limit <= p.hi) for (int i = p.x; i < p.x + p.w; i += 3) c.px(i, p.at(limit));
    trendLine(c, p, v, n);
  }
  c.setClip(was);
}
void compare(Canvas& c, int x, int y, int w, int h, const int32_t* a, const int32_t* b, int n, uint8_t dec, const char* la, const char* lb) {
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  if (la || lb) {
    const char* label[] = {la, lb};
    for (int i = 0; i < 2; i++) {
      const int left = x + i * w / 2;
      const Canvas::Clip all = c.getClip(); c.clipInside(left, y, w / 2, 11);
      for (int k = 0; k < 10; k++) if (!i || k % 4 < 2) c.px(left + 1 + k, y + 5);
      if (label[i]) c.text(left + 14, y, label[i]);
      c.setClip(all);
    }
    y += 12; h -= 12;
  }
  Plot p(x, y, w, h); p.fit(a, n); p.fit(b, n);
  if (p.axis(c, dec)) { trendLine(c, p, b, n, true); trendLine(c, p, a, n); }
  c.setClip(was);
}
static void groupLabel(Canvas& c, int a, int w, int y, const char* s) {
  if (s && textWidth(s) <= w) c.text(a + (w - textWidth(s) + 1) / 2, y, s);
}
static bool usable(const Quartiles& q) { return q.lo != NoValue && q.lo <= q.q1 && q.q1 <= q.mid && q.mid <= q.q3 && q.q3 <= q.hi; }
void boxes(Canvas& c, int x, int y, int w, int h, const Quartiles* q, int n, uint8_t dec) {
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  bool labels = false;
  for (int i = 0; i < n; i++) labels = labels || q[i].label;
  Plot p(x, y, w, labels ? h - 12 : h);
  for (int i = 0; i < n; i++) if (usable(q[i])) { p.fit(q[i].lo); p.fit(q[i].hi); }
  const bool some = p.axis(c, dec);
  for (int i = 0; i < n; i++) {
    const int a = p.x + i * p.w / n, slot = p.x + (i + 1) * p.w / n - a, half = imax(0, (imin(slot - 2, 13) - 1) / 2), m = a + slot / 2;
    groupLabel(c, a, slot, y + h - 11, q[i].label);
    if (!some || !usable(q[i])) continue;
    const int top = p.at(q[i].hi), upper = p.at(q[i].q3), mid = p.at(q[i].mid), lower = p.at(q[i].q1), bottom = p.at(q[i].lo);
    c.rect(m, top, 1, upper - top); c.rect(m, lower, 1, bottom - lower);
    c.rect(m - half / 2, top, half / 2 * 2 + 1, 1); c.rect(m - half / 2, bottom, half / 2 * 2 + 1, 1);
    c.frame(m - half, upper, half * 2 + 1, lower - upper + 1);
    c.rect(m - half, mid, half * 2 + 1, 1);
  }
  c.setClip(was);
}
Quartiles Quartiles::of(const char* label, const int32_t* v, int n) {
  int have = 0;
  for (int i = 0; i < n; i++) have += v[i] != NoValue;
  if (!have) return {label, NoValue, NoValue, NoValue, NoValue, NoValue};
  const auto ranked = [&](int k) {
    for (int i = 0; i < n; i++) {
      if (v[i] == NoValue) continue;
      int below = 0, same = 0;
      for (int j = 0; j < n; j++) if (v[j] != NoValue) { below += v[j] < v[i]; same += v[j] == v[i]; }
      if (below <= k && k < below + same) return v[i];
    }
    return NoValue;
  };
  const auto quarter = [&](int q) {
    const int64_t at = (int64_t)(have - 1) * q; const int k = (int)(at / 4), rest = (int)(at % 4);
    const int32_t a = ranked(k);
    return rest ? (int32_t)(a + (((int64_t)ranked(k + 1) - a) * rest + 2) / 4) : a;
  };
  return {label, quarter(0), quarter(1), quarter(2), quarter(3), quarter(4)};
}
void ranges(Canvas& c, int x, int y, int w, int h, const Range* r, int n, uint8_t dec, int sel) {
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  bool labels = false;
  for (int i = 0; i < n; i++) labels = labels || r[i].label;
  Plot p(x, y, w, labels ? h - 12 : h);
  for (int i = 0; i < n; i++) if (r[i].lo != NoValue && r[i].hi != NoValue) { p.fit(r[i].lo); p.fit(r[i].hi); }
  const bool some = p.axis(c, dec);
  for (int i = 0; i < n; i++) {
    const int a = p.x + i * p.w / n, slot = p.x + (i + 1) * p.w / n - a, bw = imax(1, imin(slot - 2, 9)), left = a + (slot - bw) / 2;
    groupLabel(c, a, slot, y + h - 11, r[i].label);
    if (!some || r[i].lo == NoValue || r[i].hi == NoValue) continue;
    const int a1 = p.at(r[i].hi), a2 = p.at(r[i].lo), top = imin(a1, a2), tall = imax(a1, a2) - top + 1;
    if (sel < 0 || i == sel) c.rect(left, top, bw, tall);
    else { c.dither(left, top, bw, tall); c.frame(left, top, bw, tall); }
  }
  c.setClip(was);
}
void scatter(Canvas& c, int x, int y, int w, int h, const int32_t* vx, const int32_t* vy, int n, uint8_t decX, uint8_t decY) {
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  Plot up(x, y, w, h - 9), side(0, 0, 0, 0);
  for (int i = 0; i < n; i++) if (vx[i] != NoValue && vy[i] != NoValue) { side.fit(vx[i]); up.fit(vy[i]); }
  if (up.axis(c, decY)) {
    char t[14];
    for (int i = up.x - 2; i < up.x + up.w; i += 2) c.px(i, up.y + up.h);
    format(side.lo, decX, t); const int end = c.text(up.x, y + h - 8, t, font::small);
    format(side.hi, decX, t);
    if (side.lo != side.hi && x + w - textWidth(t, font::small) > end + 2) c.textR(x + w - 1, y + h - 8, t, font::small);
    for (int i = 0; i < n; i++) {
      if (vx[i] == NoValue || vy[i] == NoValue) continue;
      const int px = side.lo == side.hi ? up.x + up.w / 2 : up.x + (int)(((int64_t)vx[i] - side.lo) * (up.w - 2) / ((int64_t)side.hi - side.lo));
      c.rect(px, imax(up.y, up.at(vy[i]) - 1), 2, 2);
    }
  }
  c.setClip(was);
}
static bool shade(int level, int i, int j) {
  return level >= 4 || (level == 3 && !(i & j & 1)) || (level == 2 && !((i + j) & 1)) || (level == 1 && !((i | j) & 1));
}
void heatmap(Canvas& c, int x, int y, int w, int h, const uint8_t* v, int cols, int rows) {
  if (cols <= 0 || rows <= 0 || cols > w || rows > h) return;
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  for (int r = 0; r < rows; r++) for (int k = 0; k < cols; k++) {
    const int a = x + k * (w + 1) / cols, b = y + r * (h + 1) / rows;
    const int cw = imax(1, x + (k + 1) * (w + 1) / cols - a - 1), ch = imax(1, y + (r + 1) * (h + 1) / rows - b - 1);
    const int level = (v[r * cols + k] * 4 + 127) / 255;
    if (!level) { if (cw > 2 && ch > 2) c.px(a + cw / 2, b + ch / 2); }
    else if (cw == 1 || ch == 1) { if (level > 1) c.rect(a, b, cw, ch); }
    else for (int j = 0; j < ch; j++) for (int i = 0; i < cw; i++) if (shade(level, i, j)) c.px(a + i, b + j);
  }
  c.setClip(was);
}
static constexpr int32_t Turn = 65536;
static int32_t turnOf(int right, int up) {
  const int a = right < 0 ? -right : right, b = up < 0 ? -up : up;
  if (!a && !b) return 0;
  const int32_t k = imin(a, b) * 4096 / imax(a, b), eighth = k * (8192 + 2848 * (4096 - k) / 4096) / 4096;
  const int32_t t = a <= b ? eighth : Turn / 4 - eighth;
  return right >= 0 ? (up >= 0 ? t : Turn / 2 - t) : up >= 0 ? (Turn - t) % Turn : Turn / 2 + t;
}
static bool sliceTone(int k, int i, int j) { return k == 0 || (k == 1 && !((i + j) & 1)) || (k == 2 && !((i + j) & 3)); }
void pie(Canvas& c, const Amount* a, int n, const char* center) {
  constexpr int Most = 4, Side = 47, Left = 0, Top = HeadH + 1;
  if (n <= 0) return;
  const int shown = imin(n, Most);
  int64_t part[Most] = {}, total = 0;
  for (int i = 0; i < n; i++) if (a[i].value > 0) { part[imin(i, Most - 1)] += a[i].value; total += a[i].value; }
  int percent[Most] = {}, left = 100; int32_t until[Most] = {}; int64_t sum = 0;
  for (int i = 0; i < shown && total; i++) {
    percent[i] = (int)(part[i] * 100 / total); left -= percent[i];
    sum += part[i]; until[i] = (int32_t)(sum * Turn / total);
  }
  for (; total && left > 0; left--) {
    int most = 0; int64_t rest = -1;
    for (int i = 0; i < shown; i++) { const int64_t r = part[i] * 100 - percent[i] * total; if (r > rest) { rest = r; most = i; } }
    percent[most]++;
  }
  const int hole = center ? 23 : 0;
  const auto inside = [&](int i, int j) {
    const int dx = 2 * i - (Side - 1), dy = (Side - 1) - 2 * j, d = dx * dx + dy * dy;
    return d <= Side * Side && d >= hole * hole;
  };
  const auto slice = [&](int i, int j) {
    if (!inside(i, j)) return -1;
    const int32_t t = turnOf(2 * i - (Side - 1), (Side - 1) - 2 * j);
    int k = 0;
    while (k < shown - 1 && (t >= until[k] || !part[k])) k++;
    while (k > 0 && !part[k]) k--;
    return k;
  };
  int8_t line[2][Side + 1];
  const auto fill = [&](int j) { for (int i = 0; i <= Side; i++) line[j & 1][i] = (int8_t)slice(i, j); };
  fill(0);
  for (int j = 0; j < Side; j++) {
    fill(j + 1);
    const int8_t* const now = line[j & 1]; const int8_t* const next = line[~j & 1];
    for (int i = 0; i < Side; i++) {
      const int k = now[i], r = now[i + 1], b = next[i];
      if (k < 0) continue;
      const bool edge = r < 0 || b < 0 || !inside(i - 1, j) || !inside(i, j - 1);
      const bool seam = total && ((r >= 0 && r != k) || (b >= 0 && b != k));
      if (edge || (!seam && total && sliceTone(k, i, j))) c.px(Left + i, Top + j);
    }
  }
  if (center && textWidth(center) <= hole) c.textC(Left + Side / 2 + 1, Top + Side / 2 - 5, center);
  for (int i = 0; i < shown; i++) {
    const int y = HeadH + i * RowH, x = Left + Side + 4;
    for (int j = 0; j < 8; j++) for (int k = 0; k < 8; k++) if (j % 7 == 0 || k % 7 == 0 || sliceTone(i, k, j)) c.px(x + k, y + 2 + j);
    char t[14]; append(format(total ? percent[i] : NoValue, 0, t), "%");
    const int end = c.textR(Width - 1, y + 1, t);
    char more[14] = "+"; const bool folded = i == Most - 1 && n > Most;
    if (folded) format(n - Most + 1, 0, more + 1);
    const char* label = folded ? more : a[i].label;
    const Canvas::Clip was = c.getClip(); c.clipInside(x + 11, y, end - 2 - (x + 11), RowH);
    if (label) c.text(x + 11, y + 1, label);
    c.setClip(was);
  }
}
void hbars(Canvas& c, const Amount* a, int n, uint8_t dec) {
  n = imin(n, BodyH / RowH);
  int labels = 0, values = 0; int32_t most = 0; char t[14];
  for (int i = 0; i < n; i++) {
    if (a[i].label) labels = imax(labels, textWidth(a[i].label));
    format(a[i].value, dec, t); values = imax(values, textWidth(t)); most = imax(most, a[i].value);
  }
  const int x = 1 + imin(labels, 52) + 2, room = Width - 1 - values - 3 - x;
  for (int i = 0; i < n; i++) {
    const int y = HeadH + i * RowH;
    format(a[i].value, dec, t); c.textR(Width - 1, y + 1, t);
    const Canvas::Clip was = c.getClip(); c.clipInside(0, y, x - 2, RowH);
    if (a[i].label) c.text(1, y + 1, a[i].label);
    c.setClip(was);
    c.rect(x, y, 1, RowH);
    if (a[i].value > 0 && room > 0) c.rect(x + 1, y + 2, imax(1, (int)((int64_t)a[i].value * room / most)), 8);
  }
}
static float halfWave(float t) { const float k = t * (1 - t); return 16 * k / (5 - 4 * k); }
void dial(Canvas& c, int cx, int cy, int r, float v, float lo, float hi) {
  if (r < 8) return;
  const bool known = v == v;
  r = imin(r, Width); v = unit(v); lo = unit(lo); hi = unit(hi);
  const int32_t from = (int32_t)(lo * (Turn / 2)), to = (int32_t)(hi * (Turn / 2));
  for (int up = 0; up <= r; up++) for (int right = -r; right <= r; right++) {
    const int d = right * right + up * up;
    if (d > r * r + r || d <= (r - 6) * (r - 6) + r - 6) continue;
    const int32_t t = (turnOf(right, up) + Turn / 4) % Turn;
    if (d > r * r - r || (hi > lo && t >= from && t <= to)) c.px(cx + right, cy - up);
  }
  const float up = halfWave(v), right = v < .5f ? -halfWave(v + .5f) : halfWave(v - .5f);
  const int reach = imax(0, r - 9), tx = cx + rnd(right * reach), ty = cy - rnd(up * reach);
  if (known) for (int k = -1; k <= 1; k++) c.line(cx + k, cy, tx, ty);
  c.rect(cx - 3, cy - 1, 7, 2); c.rect(cx - 2, cy - 2, 5, 1);
}
static void tile(Canvas& c, int x, int y, int w, int h, const Reading& r, bool stacked) {
  const Canvas::Clip was = c.getClip();
  c.clipInside(x, y, w, h);
  char t[14]; format(r.value, r.decimals, t);
  const int unitX = x + w - 1 - (r.unit ? textWidth(r.unit) : 0);
  const bool big = unitX - 2 * textWidth(t) >= x + 12;
  const int digits = stacked ? textWidth(t, font::numM) : (big ? 2 : 1) * textWidth(t), left = unitX - digits;
  if (stacked) c.text(left, y + 22, t, font::numM); else if (big) bigText(c, left, y - 1, t); else c.text(left, y + 3, t);
  if (r.unit) c.text(unitX, y + (stacked ? 22 : 1), r.unit);
  c.icon(x + 2, y + (stacked ? 5 : 4), r.state == Reading::State::Stale ? Icon::Clock : r.icon);
  if (r.label) {
    c.clipInside(x, y, stacked ? w - 1 : left - 2 - x, h);
    c.text(x + 13, y + (stacked ? 4 : 3), r.label);
  }
  c.setClip(was);
  if (r.state != Reading::State::Alert) return;
  if (T.select == Theme::Select::Marker) c.frame(x, y, w, h); else c.rect(x, y, w, h, Ink::Invert);
}
static bool fitsStacked(const Reading& r, int w) {
  char t[14]; format(r.value, r.decimals, t);
  return textWidth(t, font::numM) + (r.unit ? textWidth(r.unit) : 0) <= w - 3;
}
void tiles(Canvas& c, const Reading* r, int n) {
  if (n < 1) return;
  n = imin(n, 3);
  const int w = n == 1 ? Width : 63, row = BodyH / n;
  bool stacked = n < 3;
  for (int i = 0; i < n; i++) stacked = stacked && fitsStacked(r[i], w);
  for (int i = 0; i < n; i++) {
    if (stacked) tile(c, i * 65, HeadH + 1, w, BodyH - 1, r[i], true);
    else tile(c, 0, HeadH + i * row + (row - 16) / 2, Width, 16, r[i], false);
  }
}

void progress(Canvas& c, const char* label, float v, const char* detail) {
  v = unit(v);
  char t[14]; append(format((int)(v * 100), 0, t), "%");
  const int r = c.textR(Width - 2, HeadH + 5, t);
  const Canvas::Clip was = c.getClip(); c.clipInside(0, HeadH, r - 3, BodyH);
  c.text(1, HeadH + 5, label);
  c.setClip(was);
  meter(c, 1, 35, 126, 14, v);
  if (detail) c.textC(64, 50, detail);
}
static int cellWidth(char ch, const Font& f) { const char one[] = {ch >= '0' && ch <= '9' ? '0' : ch, 0}; return textWidth(one, f); }
void countdown(Canvas& c, int32_t sec, int32_t total, bool paused, int h, uint8_t decimals) {
  char t[16];
  const int unit = !decimals || sec == NoValue ? 1 : decimals == 1 ? 10 : 100;
  if (unit == 1) formatTime(sec, t);
  else {
    const uint32_t v = sec < 0 ? 0u - (uint32_t)sec : (uint32_t)sec;
    char* e = t;
    if (sec < 0) *e++ = '-';
    e = formatTime((int32_t)(v / unit), e);
    *e++ = '.';
    for (int d = unit / 10; d; d /= 10) *e++ = '0' + v / d % 10;
    *e = 0;
  }
  const int icon = 16;
  auto width = [&](const Font& f) { int w = 0; for (const char* p = t; *p; p++) w += cellWidth(*p, f); return w; };
  h = imin(h, BodyH);
  const bool bar = total > 0 && h >= font::numM.height + 3, tall = h >= font::numL.height + (bar ? 4 : 0);
  const int slot = tall ? font::numL.height : font::numM.height, spare = h - slot;
  const Font& f = tall && width(font::numL) <= Width - 20 ? font::numL : font::numM;
  const int barH = imax(3, imin(8, spare - 4)), room = imax(0, spare - barH);
  const int w = width(f), y = HeadH + (bar ? imin(3, room / 4) : spare / 2) + (slot - f.height) / 2;
  const Canvas::Clip was = c.getClip(); c.clipInside(0, HeadH, Width, h);
  int x = 64 - w / 2;
  if (paused) {
    const int scale = x >= icon + 2 ? 2 : 1;
    c.icon((x - 8 * scale) / 2, y + f.height / 2 - 4 * scale, Icon::Pause, Ink::On, scale);
  }
  detail::say(c, t, x, y, f);
  const auto heard = c.onText; c.onText = nullptr;
  for (const char* p = t; *p; p++) {
    const char one[] = {*p, 0}; const int cell = cellWidth(*p, f);
    c.text(x + (cell - textWidth(one, f)) / 2, y, one, f);
    x += cell;
  }
  c.onText = heard;
  if (bar) {
    const int top = HeadH + h - imin(2, room / 4) - barH;
    c.clipInside(0, top, Width, barH);
    meter(c, 1, top + barH - 8, 126, 14, (float)sec / total);
  }
  c.setClip(was);
}
static int32_t dayNumber(int32_t y, int m, int d) {       // days since 1970-01-01
  y -= m <= 2;
  const int32_t era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
  const int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}
Date addDays(Date d, int32_t days) {
  int32_t z = dayNumber(d.year, d.month, d.day) + days + 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
  const int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  const int m = mp < 10 ? mp + 3 : mp - 9;
  return {(int16_t)(yoe + era * 400 + (m <= 2)), (uint8_t)m, (uint8_t)(doy - (153 * mp + 2) / 5 + 1)};
}
void calendar(Canvas& c, Date sel, Date today, uint32_t marks, bool mondayFirst) {
  if (sel.month < 1 || sel.month > 12) return;
  const int32_t start = dayNumber(sel.year, sel.month, 1);
  const int n = (int)(dayNumber(sel.year + sel.month / 12, sel.month % 12 + 1, 1) - start), cell = 18, w = cell - 1, h = 8;
  const int first = (int)(((start + 4) % 7 + 7) % 7);                               // 0: Sunday
  const int lead = (first + (mondayFirst ? 6 : 0)) % 7, weeks = (lead + n + 6) / 7;
  const int pitch = weeks > 5 ? 7 : 8, top = HeadH + (weeks > 5 ? 6 : 8);           // six weeks sit closer
  const int now = today.year == sel.year && today.month == sel.month ? today.day : 0;
  for (int i = 0; i < 7; i++) {
    const char s[] = {"SMTWTFS"[(i + mondayFirst) % 7], 0};
    c.textC(1 + i * cell + 7, HeadH, s, font::small);
  }
  for (int d = 1; d <= n; d++) {
    const int k = lead + d - 1, x = 1 + k % 7 * cell, y = top + k / 7 * pitch;
    char t[12]; format(d, 0, t);
    c.textC(x + 7, y + 1, t, font::small);
    if (marks >> (d - 1) & 1) c.rect(x + 13, y + 2, 2, 2);
    if (d == sel.day) { if (T.select == Theme::Select::Marker) c.frame(x, y, w, h); else c.rect(x, y, w, h, Ink::Invert); }
    else if (d == now) for (int side = 0; side < 2; side++) {                       // between brackets
      const int edge = side ? x + w - 1 : x, in = side ? -1 : 1;
      c.rect(edge, y, 1, h);
      c.rect(imin(edge + in, edge + 2 * in), y, 2, 1); c.rect(imin(edge + in, edge + 2 * in), y + h - 1, 2, 1);
    }
  }
}
void checklist(Canvas& c, const char* const* l, int n, int current, float ms, bool failed) {
  current = imax(-1, imin(current, n));
  const int vis = BodyH / RowH, first = imax(0, imin(current - vis / 2, n - vis));
  const bool fill = T.select != Theme::Select::Marker;
  for (int i = first; i < n && i < first + vis; i++) {
    const int y = HeadH + (i - first) * RowH;
    const bool now = i == current, bad = now && failed;
    if (i < current) c.icon(2, y + 2, Icon::Check);
    else if (bad) c.icon(2, y + 2, Icon::Cross);
    else if (now) spinner(c, 2, y + 2, ms);
    else c.rect(5, y + 5, 2, 2);
    marquee(c, 14, y + 1, Width - 16, l[i], now ? ms : 0);
    if (bad && fill) c.rect(0, y, Width, RowH, Ink::Invert);
  }
}
void route(Canvas& c, int y, const Icon* stops, int n, float ms, int brokenAfter) {
  if (n < 2) return;
  const int size = 16, gap = (Width - 2 - size * n) / (n - 1);
  if (gap < 9) return;
  for (int i = 0; i < n; i++) {
    const int x = 1 + i * (size + gap), a = x + size + 2, b = x + size + gap - 2, m = y + 7;
    c.icon(x, y, stops[i], Ink::On, 2);
    if (i == n - 1) break;
    if (i == brokenAfter) c.icon((a + b) / 2 - 4, m - 3, Icon::Cross);
    else if (brokenAfter >= 0 && i > brokenAfter) for (int k = a; k < b; k += 4) c.px(k, m);
    else { c.rect(a, m, b - a, 1); c.rect(a + (int)fmodF(ms / 40, imax(1, b - a - 2)), m - 1, 3, 3); }
  }
}
void code(Canvas& c, const char* s, const char* hint, int32_t left) {
  if (hint) c.textC(64, HeadH + 2, hint);
  const int w = 2 * textWidth(s) - 2;
  if (w <= Width) bigText(c, 64 - w / 2, 31, s); else c.textC(64, 36, s);
  if (left >= 0) { char t[14]; formatTime(left, t); c.textC(64, 53, t); }
}

static void bounce(float ms, int w, int h, int& x, int& y) {
  int mw = imax(1, Width - w), mh = imax(1, Height - h);
  uint32_t s = (uint32_t)(ms / 400);                       // 1px every 0.4s
  x = s % (2 * mw); y = s % (2 * mh);
  if (x > mw) x = 2 * mw - x;
  if (y > mh) y = 2 * mh - y;
}
void drift(Canvas& c, float ms, const char* s, const Font& f) {
  int x, y; bounce(ms, textWidth(s, f), f.height, x, y); c.text(x, y, s, f);
}
void drift(Canvas& c, float ms, int32_t v, const char* u, uint8_t dec) {
  char t[14]; format(v, dec, t);
  int x, y; bounce(ms, textWidth(t, font::numM) + (u ? textWidth(u) + 1 : 0), 17, x, y);
  readout(c, x, y, v, u, font::numM, dec);
}

void Wipe::begin(const Canvas& f, bool back) { memcpy(old_, f.buf, sizeof old_); t_ = 0; back_ = back; }
void Wipe::apply(Canvas& c, float dt) {
  if (t_ >= 1) return;
  t_ += dt / 160;
  if (t_ >= 1) return;
  int e = rnd((1 - (1 - t_) * (1 - t_)) * Width);
  for (int p = 0; p < Height / 8; p++) for (int x = 0; x < Width; x++) {
    int d = back_ ? x : Width - 1 - x;          // forward from the right, back from the left
    uint8_t& b = c.buf[p * Width + x];
    if (d == e) b = 0xFF; else if (d > e) b = old_[p * Width + x];
  }
}

void Keys::push(bool o, float dt) {
  if (o) { to_ = po_ ? to_ + dt : 0; if (to_ >= 500 && !fired_) { back = true; fired_ = true; } }
  else { if (po_ && !fired_) ok = true; fired_ = false; }
  okDown = o && !po_;
  okHeld = o; po_ = o;
}
void Keys::steps(bool u, bool d, float dt) {
  if (u != pu_ || d != pd_) tr_ = 0;
  bool fu = u && !pu_, fd = d && !pd_;
  if ((u && pu_) || (d && pd_)) {
    tr_ += dt;
    if (tr_ > 400) { tr_ -= 60; fu = u; fd = d; }
  }
  step = (fd ? 1 : 0) - (fu ? 1 : 0);
  value = -step;                           // Up increases a value
  pu_ = u; pd_ = d;
}
uint8_t Keys::together(uint8_t down, float dt) {
  const uint8_t fresh = down & ~last_;
  last_ = down;
  chord = 0;
  if (!chordMs) { waiting_ = 0; spent_ = false; return down; }
  if (spent_) { spent_ = down != 0; return 0; }
  const bool lifted = waiting_ & ~down;
  if (!lifted) {
    if (fresh) { waiting_ |= fresh; waited_ = 0; } else waited_ += dt;
    if (!waiting_ || waited_ < chordMs) return down & ~waiting_;
  }
  const uint8_t press = waiting_, held = (down & ~fresh) | press;
  const bool several = press & (press - 1);
  if (several) {
    chord = held; waiting_ = 0; spent_ = down != 0;
    po_ = fired_ = false;
    return 0;
  }
  waiting_ = fresh & ~press; waited_ = 0;
  return held;
}
void Keys::buttons(bool u, bool d, bool o, float dt) {
  const uint8_t now = together((u ? Up : 0) | (d ? Down : 0) | (o ? Ok : 0), dt);
  u = now & Up; d = now & Down; o = now & Ok;
  ok = back = false; upOnly = false;
  any = now || chord || spent_;
  steps(u, d, dt);
  push(o, dt);
}
void Keys::buttons(bool u, bool d, bool o, bool b, float dt) {
  const uint8_t now = together((u ? Up : 0) | (d ? Down : 0) | (o ? Ok : 0) | (b ? Back : 0), dt);
  u = now & Up; d = now & Down; o = now & Ok; b = now & Back;
  upOnly = false;
  any = now || chord || spent_;
  steps(u, d, dt);
  ok = !o && po_;                          // on release, like the three-button mode
  back = b && !pb_;
  okDown = o && !po_;
  okHeld = o; po_ = o; pb_ = b;
}
void Keys::encoder(int n, bool o, float dt) {
  ok = back = false; upOnly = false; chord = 0;
  step = value = (int8_t)(n > 100 ? 100 : n < -100 ? -100 : n);
  any = n || o;
  push(o, dt);
}
void Keys::single(bool b, float dt) {
  step = value = 0; ok = back = false; upOnly = true; chord = 0;
  any = b;
  if (b) {
    to_ = po_ ? to_ + dt : 0;
    if (!po_ && wait_) { back = true; wait_ = false; fired_ = true; }   // second tap
    if (to_ >= 500 && !fired_) { ok = true; fired_ = true; held_ = true; }
  } else {
    if (po_ && !fired_) { wait_ = true; gap_ = 0; }
    fired_ = held_ = false;
    if (wait_ && (gap_ += dt) > 250) { wait_ = false; step = value = 1; }
  }
  okDown = b && !po_;
  okHeld = held_; po_ = b;
}
}  // namespace oled96
