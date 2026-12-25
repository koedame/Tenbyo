// SPDX-License-Identifier: MIT
#include "TenbyoQR.h"
#include <string.h>

namespace tenbyo {
namespace {
struct Grid {
  uint32_t m[29], fixed[29]; int n;
  void set(int x, int y, bool v) { if (x < 0 || y < 0 || x >= n || y >= n) return; uint32_t b = 1ul << x; if (v) m[y] |= b; else m[y] &= ~b; fixed[y] |= b; }
  bool get(int x, int y) const { return m[y] >> x & 1; }
};
uint8_t mul(uint8_t a, uint8_t b) { uint8_t r = 0; while (b) { if (b & 1) r ^= a; a = (uint8_t)(a << 1 ^ (a & 0x80 ? 0x1D : 0)); b >>= 1; } return r; }
bool masked(int k, int x, int y) {
  switch (k) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (y / 2 + x / 3) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
  }
}
void format(Grid& g, int mask) {                           // error correction level L
  int d = 1 << 3 | mask, r = d;
  for (int i = 0; i < 10; i++) r = r << 1 ^ (r >> 9) * 0x537;
  int b = (d << 10 | r) ^ 0x5412, n = g.n;
  for (int i = 0; i < 6; i++) g.set(8, i, b >> i & 1);
  g.set(8, 7, b >> 6 & 1); g.set(8, 8, b >> 7 & 1); g.set(7, 8, b >> 8 & 1);
  for (int i = 9; i < 15; i++) g.set(14 - i, 8, b >> i & 1);
  for (int i = 0; i < 8; i++) g.set(n - 1 - i, 8, b >> i & 1);
  for (int i = 8; i < 15; i++) g.set(8, n - 15 + i, b >> i & 1);
  g.set(8, n - 8, true);
}
int penalty(const Grid& g) {
  int p = 0, dark = 0, n = g.n;
  for (int dir = 0; dir < 2; dir++) for (int a = 0; a < n; a++) {
    int run = 0; bool last = false; uint32_t h = 0;
    for (int b = 0; b < n; b++) {
      bool v = dir ? g.get(a, b) : g.get(b, a);
      if (b && v == last) run++; else run = 1;
      if (run == 5) p += 3; else if (run > 5) p++;
      last = v; h = (h << 1 | v) & 0x7FF;
      if (b >= 10 && (h == 0x05D || h == 0x5D0)) p += 40;
      if (!dir) dark += v;
    }
  }
  for (int y = 0; y + 1 < n; y++) for (int x = 0; x + 1 < n; x++) { bool v = g.get(x, y); if (v == g.get(x + 1, y) && v == g.get(x, y + 1) && v == g.get(x + 1, y + 1)) p += 3; }
  int off = dark * 20 - n * n * 10; if (off < 0) off = -off;
  return p + off / (n * n) * 10;
}
}  // namespace

bool QR::make(const char* s) {
  static const uint8_t DATA[] = {19, 34, 55}, ECC[] = {7, 10, 15};
  const int len = (int)strlen(s);
  int v = 0;
  while (v < 3 && len > DATA[v] - 2) v++;
  if (v == 3) return false;
  const int nd = DATA[v], ne = ECC[v];
  uint8_t cw[70] = {};
  // 0100, 8-bit length, bytes, 0000, padding
  cw[0] = (uint8_t)(0x40 | len >> 4); cw[1] = (uint8_t)(len << 4);
  for (int i = 0; i < len; i++) { uint8_t b = (uint8_t)s[i]; cw[1 + i] |= b >> 4; cw[2 + i] = (uint8_t)(b << 4); }
  for (int i = len + 2, k = 0; i < nd; i++, k++) cw[i] = k & 1 ? 0x11 : 0xEC;
  uint8_t gen[15] = {}, root = 1;
  gen[ne - 1] = 1;
  for (int i = 0; i < ne; i++) {
    for (int j = 0; j < ne; j++) { gen[j] = mul(gen[j], root); if (j + 1 < ne) gen[j] ^= gen[j + 1]; }
    root = mul(root, 2);
  }
  uint8_t* e = cw + nd;
  for (int i = 0; i < nd; i++) {
    uint8_t f = cw[i] ^ e[0];
    memmove(e, e + 1, ne - 1); e[ne - 1] = 0;
    for (int j = 0; j < ne; j++) e[j] ^= mul(gen[j], f);
  }
  Grid g; memset(&g, 0, sizeof g);
  const int n = g.n = 21 + 4 * v;
  for (int i = 0; i < n; i++) { g.set(6, i, i % 2 == 0); g.set(i, 6, i % 2 == 0); }
  const int fx[] = {3, n - 4, 3}, fy[] = {3, 3, n - 4};
  for (int k = 0; k < 3; k++) for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) {
    int a = x < 0 ? -x : x, b = y < 0 ? -y : y, d = a > b ? a : b;
    g.set(fx[k] + x, fy[k] + y, d != 2 && d != 4);
  }
  if (v) for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) g.set(n - 7 + x, n - 7 + y, x == 2 || x == -2 || y == 2 || y == -2 || (!x && !y));
  format(g, 0);
  int bit = 0; const int bits = (nd + ne) * 8;
  for (int r = n - 1; r >= 1; r -= 2) {
    if (r == 6) r = 5;
    for (int i = 0; i < n; i++) for (int j = 0; j < 2; j++) {
      int x = r - j, y = ((r + 1) & 2) == 0 ? n - 1 - i : i;
      if (g.fixed[y] >> x & 1) continue;
      if (bit < bits && (cw[bit >> 3] >> (7 - (bit & 7)) & 1)) g.m[y] |= 1ul << x;
      bit++;
    }
  }
  int best = 0x7FFFFFFF; n_ = (uint8_t)n;
  for (int k = 0; k < 8; k++) {
    Grid t = g;
    for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (!(g.fixed[y] >> x & 1) && masked(k, x, y)) t.m[y] ^= 1ul << x;
    format(t, k);
    int p = penalty(t);
    if (p < best) { best = p; memcpy(rows_, t.m, sizeof rows_); }
  }
  return true;
}
void QR::draw(Canvas& c, int x) const {
  c.rect(x, 0, 64, 64);
  const int o = (64 - n_ * 2) / 2;
  for (int j = 0; j < n_; j++) for (int i = 0; i < n_; i++) if (module(i, j)) c.rect(x + o + i * 2, o + j * 2, 2, 2, Ink::Off);
}
bool wifiText(char* o, int size, const char* ssid, const char* pw) {
  if (!o || size <= 0) return false;
  char* end = o + size - 1; bool ok = true;
  auto put = [&](const char* s, bool esc) { for (; *s; s++) {
    bool q = esc && strchr("\\;,\":", *s);
    if (o + q + 1 > end) { ok = false; return; }
    if (q) *o++ = '\\';
    *o++ = *s; } };
  const bool open = !pw || !*pw;
  put(open ? "WIFI:T:nopass;S:" : "WIFI:T:WPA;S:", false); put(ssid, true);
  if (!open) { put(";P:", false); put(pw, true); }
  put(";;", false); *o = 0;
  return ok;
}
}  // namespace tenbyo
