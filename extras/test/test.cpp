// Host tests: sh extras/test/run.sh
//   test           checks everything against golden.txt
//   test golden    prints a new golden.txt
//   test dump DIR  writes every demo frame as a PBM image
#include <TenbyoI2C.h>
#include <TenbyoSPI.h>
#include <TenbyoInput.h>
#include <TenbyoAdapters.h>
#include <stdio.h>
#include "../../examples/Gallery/Demos.h"
#include "../../examples/HotPlate/App.h"
#include "../../examples/Station/App.h"
#include "../web/WebFont.h"

bool station::japanese = false;
station::Data station::data;
static int bad = 0;
#define CHECK(x) do { if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

static void eachFrame(void (*f)(const char* name, const Canvas&)) {
  const Theme* th[] = {&theme::link, &theme::band, &theme::quiet};
  const char* tn[] = {"link", "band", "quiet"};
  for (int ja = 0; ja < 2; ja++) for (int k = 0; k < 3; k++) for (int id = 0; id < Demos::COUNT; id++) {
    setTheme(*th[k]);
    Demos d; d.japanese = ja; Canvas c; char n[40];
    for (float t = 0; t < 3000; t += 16) d.draw(c, id, t, 16);
    snprintf(n, sizeof n, "%s-%s-%02d", ja ? "ja" : "en", tn[k], id);
    f(n, c);
  }
  setTheme(theme::link);
}
static uint32_t hash(const Canvas& c) { uint32_t h = 2166136261u; for (uint8_t b : c.buf) h = (h ^ b) * 16777619u; return h; }
static const char* dir;
static void dump(const char* n, const Canvas& c) {
  char p[256]; snprintf(p, sizeof p, "%s/%s.pbm", dir, n);
  FILE* f = fopen(p, "wb"); fprintf(f, "P1 128 64\n");
  for (int y = 0; y < 64; y++) { for (int x = 0; x < 128; x++) fputc(c.get(x, y) ? '0' : '1', f); fputc('\n', f); }
  fclose(f);
}
static char want[6 * Demos::COUNT][60]; static int wants = 0, seen = 0;
static void compare(const char* n, const Canvas& c) {
  char g[60]; snprintf(g, sizeof g, "%s %08x", n, (unsigned)hash(c));
  if (seen >= wants || strcmp(g, want[seen])) { bad++; printf("FAIL golden %s (want %s)\n", g, seen < wants ? want[seen] : "-"); }
  seen++;
}

// Random input on the full demo app: the panel must always end up equal to the canvas.
template <class P> static void fuzz(P& oled, FakePanel& ram, bool sh, int mode) {
  ram.sh = sh; CHECK(oled.begin());
  ::App* app = new ::App; app->japanese = mode & 1; app->input = (::App::Input)mode;
  srand(mode); bool u = 0, d = 0, o = 0; int hold = 0; long miss = 0; const int N = 40000;
  for (int i = 0; i < N; i++) {
    if (hold-- <= 0) { hold = rand() % 40; int r = rand() % 5; u = r == 0; d = r == 1; o = r == 2; if (rand() % 200 == 0) { hold = 2000; u = d = o = 0; } }
    if (mode == ::App::BUTTONS) app->keys.buttons(u, d, o, 16);
    else if (mode == ::App::ENCODER) app->keys.encoder(rand() % 30 ? 0 : rand() % 5 - 2, o, 16);
    else app->keys.single(o, 16);
    app->frame(16); oled.show(app->c); miss += !ram.equals(app->c.buf);
  }
  CHECK(miss == 0);
  printf("panel mode %d%s: %d frames, %ld mismatches, %ld bytes per frame on average\n", mode, sh ? " SH1106" : "", N, miss, ram.bytes / N);
  delete app;
}
// The same for the product example, which exercises Shell, Form, both editors, QR and the alerts.
template <class P> static void fuzzStation(P& oled, FakePanel& ram, int mode) {
  CHECK(oled.begin()); station::japanese = mode & 1; station::data = station::Data();
  station::App* a = new station::App; a->shell.offMs = 40000; station::Prefs prefs; srand(7 + mode);
  bool u = 0, d = 0, o = 0; int hold = 0, deep = 0; long miss = 0, off = 0, alerts = 0; const int N = 120000;
  for (int i = 0; i < N; i++) {
    if (hold-- <= 0) { const int span = rand() % 4 ? 12 : 90; hold = 3 + rand() % span; int r = rand() % 6; u = r == 0; d = r == 1; o = r == 2 || r == 3; if (rand() % 700 == 0) { hold = 3000; u = d = o = 0; } }
    Keys& k = a->shell.keys;
    if (mode == 0) k.buttons(u, d, o, 16); else if (mode == 1) k.encoder(hold > 500 || rand() % 20 ? 0 : rand() % 7 - 3, o, 16);
    else if (mode == 2) k.single(o, 16); else k.buttons(u, d, o, hold < 500 && rand() % 400 == 0, 16);
    if (a->shell.depth() == 0 && !a->shell.alerting() && rand() % 900 == 0) a->shell.push(prefs);   // past the PIN
    a->frame(16); a->shell.show(oled);
    if (a->shell.power() != Power::Off) miss += !ram.equals(a->shell.c.buf); else off++;
    if (a->shell.depth() > deep) deep = a->shell.depth();
    alerts += a->shell.alerting();
    CHECK(strlen(station::data.name) < sizeof station::data.name && station::data.volume >= 0 && station::data.volume <= 10);
  }
  CHECK(miss == 0); CHECK(off > 0); CHECK(deep >= 2);
  printf("station mode %d: %d frames, %ld mismatches, depth %d, %ld frames off, %ld alerting\n", mode, N, miss, deep, off, alerts);
  delete a;
}
template <class P> static void recovers(bool sh) {
  Canvas a, b; header(a, "Before"); a.rect(10, 30, 40, 20); header(b, "After"); b.rect(60, 12, 50, 40); b.text(4, 55, "Back");
  int stuck = 0, reported = 0, tried = 0;
  for (int k = 0; k < 40; k++) {
    Wire.panel = FakePanel(); Wire.panel.sh = sh; Wire.passes = Wire.failures = 0;
    P p; CHECK(p.begin()); CHECK(p.show(a)); CHECK(Wire.panel.equals(a.buf));
    Wire.passes = k; Wire.failures = 1;
    const bool ok = p.show(b); tried++;
    if (Wire.failures == 0) reported += !ok;
    else CHECK(ok);
    Wire.passes = Wire.failures = 0;
    for (int i = 0; i < 100; i++) CHECK(p.show(b));
    stuck += !Wire.panel.equals(b.buf);
  }
  CHECK(stuck == 0); CHECK(reported > 0 && tried == 40);
}
template <class P> static void beginAgain(bool sh) {
  Canvas c; header(c, "Hello"); c.rect(20, 20, 30, 30);
  for (int k = 0; k < 12; k++) {
    Wire.panel = FakePanel(); Wire.panel.sh = sh; Wire.passes = k; Wire.failures = 1;
    P p; const bool first = p.begin(); const bool used = Wire.failures == 0; Wire.passes = Wire.failures = 0;
    CHECK(first == !used);
    CHECK(p.begin()); CHECK(p.show(c)); CHECK(Wire.panel.equals(c.buf));
  }
}
template <class P> static void beforeBegin(bool sh) {
  Canvas c; header(c, "Hello"); c.rect(20, 20, 30, 30);
  Wire.panel = FakePanel(); Wire.panel.sh = sh; const long before = Wire.sends;
  P p; p.show(c);
  CHECK(Wire.sends == before || Wire.panel.equals(c.buf));
  CHECK(p.begin()); CHECK(p.show(c)); CHECK(Wire.panel.equals(c.buf));
}
template <class P> static void sendsOnlyChanges(bool sh) {
  Wire.panel = FakePanel(); Wire.panel.sh = sh; P p; CHECK(p.begin());
  Canvas c; header(c, "Hello"); c.rect(20, 20, 30, 30); CHECK(p.show(c));
  long bytes = Wire.panel.bytes, sends = Wire.sends;
  CHECK(p.show(c)); CHECK(Wire.panel.bytes == bytes && Wire.sends == sends);
  c.px(100, 40, Ink::Invert); CHECK(p.show(c)); CHECK(Wire.panel.bytes == bytes + 1); CHECK(Wire.panel.equals(c.buf));
  bytes = Wire.panel.bytes; c.px(100, 40, Ink::Invert); c.px(104, 42, Ink::Invert); CHECK(p.show(c));
  CHECK(Wire.panel.bytes == bytes + 5); CHECK(Wire.panel.equals(c.buf));
  bytes = Wire.panel.bytes; c.px(3, 2, Ink::Invert); c.px(3, 60, Ink::Invert); CHECK(p.show(c));
  CHECK(Wire.panel.bytes == bytes + 2); CHECK(Wire.panel.equals(c.buf));
}
template <class P> static void flipAndPower(bool sh) {
  for (int flip = 0; flip < 2; flip++) {
    Wire.panel = FakePanel(); Wire.panel.sh = sh; Wire.passes = Wire.failures = 0; P p; CHECK(p.begin(flip));
    CHECK(Wire.panel.seg == (flip ? 0xA0 : 0xA1) && Wire.panel.com == (flip ? 0xC0 : 0xC8)); CHECK(Wire.panel.on);
    CHECK(p.contrast(100) && Wire.panel.contrast == 100); CHECK(p.power(false) && !Wire.panel.on); CHECK(p.power(true) && Wire.panel.on);
    Wire.failures = 1; CHECK(!p.contrast(7)); Wire.failures = 1; CHECK(!p.power(false)); Wire.passes = Wire.failures = 0;
    CHECK(Wire.panel.contrast == 100 && Wire.panel.on);
  }
  Wire.panel = FakePanel(); Wire.panel.sh = sh; Wire.failures = 1; P absent; CHECK(!absent.begin()); Wire.passes = Wire.failures = 0;
}
static bool str(int32_t v, int d, const char* w) { char t[14]; tenbyo::format(v, d, t); return !strcmp(t, w); }

int main(int argc, char** argv) {
  useExtraFont();
  if (argc > 1 && !strcmp(argv[1], "golden")) { eachFrame([](const char* n, const Canvas& c) { printf("%s %08x\n", n, (unsigned)hash(c)); }); return 0; }
  if (argc > 2 && !strcmp(argv[1], "dump")) { dir = argv[2]; eachFrame(dump); return 0; }
  FILE* f = fopen("extras/test/golden.txt", "r");
  while (f && wants < 6 * Demos::COUNT && fgets(want[wants], 60, f)) { want[wants][strcspn(want[wants], "\r\n")] = 0; wants++; }
  eachFrame(compare); CHECK(seen == wants);

  CHECK(str(0, 0, "0")); CHECK(str(235, 1, "23.5")); CHECK(str(-5, 1, "-0.5")); CHECK(str(7, 3, "0.007"));
  CHECK(str(INT32_MIN + 1, 0, "-2147483647")); CHECK(str(2147483647, 9, "2.147483647"));

  { char t[14]; CHECK(!strcmp((formatTime(75, t), t), "01:15")); CHECK(!strcmp((formatTime(3675, t), t), "1:01:15")); CHECK(!strcmp((formatTime(-5, t), t), "-00:05")); }
  { const char *n, *s = "Hello wide world", *e = wrapLine(s, 60, &n); CHECK(!strncmp(s, "Hello wide", e - s) && !strcmp(n, "world"));
    s = "a\n\nb"; e = wrapLine(s, 60, &n); CHECK(e - s == 1); e = wrapLine(n, 60, &n); CHECK(!strcmp(n, "b"));
    s = "漢字漢字漢字。次"; e = wrapLine(s, 60, &n); CHECK(strncmp(n, "。", 3) != 0 && *n);          // no full stop at a line start
    s = "wwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwwww"; int lines = 0; for (const char* p = s; *p; p = n) { wrapLine(p, 5, &n); CHECK(n > p); if (++lines > 99) break; } CHECK(lines <= 40); }
  { Field f[] = {{23, 0, 23, 2}, {59, 0, 59, 2}}; FieldEntry e; e.begin(f, 2, ":"); Keys k; k.value = 1; e.update(k); CHECK(f[0].v == 0);
    k.value = -1; e.update(k); CHECK(f[0].v == 23); k.value = 0; k.ok = true; CHECK(e.update(k) == Entry::Editing && e.current() == 1); CHECK(e.update(k) == Entry::Done);
    k.ok = false; k.back = true; CHECK(e.update(k) == Entry::Editing && e.current() == 0); CHECK(e.update(k) == Entry::Cancelled); }
  { char b[4] = ""; TextEntry e; e.begin(b, sizeof b); Keys k; k.ok = true; for (int i = 0; i < 9; i++) e.update(k); CHECK(!strcmp(b, "aaa"));
    k.ok = false; k.step = -2; e.update(k); k.step = 0; k.ok = true; e.update(k); CHECK(!strcmp(b, "aa"));
    k.ok = false; k.step = -1; e.update(k); k.step = 0; k.ok = true; CHECK(e.update(k) == Entry::Done);
    static const TextEntry::Set ja[] = {{"kana", "あいう"}}; char j[8] = ""; e.sets(ja, 1); e.begin(j, sizeof j); k.ok = true; for (int i = 0; i < 4; i++) e.update(k); CHECK(!strcmp(j, "ああ")); }
  { char w[54]; CHECK(wifiText(w, sizeof w, "a;b", "p\"q") && !strcmp(w, "WIFI:T:WPA;S:a\\;b;P:p\\\"q;;")); CHECK(!wifiText(w, 20, "long name here", "x"));
    QR q; CHECK(!q.make("123456789012345678901234567890123456789012345678901234")); CHECK(q.make("Tenbyo") && q.size() == 21); }
  { Log g; Canvas c; for (int i = 0; i < 40; i++) g.add("ああああああああああああああああああああ"); g.move(-99); g.draw(c); g.move(999); g.draw(c); }
  { bool f = false; int n = 5, ch = 0, tm = 61; char tx[6] = "ab"; static const char* const nm[] = {"A", "B"}; static int ran; ran = 0;
    const Setting s[] = {Setting::flag("f", Icon::None, &f), Setting::number("n", Icon::None, &n, 0, 6), Setting::choice("c", Icon::None, &ch, nm, 2),
      Setting::time("t", Icon::None, &tm), Setting::text("x", Icon::None, tx, sizeof tx), Setting::action("a", Icon::None, [](Shell&) { ran++; }, "sure?")};
    struct Root : Screen { void draw(Shell&) override {} } root; Form form("t", s, 6); Shell sh(root); sh.push(form);
    auto press = [&](int st, int v, bool ok, bool back) { sh.keys.step = st; sh.keys.value = v; sh.keys.ok = ok; sh.keys.back = back; sh.frame(16); sh.keys.swallow(); sh.frame(16); };
    press(0, 0, 1, 0); CHECK(f);
    press(1, 0, 0, 0); press(0, 0, 1, 0); press(0, 9, 0, 0); press(0, 0, 0, 1); CHECK(n == 5); press(0, 0, 1, 0); press(0, 9, 0, 0); press(0, 0, 1, 0); CHECK(n == 6);
    press(1, 0, 0, 0); press(0, 0, 1, 0); press(1, 0, 0, 0); press(0, 0, 1, 0); CHECK(ch == 1);
    press(1, 0, 0, 0); press(0, 0, 1, 0); press(0, 1, 0, 0); press(0, 0, 1, 0); press(0, 1, 0, 0); press(0, 0, 1, 0); CHECK(tm == 122);
    press(1, 0, 0, 0); press(0, 0, 1, 0); press(0, 0, 1, 0); press(-3, 0, 0, 0); press(0, 0, 1, 0); CHECK(!strcmp(tx, "aba"));
    press(1, 0, 0, 0); press(0, 0, 1, 0); CHECK(!ran); for (int i = 0; i < 80; i++) { sh.keys.okHeld = true; sh.frame(16); } CHECK(ran == 1);
    sh.keys.swallow(); press(0, 0, 0, 1); CHECK(sh.depth() == 0); }

  { List l; Canvas c; Item one[] = {{"A"}}; l.move(1, 0); l.draw(c, one, 0, 16); l.move(5, 1); l.draw(c, one, 1, 16); CHECK(l.sel == 0);
    l.sel = 0; l.move(-1, 3); CHECK(l.sel == 2); l.move(7, 3); CHECK(l.sel == 0); l.sel = 99; l.draw(c, one, 1, 16); CHECK(l.sel == 0); }
  { Canvas c; const char cut[] = {'\xE3', '\x82', 0}, emoji[] = "\xF0\x9F\x94\xA5!"; c.text(0, 0, cut); c.text(0, 0, emoji);   // broken / 4-byte UTF-8
    c.rect(-50, -50, 300, 300); CHECK(c.get(0, 0) && !c.get(-1, 0) && !c.get(0, 64)); spark(c, 0, 0, 10, 5, nullptr, 0);
    Knot k[] = {{0, 0, nullptr}, {0, 5, nullptr}}; profile(c, k, 2, 1, nullptr); meter(c, 0, 0, 10, 0, 1); meter(c, 0, 0, 100, 5, 9);
    ruler(c, 5, 0, 10, 0, nullptr); drift(c, 1e7f, INT32_MIN, "unit", 0); }
  { Keys k; int step = 0, ok = 0, back = 0; auto run = [&](bool b, int ms) { for (int t = 0; t < ms; t += 16) { k.single(b, 16); step += k.step; ok += k.ok; back += k.back; } };
    run(1, 80); run(0, 400); CHECK(step == 1 && !ok && !back);
    run(1, 80); run(0, 80); run(1, 80); run(0, 400); CHECK(step == 1 && !ok && back == 1);
    run(1, 900); run(0, 400); CHECK(step == 1 && ok == 1 && back == 1); }
  { Keys k; int step = 0, ok = 0, back = 0; auto run = [&](bool u, bool o, int ms) { for (int t = 0; t < ms; t += 16) { k.buttons(u, 0, o, 16); step += k.step; ok += k.ok; back += k.back; } };
    run(1, 0, 80); run(0, 0, 80); CHECK(step == -1); run(0, 1, 80); run(0, 0, 80); CHECK(ok == 1 && !back); run(0, 1, 900); run(0, 0, 80); CHECK(ok == 1 && back == 1); }
  { Encoder e; e.begin(1, 2); auto turn = [](int dir, int n) { static const int s[] = {3, 1, 0, 2}; static int i = 0;
      while (n--) { i = (i + dir + 4) & 3; g_level[1] = s[i] >> 1; g_isr(); g_level[2] = s[i] & 1; g_isr(); } };
    turn(1, 40); int a = e.take(); turn(-1, 40); int b = e.take(); CHECK(a == 10 && b == -10); turn(1, 2); CHECK(e.take() == 0); turn(1, 2); CHECK(abs(e.take()) == 1); }
  { auto turn = [](int pinA, int pinB, int dir, int n) { static const int s[] = {3, 1, 0, 2}; static int i = 0;
      while (n--) { i = (i + dir + 4) & 3; g_level[pinA] = s[i] >> 1; g_isr(); g_level[pinB] = s[i] & 1; g_isr(); } };
    Encoder e; e.begin(5, 6, 2); turn(5, 6, 1, 40); CHECK(e.take() == 20);
    e.begin(5, 6, 0); turn(5, 6, -1, 40); CHECK(e.take() == -10);
    e.begin(5, 6, -3); turn(5, 6, 1, 40); CHECK(e.take() == 10);
    pinMode(7, INPUT_PULLUP); CHECK(!pressed(7)); g_level[7] = LOW; CHECK(pressed(7)); g_level[7] = HIGH; CHECK(!pressed(7)); }
  { struct Lib { uint8_t b[1024]; int sent = 0, cleared = 0, shown = 0; uint8_t* getBufferPtr() { return b; } uint8_t* getBuffer() { return b; }
      void sendBuffer() { sent++; } void display() { shown++; } void clearDisplay() { cleared++; memset(b, 0, sizeof b); } };
    Canvas c; header(c, "x"); c.rect(60, 30, 20, 10);
    Lib u; memset(u.b, 0xAA, sizeof u.b); showU8g2(u, c); CHECK(!memcmp(u.b, c.buf, 1024) && u.sent == 1 && u.shown == 0 && u.cleared == 0);
    Lib a; memset(a.b, 0xAA, sizeof a.b); showAdafruit(a, c); CHECK(!memcmp(a.b, c.buf, 1024) && a.cleared == 1 && a.shown == 1 && a.sent == 0); }

  { SSD1306_I2C p; fuzz(p, Wire.panel, false, ::App::BUTTONS); } CHECK(Wire.longest > 0 && Wire.longest <= 32);
  { Wire.panel = FakePanel(); Wire.longest = 0; SH1106_I2C p; fuzz(p, Wire.panel, true, ::App::ENCODER); } CHECK(Wire.longest > 0 && Wire.longest <= 32);
  SPI.dc = 16;
  { SSD1306_SPI p(5, 16, 17); fuzz(p, SPI.panel, false, ::App::SINGLE); }
  { SPI.panel = FakePanel(); SH1106_SPI p(5, 16); fuzz(p, SPI.panel, true, ::App::BUTTONS); }
  for (int m = 0; m < 4; m++) { Wire.panel = FakePanel(); SSD1306_I2C p; fuzzStation(p, Wire.panel, m); }
  recovers<SSD1306_I2C>(false); recovers<SH1106_I2C>(true);
  beginAgain<SSD1306_I2C>(false); beginAgain<SH1106_I2C>(true);
  beforeBegin<SSD1306_I2C>(false); beforeBegin<SH1106_I2C>(true);
  sendsOnlyChanges<SSD1306_I2C>(false); sendsOnlyChanges<SH1106_I2C>(true);
  flipAndPower<SSD1306_I2C>(false); flipAndPower<SH1106_I2C>(true);
  CHECK(Wire.longest <= 32);
  printf(bad ? "%d FAILED\n" : "all tests passed\n", bad);
  return bad != 0;
}
