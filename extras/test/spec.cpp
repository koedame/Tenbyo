// SPDX-License-Identifier: MIT
#include <Arduino.h>
#include <TenbyoPNG.h>
#include <TenbyoInput.h>
#include <TenbyoQR.h>
#include <TenbyoRemote.h>
#include <TenbyoShell.h>
#include "../../examples/HotPlate/App.h"
#include <initializer_list>
#include <math.h>
#include <string>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
using namespace tenbyo;

namespace {
struct Case { const char* name; void (*run)(); };
Case cases[300]; int count = 0, failures = 0; const char* current = "";
struct Add { Add(const char* n, void (*f)()) { cases[count++] = {n, f}; } };
#define TEST(id, name) static void id(); static Add add_##id(name, id); static void id()
#define CHECK(x) do { if (!(x)) { failures++; printf("FAIL %s\n  line %d: %s\n", current, __LINE__, #x); } } while (0)

int lit(const Canvas& c) { int n = 0; for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) n += c.get(x, y); return n; }
int litIn(const Canvas& c, int x0, int y0, int x1, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += c.get(x, y); return n; }

TEST(pixel_on, "when a pixel is drawn inside the panel, it reads back as lit and nothing else is lit") {
  Canvas c; c.px(10, 20);
  CHECK(c.get(10, 20)); CHECK(lit(c) == 1);
}
TEST(pixel_invert, "when a pixel is inverted twice, it returns to its first state") {
  Canvas c; c.px(3, 4, Ink::Invert); CHECK(c.get(3, 4)); c.px(3, 4, Ink::Invert); CHECK(!c.get(3, 4));
}
TEST(pixel_off, "when a lit pixel is drawn with Ink::Off, it goes dark") {
  Canvas c; c.px(127, 63); CHECK(c.get(127, 63)); c.px(127, 63, Ink::Off); CHECK(!c.get(127, 63));
}
TEST(outside, "when a shape reaches past the panel edge, nothing is written outside and the visible part is drawn") {
  Canvas c; c.rect(-50, -50, 300, 300);
  CHECK(lit(c) == Width * Height);
  Canvas d; d.line(-100, -100, 300, 300); CHECK(d.get(0, 0) && d.get(63, 63) && !d.get(64, 63));
  CHECK(!d.get(-1, -1)); CHECK(!d.get(Width, 0)); CHECK(!d.get(0, Height));
}
TEST(clip, "when a clip is set, drawing outside it changes nothing and drawing inside it works") {
  Canvas c; c.clip(10, 10, 5, 5); c.rect(0, 0, Width, Height);
  CHECK(lit(c) == 25); CHECK(c.get(10, 10) && c.get(14, 14) && !c.get(15, 14) && !c.get(9, 10));
  c.unclip(); c.px(0, 0); CHECK(c.get(0, 0));
}
TEST(clip_inside, "when a second clip is intersected with the first, only the common area can be drawn") {
  Canvas c; c.clip(0, 0, 20, 20); c.clipInside(10, 10, 30, 30); c.rect(0, 0, Width, Height);
  CHECK(lit(c) == 100); CHECK(c.get(10, 10) && c.get(19, 19) && !c.get(20, 20));
}
TEST(clip_restore, "when a saved clip is set again, drawing is limited the same way as before") {
  Canvas c; c.clip(4, 4, 8, 8); Canvas::Clip k = c.getClip(); c.unclip(); c.setClip(k); c.rect(0, 0, Width, Height);
  CHECK(lit(c) == 64);
}
TEST(clear, "when the canvas is cleared, every pixel goes dark") {
  Canvas c; c.rect(0, 0, Width, Height); c.clear(); CHECK(lit(c) == 0);
}
TEST(frame, "when a frame is drawn, only its border is lit") {
  Canvas c; c.frame(10, 10, 6, 4);
  CHECK(lit(c) == 6 * 2 + 2 * 2); CHECK(!c.get(12, 11) && c.get(10, 10) && c.get(15, 13));
}
TEST(line_horizontal, "when a horizontal line is drawn, every pixel between its ends is lit") {
  Canvas c; c.line(0, 5, 127, 5); CHECK(lit(c) == Width && litIn(c, 0, 5, Width, 6) == Width);
}
TEST(line_reversed, "when a line is drawn from either end, both ends are lit, each step has one pixel, and every pixel is within half a pixel of the true line") {
  const int pts[][4] = {{3, 2, 90, 50}, {90, 50, 3, 2}, {0, 0, 127, 63}, {127, 63, 0, 0}, {10, 60, 12, 0}, {12, 0, 10, 60}, {5, 5, 100, 7}, {100, 7, 5, 5}, {64, 0, 64, 63}, {0, 30, 127, 30}, {20, 40, 20, 3}};
  for (const auto& p : pts) {
    Canvas c; c.line(p[0], p[1], p[2], p[3]);
    const int dx = abs(p[2] - p[0]), dy = abs(p[3] - p[1]);
    CHECK(c.get(p[0], p[1]) && c.get(p[2], p[3])); CHECK(lit(c) == (dx > dy ? dx : dy) + 1);
    for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) if (c.get(x, y)) {
      const double off = dx >= dy ? y - (p[1] + (double)(x - p[0]) * (p[3] - p[1]) / (p[2] - p[0])) : x - (p[0] + (double)(y - p[1]) * (p[2] - p[0]) / (p[3] - p[1]));
      CHECK(off <= 0.5 + 1e-9 && off >= -0.5 - 1e-9);
    }
  }
}
TEST(line_dashed, "when a line is dashed every second pixel, half of its pixels are lit") {
  Canvas c; c.line(0, 0, 99, 0, 2); CHECK(lit(c) == 50 && c.get(0, 0) && !c.get(1, 0));
}
TEST(dither, "when an area is dithered, half of its pixels are lit in a checkerboard") {
  Canvas c; c.dither(0, 0, 8, 8); CHECK(lit(c) == 32); CHECK(c.get(0, 0) && !c.get(1, 0) && c.get(1, 1));
}
TEST(text_width, "when text is drawn, it ends where textWidth says and lights pixels only inside that span") {
  Canvas c; const int e = c.text(10, 20, "Hello");
  CHECK(e == 10 + textWidth("Hello")); CHECK(lit(c) > 0); CHECK(litIn(c, 0, 0, 10, Height) == 0); CHECK(litIn(c, e, 0, Width, Height) == 0);
}
TEST(text_empty, "when the text is empty, nothing is drawn and the width is zero") {
  Canvas c; CHECK(c.text(5, 5, "") == 5); CHECK(textWidth("") == 0); CHECK(lit(c) == 0);
}
TEST(text_right, "when text is right-aligned, nothing is drawn right of the requested column") {
  Canvas c; const int x = c.textR(100, 0, "Hi"); CHECK(x + textWidth("Hi") == 101); CHECK(litIn(c, 101, 0, Width, Height) == 0);
}
TEST(text_center, "when text is centred, it starts half its width left of the requested x") {
  Canvas c; const int e = c.textC(64, 0, "abcd"); CHECK(e - textWidth("abcd") == 64 - textWidth("abcd") / 2);
}
TEST(text_broken_utf8, "when UTF-8 is cut in the middle of a character, the text is drawn without reading past its end") {
  const char cut[] = {'a', '\xE3', '\x82', 0}; Canvas c; c.text(0, 0, cut); CHECK(lit(c) > 0);
}
TEST(image, "when an image is drawn, its set bits are lit and the padding bits of each row are not") {
  const uint8_t bits[] = {0xFF, 0x80, 0x80, 0x00}; Canvas c; c.image(0, 0, 9, 2, bits);
  CHECK(lit(c) == 9 + 1 && c.get(8, 0) && c.get(0, 1) && !c.get(1, 1) && !c.get(9, 0));
}
TEST(icon_scale, "when an icon is scaled by two, it covers 16x16 pixels") {
  Canvas a, b; a.icon(0, 0, Icon::Bell); b.icon(0, 0, Icon::Bell, Ink::On, 2);
  CHECK(lit(a) > 0 && lit(b) == lit(a) * 4); CHECK(litIn(b, 16, 0, Width, Height) == 0 && litIn(b, 0, 16, Width, Height) == 0);
}
TEST(icon_scale_dots, "when any icon is scaled by two, every dot of it becomes a 2x2 block at twice its place, laid out as at normal size, and no other dot is lit") {
  for (int i = 0; i < (int)Icon::Count; i++) {
    Canvas a, b; a.icon(0, 0, (Icon)i); b.icon(0, 0, (Icon)i, Ink::On, 2);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) CHECK(b.get(x, y) == a.get(x / 2, y / 2));
    CHECK(litIn(b, 16, 0, Width, Height) == 0 && litIn(b, 0, 16, Width, Height) == 0);
  }
}

TEST(format_decimals, "when a value has implied decimals, they are written with leading zeros and the sign kept") {
  char t[14];
  format(5, 2, t); CHECK(!strcmp(t, "0.05")); format(-1234, 2, t); CHECK(!strcmp(t, "-12.34")); format(100, 2, t); CHECK(!strcmp(t, "1.00"));
}
TEST(format_end, "when a value is formatted, the returned pointer is its terminator so a unit can be appended") {
  char t[14]; char* e = format(42, 0, t); CHECK(e == t + 2 && *e == 0); append(e, "kg"); CHECK(!strcmp(t, "42kg"));
}
TEST(approach_limit, "when a value approaches its target for a long time, it reaches the target without passing it") {
  float v = 0; for (int i = 0; i < 1000; i++) { v = approach(v, 10, 16); CHECK(v <= 10); } CHECK(v > 9.99f);
}

TEST(encoder_turn, "when the encoder turns three detents, the list moves three steps and the value changes by three") {
  Keys k; k.encoder(3, false, 16); CHECK(k.step == 3 && k.value == 3 && k.any && !k.ok && !k.back);
  k.encoder(-2, false, 16); CHECK(k.step == -2 && k.value == -2);
  k.encoder(0, false, 16); CHECK(k.step == 0 && !k.any);
}
TEST(encoder_huge, "when the encoder reports an absurd number of detents, the step stays within a hundred") {
  Keys k; k.encoder(100000, false, 16); CHECK(k.step == 100); k.encoder(-100000, false, 16); CHECK(k.step == -100);
}
TEST(encoder_tap, "when the encoder switch is pressed and released quickly, OK fires once on release") {
  Keys k; int ok = 0, back = 0;
  for (int i = 0; i < 5; i++) { k.encoder(0, true, 16); ok += k.ok; back += k.back; CHECK(k.okHeld); }
  k.encoder(0, false, 16); ok += k.ok; back += k.back; CHECK(ok == 1 && back == 0 && !k.okHeld);
}
TEST(encoder_hold, "when the encoder switch is held for half a second, Back fires once and releasing it does not fire OK") {
  Keys k; int ok = 0, back = 0;
  for (int t = 0; t < 1500; t += 16) { k.encoder(0, true, 16); ok += k.ok; back += k.back; }
  k.encoder(0, false, 16); ok += k.ok; back += k.back; CHECK(back == 1 && ok == 0);
}
TEST(buttons_repeat, "when Down is held, the list steps once at first and repeats after the delay") {
  Keys k; int steps = 0;
  for (int t = 0; t < 300; t += 16) { k.buttons(false, true, false, 16); steps += k.step; }
  CHECK(steps == 1);
  for (int t = 0; t < 1000; t += 16) { k.buttons(false, true, false, 16); steps += k.step; }
  CHECK(steps > 5);
}
TEST(buttons_up_value, "when Up is pressed, the list moves back and a value increases") {
  Keys k; k.buttons(true, false, false, 16); CHECK(k.step == -1 && k.value == 1);
}
TEST(buttons_four_back, "when the Back key is held on a four-key pad, Back fires once and does not repeat") {
  Keys k; int back = 0; for (int t = 0; t < 2000; t += 16) { k.buttons(false, false, false, true, 16); back += k.back; } CHECK(back == 1);
}
TEST(buttons_four_ok, "when OK is pressed and released on a four-key pad, OK fires once on release and Back never fires, however long OK was held") {
  Keys k; int ok = 0, back = 0;
  auto run = [&](bool o, int ms) { for (int t = 0; t < ms; t += 16) { k.buttons(false, false, o, false, 16); ok += k.ok; back += k.back; } };
  run(true, 80); CHECK(ok == 0 && k.okHeld); run(false, 80); CHECK(ok == 1 && back == 0 && !k.okHeld);
  run(true, 2000); CHECK(ok == 1); run(false, 80); CHECK(ok == 2 && back == 0);
}
TEST(ok_down_three, "when OK of three buttons goes down, okDown is set for that one frame and OK still fires on release") {
  Keys k; int down = 0, ok = 0;
  for (int t = 0; t < 80; t += 16) { k.buttons(false, false, true, 16); down += k.okDown; ok += k.ok; CHECK(k.okDown == (t == 0)); }
  k.buttons(false, false, false, 16); CHECK(down == 1 && ok == 0 && k.ok && !k.okDown);
}
TEST(ok_down_all_inputs, "when OK goes down on four buttons, the encoder switch or the single button, okDown is set once per press") {
  Keys four, knob, one; int a = 0, b = 0, c = 0;
  for (int press = 0; press < 2; press++) {
    for (int t = 0; t < 700; t += 16) { four.buttons(false, false, true, false, 16); knob.encoder(0, true, 16); one.single(true, 16); a += four.okDown; b += knob.okDown; c += one.okDown; }
    for (int t = 0; t < 400; t += 16) { four.buttons(false, false, false, false, 16); knob.encoder(0, false, 16); one.single(false, 16); a += four.okDown; b += knob.okDown; c += one.okDown; }
  }
  CHECK(a == 2 && b == 2 && c == 2);
}
TEST(press_clock_bounce, "when the contacts bounce on the way down and on the way up, the press is timed at the first edge and the release does not move it") {
  PressClock p;
  p.edge(true, 1000); p.edge(false, 1002); p.edge(true, 1003); CHECK(p.read(true, 1030) && p.at() == 1000);
  p.edge(false, 1500); p.edge(true, 1502); p.edge(false, 1503); CHECK(!p.read(false, 1520) && p.at() == 1000);
  p.edge(true, 2000); CHECK(p.read(true, 2030) && p.at() == 2000);
}
TEST(press_clock_bounce_reads_up, "when the first interrupt of a press already reads the pin as up, the press is still timed at that first edge") {
  PressClock p;
  p.edge(false, 1000); p.edge(true, 1001); CHECK(p.read(true, 1016) && p.at() == 1000);
}
TEST(press_clock_short_tap, "when a press begins and ends between two reads, the next read reports it once and OK fires") {
  PressClock p; Keys k; int down = 0, ok = 0;
  k.buttons(false, false, p.read(false, 984), 16);
  p.edge(true, 990); p.edge(false, 998);
  for (int t = 1000; t < 1080; t += 16) { k.buttons(false, false, p.read(false, t), 16); down += k.okDown; ok += k.ok; }
  CHECK(down == 1 && ok == 1 && p.at() == 990);
}
TEST(press_clock_no_interrupt, "when a press reaches read without any interrupt, such as one from Remote, it is timed at that read and held presses keep that time") {
  PressClock p;
  p.edge(true, 100); p.read(true, 116); p.edge(false, 200); p.read(false, 216);
  CHECK(p.read(true, 5000) && p.at() == 5000); CHECK(p.read(true, 5016) && p.at() == 5000);
}
TEST(time_presses_pin, "when timePresses watches a pin, a press is timed by the interrupt however late the frame reads it") {
  static PressClock p; timePresses(5, p);
  g_ms = 4000; g_level[5] = LOW; g_isr();
  g_ms = 4090; CHECK(p.read(pressed(5), g_ms) && p.at() == 4000);
  g_level[5] = HIGH; g_isr(); g_ms = 0;
}
TEST(hold_full, "when the button is held long enough, the hold completes once and drains after release") {
  Hold h; h.update(false, 16); int done = 0;
  for (int t = 0; t < 2000; t += 16) done += h.update(true, 16, 900);
  CHECK(done == 1 && h.v == 1);
  for (int t = 0; t < 400; t += 16) h.update(false, 16);
  CHECK(h.v == 0);
}
TEST(hold_early, "when the button is released before the time, the hold never completes") {
  Hold h; h.update(false, 16); int done = 0; for (int t = 0; t < 800; t += 16) done += h.update(true, 16, 900); h.update(false, 16);
  CHECK(done == 0 && h.v < 1);
}
TEST(hold_armed, "when the button is already down at reset, the hold waits for a release before it starts filling") {
  Hold h; h.update(false, 16); h.reset(); int done = 0; for (int t = 0; t < 3000; t += 16) done += h.update(true, 16, 900);
  CHECK(done == 0 && h.v == 0);
  h.update(false, 16); for (int t = 0; t < 1000; t += 16) done += h.update(true, 16, 900); CHECK(done == 1);
}

TEST(list_wrap, "when the selection moves past either end, it wraps around") {
  List l; l.move(-1, 4); CHECK(l.sel == 3); l.move(1, 4); CHECK(l.sel == 0); l.move(9, 4); CHECK(l.sel == 1);
}
TEST(list_empty, "when the list has no items, moving and drawing keep the selection at zero") {
  List l; Canvas c; l.move(1, 0); l.draw(c, nullptr, 0, 16); CHECK(l.sel == 0);
}
TEST(toast_expires, "when a toast has been shown long enough, it leaves the panel dark again") {
  Toast t; Canvas c; t.show("Saved");
  for (int i = 0; i < 20; i++) t.draw(c, 16);
  CHECK(lit(c) > 0);
  for (int i = 0; i < 400; i++) t.draw(c, 16);
  c.clear(); t.draw(c, 16); CHECK(lit(c) == 0);
}
TEST(log_overflow, "when more lines are added than the log holds, the newest are shown and scrolling back stops at the oldest one kept") {
  Log g; char t[16]; for (int i = 0; i < 100; i++) { snprintf(t, sizeof t, "L%d", i); g.add(t); }
  auto shows = [&](int first, bool more) {
    Canvas want, got; for (int i = 0; i < 4; i++) { snprintf(t, sizeof t, "L%d", first + i); want.text(1, HeadH + i * RowH + 1, t); }
    if (more) want.icon(119, 55, Icon::Down);
    g.draw(got); return !memcmp(got.buf, want.buf, sizeof got.buf);
  };
  CHECK(shows(96, false));
  g.move(-1000); CHECK(shows(84, true));
  g.move(1000); CHECK(shows(96, false));
}
TEST(wipe_finishes, "when a transition starts, the old frame still shows, it fades out as time passes, and after 160 ms the new frame is shown unchanged") {
  Canvas from, to; from.rect(0, 0, Width, Height); to.px(5, 5); Wipe w; w.begin(from, false);
  int prev = Width * Height + 1;
  for (int i = 0; i < 100; i++) {
    Canvas t = to; w.apply(t, 16);
    if (i < 9) { CHECK(lit(t) > lit(to)); CHECK(lit(t) <= prev); prev = lit(t); }
    if (i >= 9) CHECK(!memcmp(t.buf, to.buf, sizeof t.buf));
  }
}
TEST(wipe_back, "when a transition goes back, the old frame is kept on the right while the new one appears from the left") {
  Canvas from, to; from.rect(0, 0, Width, Height); Wipe w; w.begin(from, true);
  Canvas t = to; w.apply(t, 16 * 4);
  CHECK(!t.get(0, 10) && t.get(Width - 1, 10));
}
struct Probe : Screen {
  int inputs = 0, draws = 0, oks = 0, guards = 0;
  void input(Shell& s) override { inputs++; oks += s.keys.ok; Screen::input(s); }
  void draw(Shell& s) override { draws++; s.c.rect(0, 0, 4, 4); }
  void guard(Shell& s, float) override { guards++; s.c.px(1, 1); }
};
struct Blank : Screen { void draw(Shell&) override {} };
bool sameHeader(const Canvas& a, const Canvas& b) { return !memcmp(a.buf, b.buf, Width * HeadH / 8); }
void idle(Shell& s, int ms) { for (int t = 0; t < ms; t += 100) s.frame(100); }
void press(Shell& s, bool ok, bool back) { s.keys.ok = ok; s.keys.back = back; s.keys.any = true; s.frame(16); s.keys.swallow(); s.keys.any = false; }

TEST(shell_power_stages, "when nothing is touched, the panel dims, then guards against burn-in, then switches off at the set times") {
  Probe p; Shell s(p); s.dimMs = 1000; s.guardMs = 2000; s.offMs = 3000;
  idle(s, 900); CHECK(s.power() == Power::Active);
  idle(s, 100); CHECK(s.power() == Power::Dim);
  idle(s, 1000); CHECK(s.power() == Power::Guard);
  idle(s, 1000); CHECK(s.power() == Power::Off);
}
TEST(shell_never_off, "when the off time is zero, the panel never switches off however long it idles") {
  Probe p; Shell s(p); s.guardMs = 0; s.offMs = 0; idle(s, 600000); CHECK(s.power() == Power::Dim);
}
TEST(shell_wake, "when a key is pressed while dimmed, the panel is fully lit again") {
  Probe p; Shell s(p); s.dimMs = 1000; idle(s, 1500); CHECK(s.power() == Power::Dim); press(s, true, false); CHECK(s.power() == Power::Active);
}
TEST(shell_wake_press_ignored, "when the press that wakes a guarded panel arrives, the screen does not see it") {
  Probe p; Shell s(p); s.dimMs = 1000; s.guardMs = 2000; idle(s, 2500); CHECK(s.power() == Power::Guard);
  const int before = p.oks; press(s, true, false); CHECK(s.power() == Power::Active); CHECK(p.oks == before);
}
TEST(shell_guard_draws_root, "when the panel is in guard mode, only the guard screen of the root is drawn") {
  Probe p; Shell s(p); s.dimMs = 100; s.guardMs = 200; idle(s, 100); const int d = p.draws; idle(s, 500);
  CHECK(p.draws == d); CHECK(p.guards > 0); CHECK(lit(s.c) == 1);
}
TEST(shell_guard_bottom, "when two screens are stacked and the panel guards against burn-in, the screen at the bottom is asked and the one on top is not") {
  Probe root, top; Shell s(root); s.dimMs = 100; s.guardMs = 200; s.push(top); idle(s, 500);
  CHECK(s.power() == Power::Guard); CHECK(root.guards > 0 && top.guards == 0);
}
TEST(shell_never_dim, "when the dim time is zero, the panel stays fully lit however long it idles") {
  Probe p; Shell s(p); s.dimMs = 0; s.guardMs = 0; s.offMs = 0; idle(s, 600000); CHECK(s.power() == Power::Active);
}
TEST(shell_wake_off_press_ignored, "when the press that wakes a switched-off panel arrives, the panel is lit again and the screen does not see the press") {
  Probe p; Shell s(p); s.dimMs = 100; s.guardMs = 200; s.offMs = 300; idle(s, 1000); CHECK(s.power() == Power::Off);
  const int before = p.oks; press(s, true, false); CHECK(s.power() == Power::Active); CHECK(p.oks == before);
}
TEST(shell_off_dark, "when the panel is off, the frame is empty") {
  Probe p; Shell s(p); s.guardMs = 0; s.offMs = 500; idle(s, 1000); CHECK(s.power() == Power::Off && lit(s.c) == 0);
}
TEST(shell_alert, "when an alert is raised, the panel stays lit and the screen gets no input until OK dismisses it") {
  Probe p; Shell s(p); s.dimMs = 100; s.guardMs = 200; s.offMs = 300; idle(s, 1000); CHECK(s.power() == Power::Off);
  s.alert("Hot"); CHECK(s.alerting() && s.power() == Power::Active);
  const int before = p.inputs; idle(s, 1000); CHECK(p.inputs == before && s.alerting() && lit(s.c) > 0);
  press(s, true, false); CHECK(!s.alerting()); CHECK(p.inputs == before);
}
TEST(shell_alert_again, "when a second alert is raised while one is open, it replaces the first, the cue sounds for both, and one OK closes it") {
  static int alerts; alerts = 0;
  Probe p; Shell s(p); s.cue = [](Cue c) { alerts += c == Cue::Alert; };
  s.alert("first"); s.frame(16); s.alert("second", "line"); s.frame(16); CHECK(alerts == 2 && s.alerting());
  Canvas want; alarm(want, Icon::Warn, "second", "line", 16); CHECK(!memcmp(s.c.buf, want.buf, sizeof want.buf));
  press(s, true, false); CHECK(!s.alerting());
}
TEST(shell_alert_back, "when Back is pressed during an alert, the alert closes and the screen below is not popped") {
  Probe a, b; Shell s(a); s.push(b); s.alert("x"); press(s, false, true);
  CHECK(!s.alerting() && s.depth() == 1);
}
struct Reached : Screen {                  // counts the frames in which a key reached the screen
  int keyed = 0;
  void input(Shell& s) override { keyed += s.keys.step || s.keys.ok || s.keys.back; }
  void draw(Shell&) override {}
};
// Frames of 16 ms with these of the four buttons down.
void four(Shell& s, int ms, bool up, bool down, bool ok, bool back) { for (int t = 0; t < ms; t += 16) { s.keys.buttons(up, down, ok, back, 16); s.frame(16); } }
TEST(shell_alert_any_key, "when an alert that any key closes is up, each of Up, Down, OK and Back closes it and the screen below sees nothing of the press") {
  for (int k = 0; k < 4; k++) {
    Probe root; Reached r; Shell s(root); s.push(r); four(s, 100, 0, 0, 0, 0);
    s.alert("Time is up", nullptr, Icon::Bell, true); four(s, 100, 0, 0, 0, 0); CHECK(s.alerting());
    four(s, 16, k == 0, k == 1, k == 2, k == 3); CHECK(!s.alerting());
    four(s, 1000, k == 0, k == 1, k == 2, k == 3); four(s, 400, 0, 0, 0, 0);   // held past the repeat, then let go
    CHECK(r.keyed == 0 && s.depth() == 1);
    four(s, 80, k == 0, k == 1, k == 2, k == 3); four(s, 80, 0, 0, 0, 0); CHECK(r.keyed > 0);   // the next press is the screen's
  }
}
TEST(shell_alert_any_key_held, "when a button is already down as an alert that any key closes comes up, the alert stays until it is let go and pressed again") {
  Reached r; Shell s(r); four(s, 100, 1, 0, 0, 0); s.alert("x", nullptr, Icon::Bell, true);
  const int before = r.keyed; four(s, 1000, 1, 0, 0, 0); four(s, 400, 0, 0, 0, 0); CHECK(s.alerting() && r.keyed == before);
  four(s, 16, 1, 0, 0, 0); CHECK(!s.alerting() && r.keyed == before);
}
TEST(shell_alert_any_key_three, "when OK of three buttons closes an alert that any key closes, its release does not reach the screen") {
  Reached r; Shell s(r); s.alert("x", nullptr, Icon::Bell, true);
  auto run = [&](bool o, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.buttons(false, false, o, 16); s.frame(16); } };
  run(true, 160); CHECK(!s.alerting()); run(false, 400); CHECK(r.keyed == 0);
}
TEST(shell_alert_any_key_single, "when one button is used, a tap closes an alert that any key closes, and a tap from before the alert does not") {
  Reached r; Shell s(r);
  auto run = [&](bool b, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.single(b, 16); s.frame(16); } };
  run(true, 80); run(false, 100); s.alert("x", nullptr, Icon::Bell, true);
  run(false, 600); CHECK(s.alerting() && r.keyed == 0);
  run(true, 80); CHECK(!s.alerting()); run(false, 600); CHECK(r.keyed == 0);
}
TEST(shell_alert_up_down_stay, "when an alert is raised without asking for any key, Up and Down leave it open") {
  Reached r; Shell s(r); s.alert("x"); four(s, 80, 1, 0, 0, 0); four(s, 400, 0, 0, 0, 0); four(s, 80, 0, 1, 0, 0); CHECK(s.alerting() && r.keyed == 0);
}
struct Downs : Screen {
  int downs = 0, oks = 0;
  void (*act)(Shell&) = nullptr;
  void input(Shell& s) override { downs += s.keys.okDown; oks += s.keys.ok; if (s.keys.okDown && act) act(s); }
  void draw(Shell&) override {}
};
TEST(shell_ok_down_wake, "when the press that wakes a guarded panel arrives, the screen sees no okDown and no OK, and the next press reaches it") {
  Downs d; Shell s(d); s.dimMs = 100; s.guardMs = 1000; idle(s, 1500); CHECK(s.power() == Power::Guard);
  four(s, 80, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(d.downs == 0 && d.oks == 0);
  four(s, 80, 0, 0, 1, 0); four(s, 80, 0, 0, 0, 0); CHECK(d.downs == 1 && d.oks == 1);
}
TEST(shell_ok_down_alert, "when OK closes an alert, the screen sees no okDown for that press") {
  for (bool any : {false, true}) {
    Downs d; Shell s(d); four(s, 400, 0, 0, 0, 0); s.alert("x", nullptr, Icon::Bell, any);
    four(s, 80, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(!s.alerting() && d.downs == 0 && d.oks == 0);
  }
}
TEST(shell_ok_down_opens_alert, "when a screen raises an alert or asks a question as OK goes down, letting go of that press closes and answers nothing") {
  Downs a; a.act = [](Shell& s) { s.alert("x"); }; Shell s(a);
  four(s, 200, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(s.alerting());
  four(s, 80, 0, 0, 1, 0); four(s, 80, 0, 0, 0, 0); CHECK(!s.alerting());
  Downs q; q.act = [](Shell& s) { s.ask("t", "?", "No", "Yes", nullptr); }; Shell t(q);
  four(t, 200, 0, 0, 1, 0); four(t, 400, 0, 0, 0, 0); CHECK(t.asking());
  four(t, 80, 0, 0, 1, 0); four(t, 80, 0, 0, 0, 0); CHECK(!t.asking());
}
TEST(shell_ok_down_pushes, "when a screen pushes another as OK goes down, the new screen does not get the OK of that press") {
  static Downs next; next = Downs();
  Downs root; root.act = [](Shell& s) { s.push(next); }; Shell s(root);
  four(s, 200, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(s.depth() == 1 && next.downs == 0 && next.oks == 0);
  four(s, 80, 0, 0, 1, 0); four(s, 80, 0, 0, 0, 0); CHECK(next.downs == 1 && next.oks == 1);
}
TEST(shell_ok_down_stays, "when a screen only uses okDown and opens nothing, it still gets the OK of the same press") {
  Downs d; d.act = [](Shell& s) { s.toast("go"); }; Shell s(d);
  four(s, 80, 0, 0, 1, 0); four(s, 80, 0, 0, 0, 0); CHECK(d.downs == 1 && d.oks == 1);
}
TEST(shell_hold_action_release, "when the confirmation of an action is held on four keys, letting go neither closes the alert the action raised nor asks for the confirmation again") {
  for (bool alerts : {false, true}) {
    static int ran; static bool raise; ran = 0; raise = alerts;
    static const Setting rows[] = {Setting::action("Reset", Icon::Trash, [](Shell& s) { ran++; if (raise) s.alert("Done"); }, "sure?")};
    Blank root; Form f("S", rows, 1); Shell s(root); s.push(f); s.frame(16); s.frame(1000);
    four(s, 80, 0, 0, 1, 0); four(s, 1500, 0, 0, 0, 0); four(s, 1500, 0, 0, 1, 0); CHECK(ran == 1);
    four(s, 400, 0, 0, 0, 0); CHECK(ran == 1 && s.alerting() == alerts);
    if (alerts) { four(s, 80, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(!s.alerting()); }
    Canvas list; header(list, "S", s.status); CHECK(sameHeader(s.c, list));
  }
}
TEST(shell_opened_while_held, "when a screen raises an alert while OK is held, letting go does not close it and the next press does") {
  struct Late : Screen { Hold hold; void input(Shell& s) override { if (hold.update(s.keys.okHeld, s.dt)) s.alert("x"); } void draw(Shell&) override {} } late;
  Shell s(late); four(s, 100, 0, 0, 0, 0); four(s, 1200, 0, 0, 1, 0); CHECK(s.alerting()); four(s, 400, 0, 0, 0, 0); CHECK(s.alerting());
  four(s, 80, 0, 0, 1, 0); four(s, 80, 0, 0, 0, 0); CHECK(!s.alerting());
}
TEST(shell_depth, "when more screens are pushed than the stack holds, seven stay stacked above the root and the extra pushes are ignored") {
  Probe root, p[12]; Shell s(root); for (auto& x : p) s.push(x);
  CHECK(s.depth() == 7 && &s.top() == &p[6]);
  s.push(p[11]); CHECK(s.depth() == 7 && &s.top() == &p[6]);
}
TEST(shell_push_during_wipe, "when a screen is pushed while the transition of the last push is still running, the new screen is on top and is shown whole when the transition ends") {
  Probe root, a, b; Shell s(root); s.push(a); s.frame(16); s.frame(16); s.push(b); CHECK(s.depth() == 2 && &s.top() == &b);
  idle(s, 300); s.frame(16); CHECK(lit(s.c) == 16);
}
TEST(shell_pop_root, "when the root screen is shown, popping and going home change nothing") {
  Probe root; Shell s(root); s.pop(); s.home(); CHECK(s.depth() == 0 && &s.top() == &root);
}
TEST(shell_home, "when screens are stacked and home is called, only the root remains") {
  Probe root, a, b; Shell s(root); s.push(a); s.push(b); CHECK(s.depth() == 2); s.home(); CHECK(s.depth() == 0 && &s.top() == &root);
}
TEST(shell_back_pops, "when Back is pressed on a screen with the default input, the screen is closed") {
  Probe root, a; Shell s(root); s.push(a); s.frame(16); press(s, false, true); CHECK(s.depth() == 0);
}
TEST(shell_cues, "when a toast or an alert is raised, the cue callback is told once for each") {
  static int toasts, alerts; toasts = alerts = 0;
  Probe p; Shell s(p); s.cue = [](Cue c) { toasts += c == Cue::Toast; alerts += c == Cue::Alert; };
  s.toast("a"); CHECK(toasts == 1 && alerts == 0); s.alert("b"); CHECK(toasts == 1 && alerts == 1);
}
namespace {
Canvas alarmWithToast(bool onTop, bool toastFirst = false) {
  Probe p; Shell s(p); s.frame(16);
  if (toastFirst) s.toast("Saved", Icon::Check, onTop);
  s.alert("Hot");
  if (!toastFirst) s.toast("Saved", Icon::Check, onTop);
  for (int i = 0; i < 40; i++) s.frame(16);
  return s.c;
}
Canvas alarmAlone() { Probe p; Shell s(p); s.frame(16); s.alert("Hot"); for (int i = 0; i < 40; i++) s.frame(16); return s.c; }
}
TEST(shell_toast_on_top, "when a toast is raised on top, it is drawn over an alert whether it came before or after the alert, and goes away by itself") {
  const Canvas alone = alarmAlone();
  for (bool first : {false, true}) {
    const Canvas over = alarmWithToast(true, first);
    CHECK(memcmp(over.buf, alone.buf, sizeof over.buf));
    for (int y = 0; y < 46; y++) for (int x = 0; x < Width; x++) CHECK(over.get(x, y) == alone.get(x, y));
  }
  Probe p; Shell s(p); s.frame(16); s.alert("Hot"); s.toast("Saved", Icon::Check, true);
  for (int i = 0; i < 400; i++) s.frame(16);
  Probe q; Shell t(q); t.frame(16); t.alert("Hot"); for (int i = 0; i < 400; i++) t.frame(16);
  CHECK(!memcmp(s.c.buf, t.c.buf, sizeof s.c.buf));
}
TEST(shell_toast_after_alert, "when a toast is raised during an alert without asking to be on top, the alert is drawn alone and the toast comes after it is closed") {
  const Canvas alone = alarmAlone(), held = alarmWithToast(false);
  CHECK(!memcmp(held.buf, alone.buf, sizeof held.buf));
  Probe p; Shell s(p); s.frame(16); s.alert("Hot"); s.toast("Saved"); for (int i = 0; i < 400; i++) s.frame(16);
  press(s, true, false); for (int i = 0; i < 20; i++) s.frame(16);
  CHECK(!s.alerting() && lit(s.c) > litIn(s.c, 0, 0, Width, 46));
}
TEST(shell_toast_newer, "when a level or a toast follows a toast on top during an alert, the alert is drawn alone again") {
  for (bool level : {false, true}) {
    Probe p; Shell s(p); s.frame(16); s.alert("Hot"); s.toast("Saved", Icon::Check, true);
    for (int i = 0; i < 10; i++) s.frame(16);
    if (level) s.level(Icon::Speaker, 3, 0, 10); else s.toast("Later");
    for (int i = 0; i < 30; i++) s.frame(16);
    const Canvas alone = alarmAlone();
    CHECK(!memcmp(s.c.buf, alone.buf, sizeof s.c.buf));
  }
}
struct CountingPanel {
  int contrast_ = -1, ons = 0, offs = 0, shows = 0; bool works = true;
  bool contrast(uint8_t v) { if (works) contrast_ = v; return works; }
  bool power(bool on) { if (works) on ? ons++ : offs++; return works; }
  bool show(const Canvas&) { if (works) shows++; return works; }
};
TEST(shell_contrast, "when the panel dims and then switches off, it gets an eighth of the contrast, is powered down, and is powered up again on a key") {
  CountingPanel panel;
  Probe p; Shell s(p); s.contrast = 160; s.dimMs = 500; s.guardMs = 0; s.offMs = 1000;
  s.frame(16); CHECK(s.show(panel)); CHECK(panel.contrast_ == 160 && panel.ons == 0 && panel.shows == 1);
  idle(s, 600); s.show(panel); CHECK(panel.contrast_ == 20);
  idle(s, 600); s.show(panel); CHECK(panel.offs == 1); const int shows = panel.shows; s.show(panel); CHECK(panel.shows == shows);
  press(s, true, false); s.show(panel); CHECK(panel.ons == 1 && panel.contrast_ == 160);
}
TEST(shell_contrast_retry, "when the panel does not take a contrast change, the change is sent again on the next show until it arrives") {
  CountingPanel panel;
  Probe p; Shell s(p); s.contrast = 160; s.dimMs = 500; s.guardMs = 0; s.offMs = 0;
  s.frame(16); s.show(panel); CHECK(panel.contrast_ == 160);
  idle(s, 600); panel.works = false; CHECK(!s.show(panel)); CHECK(panel.contrast_ == 160);
  CHECK(!s.show(panel)); panel.works = true; CHECK(s.show(panel)); CHECK(panel.contrast_ == 20);
  const int shows = panel.shows; CHECK(s.show(panel)); CHECK(panel.shows == shows + 1 && panel.contrast_ == 20);
}
TEST(shell_wake_retry, "when waking the panel from off fails, power is sent again on the next show until the panel is on") {
  CountingPanel panel;
  Probe p; Shell s(p); s.contrast = 160; s.dimMs = 0; s.guardMs = 0; s.offMs = 1000;
  s.frame(16); s.show(panel); idle(s, 1200); s.show(panel); CHECK(panel.offs == 1);
  press(s, true, false); panel.works = false; CHECK(!s.show(panel)); CHECK(panel.ons == 0);
  panel.works = true; CHECK(s.show(panel)); CHECK(panel.ons == 1 && panel.contrast_ == 160);
  CHECK(s.show(panel)); CHECK(panel.ons == 1);
}
TEST(shell_off_retry, "when switching the panel off fails, the panel is told again on the next show until it is off") {
  CountingPanel panel;
  Probe p; Shell s(p); s.contrast = 160; s.dimMs = 0; s.guardMs = 0; s.offMs = 1000;
  s.frame(16); s.show(panel); idle(s, 1200); panel.works = false; CHECK(!s.show(panel)); CHECK(panel.offs == 0);
  panel.works = true; CHECK(s.show(panel)); CHECK(panel.offs == 1);
}

TEST(form_info_readonly, "when OK is pressed on an info row, nothing changes, and Back then closes the form because no editor is open") {
  Blank root; const Setting rows[] = {Setting::info("Version", Icon::Info, "1.0")};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); s.frame(200); const Canvas before = s.c;
  press(s, true, false); s.frame(200); CHECK(s.depth() == 1); CHECK(!memcmp(s.c.buf, before.buf, sizeof before.buf));
  press(s, false, true); CHECK(s.depth() == 0);
}
TEST(form_status, "when the Shell has a status, the header of a settings page and of each of its editors shows it, keeping the item's icon") {
  Blank root; int n = 5, choice = 0, minutes = 60; char name[8] = "ab"; static const char* const names[] = {"A", "B"};
  const Setting rows[] = {Setting::number("Volume", Icon::Speaker, &n, 0, 10), Setting::choice("Unit", Icon::Temp, &choice, names, 2),
    Setting::time("Report", Icon::Bell, &minutes), Setting::text("Name", Icon::Pin, name, sizeof name),
    Setting::action("Reset", Icon::Trash, [](Shell&) {}, "sure?")};
  Form f("Settings", rows, 5); Shell s(root); s.status.battery = 40; s.push(f); s.frame(16); s.frame(1000);
  Canvas list; header(list, "Settings", s.status); CHECK(sameHeader(s.c, list));
  for (const Setting& r : rows) {
    press(s, true, false); s.frame(1000);
    Canvas editor; header(editor, r.label, s.status, r.icon); CHECK(sameHeader(s.c, editor));
    press(s, false, true); s.keys.step = 1; s.frame(16); s.keys.swallow(); s.frame(1000);
  }
}
TEST(ask_status, "when the Shell has a status, the header of a question shows it") {
  Blank root; Shell s(root); s.status.battery = 40; s.ask("Power", "Turn it off?", "No", "Off", nullptr); s.frame(16); s.frame(1000);
  Canvas want; header(want, "Power", s.status); CHECK(sameHeader(s.c, want));
  Canvas bare; header(bare, "Power"); CHECK(!sameHeader(s.c, bare));
}
TEST(shell_status_unset, "when the Shell has no status set, the header of a question is the plain header") {
  Blank root; Shell s(root); s.ask("Power", "Turn it off?", "No", "Off", nullptr); s.frame(16); s.frame(1000);
  Canvas bare; header(bare, "Power"); CHECK(sameHeader(s.c, bare));
}
TEST(header_status_icon, "when a header has an icon and an empty status, it is drawn like the plain header with that icon, in every theme") {
  const Theme was = currentTheme();
  for (const Theme* t : {&theme::link, &theme::band, &theme::quiet}) {
    setTheme(*t); Canvas a, b; header(a, "A long title that is cut", Status(), Icon::Bell); header(b, "A long title that is cut", nullptr, Icon::Bell);
    CHECK(!memcmp(a.buf, b.buf, sizeof a.buf));
  }
  setTheme(was);
}
TEST(header_status_icon_left, "when a header has both a status and an icon, the status keeps its place at the right and the icon stands left of it") {
  Canvas with, without; header(with, "t", Status(nullptr, 40), Icon::Bell); header(without, "t", Status(nullptr, 40));
  const int batteryLeft = Width - 13, iconLeft = batteryLeft - 11;
  for (int y = 0; y < HeadH; y++) for (int x = batteryLeft; x < Width; x++) CHECK(with.get(x, y) == without.get(x, y));
  CHECK(litIn(with, iconLeft, 3, iconLeft + 8, 11) > litIn(without, iconLeft, 3, iconLeft + 8, 11));
}
TEST(form_page, "when OK is pressed on a page row, that page opens on top of the form") {
  Blank root; Probe sub; const Setting rows[] = {Setting::page("More", Icon::Gear, sub)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); press(s, true, false); s.frame(16);
  CHECK(s.depth() == 2 && &s.top() == &sub);
}
TEST(form_page_value, "when a page row has a value, the value is drawn beside the arrow and OK still opens the page") {
  Blank root; Probe sub;
  const Setting plain[] = {Setting::page("More", Icon::Gear, sub)}, valued[] = {Setting::page("More", Icon::Gear, sub, "5 min")};
  auto draw = [&](const Setting* rows) { Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); s.frame(400); return s.c; };
  const Canvas without = draw(plain), with = draw(valued);
  int valueDots = 0;
  for (int y = 16; y < 28; y++) {
    for (int x = 60; x < 105; x++) valueDots += with.get(x, y) != without.get(x, y);
    for (int x = 107; x < 115; x++) CHECK(with.get(x, y) == without.get(x, y));
  }
  CHECK(valueDots > 0);
  Form f("t", valued, 1); Shell s(root); s.push(f); s.frame(16); press(s, true, false); s.frame(16);
  CHECK(s.depth() == 2 && &s.top() == &sub);
}
TEST(form_page_value_live, "when the text behind the value of a page row changes while the form is open, the next draw shows the new text") {
  Blank root; Probe sub; char level[8] = "80%"; const Setting rows[] = {Setting::page("Battery", Icon::Battery, sub, level)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); s.frame(400); const Canvas before = s.c;
  strcpy(level, "15%"); s.frame(16); CHECK(memcmp(before.buf, s.c.buf, sizeof before.buf) != 0);
  strcpy(level, "80%"); s.frame(16); CHECK(!memcmp(before.buf, s.c.buf, sizeof before.buf));
}
TEST(list_value_mark_signal, "when a list row has a value, a mark and a signal strength, the value is drawn left of the mark and the mark stays where it is without a value") {
  auto draw = [](const Item& row) { Canvas c; List l; c.clear(); l.draw(c, &row, 1, 16); return c; };
  const Canvas without = draw(Item("x").sub().signal(3)), with = draw(Item("x", Icon::None, "80%").sub().signal(3));
  int valueDots = 0;
  for (int y = 16; y < 28; y++) {
    for (int x = 50; x < 94; x++) valueDots += with.get(x, y) != without.get(x, y);
    for (int x = 94; x < 128; x++) CHECK(with.get(x, y) == without.get(x, y));
  }
  CHECK(valueDots > 0);
}
TEST(form_row_limit, "when a form is given more rows than it can hold, it still scrolls and draws without reading past the table") {
  Blank root; bool v = false; Setting rows[40]; for (auto& r : rows) r = Setting::flag("x", Icon::None, &v);
  Form f("t", rows, 40); Shell s(root); s.push(f);
  for (int i = 0; i < 30; i++) { s.keys.step = 1; s.keys.any = true; s.frame(16); s.keys.swallow(); s.keys.any = false; s.frame(16); }
  CHECK(s.depth() == 1);
}
TEST(form_number_single_wrap, "when one button is the only input and a number is at its top, the next tap takes it to the bottom, so it can be lowered") {
  Blank root; int v = 5; const Setting rows[] = {Setting::number("n", Icon::None, &v, 0, 10)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16);
  auto run = [&](bool b, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.single(b, 16); s.frame(16); } };
  auto tap = [&] { run(true, 80); run(false, 400); };
  run(true, 600); run(false, 100);                       // hold: opens the ruler
  for (int i = 0; i < 5; i++) tap();
  run(true, 600); run(false, 100); CHECK(v == 10);      // 5 taps reach the top and stay there when saved
  run(true, 600); run(false, 100); tap(); tap();
  run(true, 600); run(false, 100); CHECK(v == 1);       // one tap past 10 goes to 0, the next gives 1
  CHECK(s.depth() == 1);
}
TEST(form_number_single_step, "when one button is the only input and the step does not divide the range, two taps from the last step before the top end at the bottom") {
  Blank root; int v = 9; const Setting rows[] = {Setting::number("n", Icon::None, &v, 0, 10, 3)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16);
  auto run = [&](bool b, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.single(b, 16); s.frame(16); } };
  run(true, 600); run(false, 100); run(true, 80); run(false, 400);   // 9 + 3 is past 10: it stops at 10 first
  run(true, 80); run(false, 400);
  run(true, 600); run(false, 100); CHECK(v == 0);
}
TEST(form_number_buttons_stop, "when Up is pressed on a number that is at its top, with three buttons, it stays at the top") {
  Blank root; int v = 10; const Setting rows[] = {Setting::number("n", Icon::None, &v, 0, 10)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16);
  auto run = [&](bool u, bool o, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.buttons(u, false, o, 16); s.frame(16); } };
  run(false, true, 80); run(false, false, 80);
  for (int i = 0; i < 3; i++) { run(true, false, 80); run(false, false, 80); }
  run(false, true, 80); run(false, false, 80); CHECK(v == 10);
}
TEST(form_choice_many, "when a choice has more than 20 options, the 25th and the last can be selected and are kept") {
  Blank root; int v = 24; static const char* const names[30] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "A", "B", "C", "D"};
  const Setting rows[] = {Setting::choice("c", Icon::None, &v, names, 30)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); press(s, true, false); s.frame(300); CHECK(litIn(s.c, 0, 16, 120, 64) > 0);
  press(s, true, false); CHECK(v == 24);
  press(s, true, false); s.keys.step = 1; s.keys.any = true; for (int i = 0; i < 5; i++) { s.frame(16); } s.keys.swallow(); s.keys.any = false;
  press(s, true, false); CHECK(v == 29);
}
TEST(form_choice_draws_row, "when a choice has more than 20 options and one beyond the 20th is selected, its name is drawn in the list") {
  Blank root; int v = 25; static const char* names[30] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o", "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "WWWWWW", "B", "C", "D"};
  const Setting rows[] = {Setting::choice("c", Icon::None, &v, names, 30)};
  auto draw = [&](const char* name) {
    names[25] = name; Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); press(s, true, false); s.frame(400); return s.c;
  };
  const Canvas named = draw("WWWWWW"), empty = draw("");
  CHECK(memcmp(named.buf, empty.buf, sizeof named.buf) != 0);
}
TEST(form_action_back_four, "when Back is pressed on four buttons while a warning asks for a hold, the question closes and nothing runs") {
  Blank root; static int ran; ran = 0; const Setting rows[] = {Setting::action("a", Icon::None, [](Shell&) { ran++; }, "sure?")};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16); s.frame(400); const Canvas list = s.c;
  auto run = [&](bool o, bool b, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.buttons(false, false, o, b, 16); s.frame(16); } };
  run(true, false, 80); run(false, false, 400); CHECK(memcmp(list.buf, s.c.buf, sizeof list.buf) != 0);
  run(false, true, 80); run(false, false, 400);
  CHECK(!ran); CHECK(s.depth() == 1); CHECK(!memcmp(list.buf, s.c.buf, sizeof list.buf));
}
TEST(form_action_hold_three, "when OK is held for the warning on three buttons, the question stays open through the Back that a long press makes, and then runs") {
  Blank root; static int ran; ran = 0; const Setting rows[] = {Setting::action("a", Icon::None, [](Shell&) { ran++; }, "sure?")};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16);
  auto run = [&](bool o, int ms) { for (int t = 0; t < ms; t += 16) { s.keys.buttons(false, false, o, 16); s.frame(16); } };
  run(true, 80); run(false, 400); run(true, 1200); run(false, 100);
  CHECK(ran == 1); CHECK(s.depth() == 1);
}

uint8_t gfMul(uint8_t a, uint8_t b) { uint8_t r = 0; for (; b; b >>= 1) { if (b & 1) r ^= a; a = (uint8_t)(a << 1 ^ (a & 0x80 ? 0x11D : 0)); } return r; }
int formatRemainder(int data5) { int r = data5 << 10; for (int i = 14; i >= 10; i--) if (r >> i & 1) r ^= 0x537 << (i - 10); return r; }

struct Decoded { bool ok = false; char text[80] = ""; int mask = -1, version = 0; bool syndromes = false, padding = false, remainder = false, copies = false; };

Decoded decode(const QR& q) {
  Decoded d;
  const int n = q.size(), v = (n - 21) / 4; d.version = v + 1;
  const int nd = v == 0 ? 19 : v == 1 ? 34 : 55, ne = v == 0 ? 7 : v == 1 ? 10 : 15;
  auto read = [&](int x, int y) { return (int)q.module(x, y); };
  int a = 0, b = 0;
  for (int i = 0; i < 6; i++) a |= read(8, i) << i;
  a |= read(8, 7) << 6; a |= read(8, 8) << 7; a |= read(7, 8) << 8;
  for (int i = 9; i < 15; i++) a |= read(14 - i, 8) << i;
  for (int i = 0; i < 8; i++) b |= read(n - 1 - i, 8) << i;
  for (int i = 8; i < 15; i++) b |= read(8, n - 15 + i) << i;
  d.copies = a == b;
  const int f = (a ^ 0x5412) >> 10;
  if ((a ^ 0x5412) != (f << 10 | formatRemainder(f)) || f >> 3 != 1) return d;
  d.mask = f & 7;
  auto reserved = [&](int x, int y) {
    if ((x < 9 && y < 9) || (x >= n - 8 && y < 9) || (x < 9 && y >= n - 8)) return true;
    if (x == 6 || y == 6) return true;
    return v > 0 && x >= n - 9 && x <= n - 5 && y >= n - 9 && y <= n - 5;
  };
  auto flipped = [&](int x, int y) {
    switch (d.mask) {
      case 0: return (x + y) % 2 == 0; case 1: return y % 2 == 0; case 2: return x % 3 == 0; case 3: return (x + y) % 3 == 0;
      case 4: return (y / 2 + x / 3) % 2 == 0; case 5: return x * y % 2 + x * y % 3 == 0;
      case 6: return (x * y % 2 + x * y % 3) % 2 == 0; default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
  };
  uint8_t cw[70] = {}; int bit = 0, extra = 0; bool up = true;
  for (int x = n - 1; x > 0; x -= 2) {
    if (x == 6) x = 5;
    for (int i = 0; i < n; i++) for (int j = 0; j < 2; j++) {
      const int xx = x - j, yy = up ? n - 1 - i : i;
      if (reserved(xx, yy)) continue;
      const int bitv = read(xx, yy) ^ (flipped(xx, yy) ? 1 : 0);
      if (bit < (nd + ne) * 8) cw[bit >> 3] |= (uint8_t)(bitv << (7 - (bit & 7))); else extra |= bitv;
      bit++;
    }
    up = !up;
  }
  d.remainder = extra == 0;
  d.syndromes = true;
  for (int k = 0; k < ne; k++) {
    uint8_t root = 1; for (int i = 0; i < k; i++) root = gfMul(root, 2);
    uint8_t s = 0; for (int i = 0; i < nd + ne; i++) s = (uint8_t)(gfMul(s, root) ^ cw[i]);
    if (s) d.syndromes = false;
  }
  if (cw[0] >> 4 != 4) return d;
  const int len = (cw[0] & 15) << 4 | cw[1] >> 4;
  if (len + 2 > nd || len >= (int)sizeof d.text) return d;
  for (int i = 0; i < len; i++) d.text[i] = (char)(cw[1 + i] << 4 | cw[2 + i] >> 4);
  d.text[len] = 0;
  d.padding = (cw[1 + len] & 15) == 0;
  for (int i = len + 2, k = 0; i < nd; i++, k++) if (cw[i] != (k & 1 ? 0x11 : 0xEC)) d.padding = false;
  d.ok = true;
  return d;
}

void roundTrip(const char* text, int version) {
  QR q; CHECK(q.make(text));
  const Decoded d = decode(q);
  CHECK(d.ok); CHECK(d.version == version); CHECK(q.size() == 17 + 4 * version);
  CHECK(!strcmp(d.text, text)); CHECK(d.syndromes); CHECK(d.padding); CHECK(d.remainder); CHECK(d.copies);
}

TEST(qr_small, "when a short text is encoded, a reader gets the same text back from a version 1 symbol") { roundTrip("Tenbyo", 1); }
TEST(qr_empty, "when the text is empty, a valid version 1 symbol with no data is made") { roundTrip("", 1); }
TEST(qr_v1_max, "when the text is 17 bytes, it still fits version 1") { roundTrip("12345678901234567", 1); }
TEST(qr_v2_min, "when the text is 18 bytes, version 2 is used") { roundTrip("123456789012345678", 2); }
TEST(qr_v2_max, "when the text is 32 bytes, it still fits version 2") { roundTrip("12345678901234567890123456789012", 2); }
TEST(qr_v3_min, "when the text is 33 bytes, version 3 is used") { roundTrip("123456789012345678901234567890123", 3); }
TEST(qr_v3_max, "when the text is 53 bytes, it fits version 3 and the alignment pattern does not disturb the data") {
  roundTrip("12345678901234567890123456789012345678901234567890123", 3);
}
TEST(qr_too_long, "when the text is 54 bytes, it is refused") { QR q; CHECK(!q.make("123456789012345678901234567890123456789012345678901234")); }
TEST(qr_utf8, "when the text has multi-byte characters, every byte survives") { roundTrip("日本語 Wi-Fi \xFF\x80", 2); }
TEST(qr_wifi, "when a Wi-Fi sign-in text is encoded, a reader gets the escaped text back") {
  char w[54]; CHECK(wifiText(w, sizeof w, "home;net", "pa\\ss")); roundTrip(w, 3);
}
TEST(qr_every_length, "when the text is any length that fits, a reader gets it back with a clean error check") {
  char t[60];
  for (int len = 0; len <= QR::MaxBytes; len++) {
    for (int i = 0; i < len; i++) t[i] = (char)('!' + (i * 7 + len) % 90);
    t[len] = 0; QR q; CHECK(q.make(t)); const Decoded d = decode(q); CHECK(d.ok && d.syndromes && !strcmp(d.text, t));
  }
}
TEST(qr_fixed_patterns, "when a symbol is made, it has the three finder patterns, the timing lines and the dark module") {
  QR q; q.make("Tenbyo"); const int n = q.size();
  const int ox[] = {0, n - 7, 0}, oy[] = {0, 0, n - 7};
  for (int k = 0; k < 3; k++) for (int y = 0; y < 7; y++) for (int x = 0; x < 7; x++) {
    const bool dark = x == 0 || x == 6 || y == 0 || y == 6 || (x >= 2 && x <= 4 && y >= 2 && y <= 4);
    CHECK(q.module(ox[k] + x, oy[k] + y) == dark);
  }
  for (int i = 8; i < n - 8; i++) { CHECK(q.module(i, 6) == (i % 2 == 0)); CHECK(q.module(6, i) == (i % 2 == 0)); }
  CHECK(q.module(8, n - 8));
}
TEST(qr_draw, "when a symbol is drawn at x, it lights a 64x64 square there with the dark modules cut out") {
  QR q; q.make("Tenbyo"); Canvas c; q.draw(c, 64);
  CHECK(litIn(c, 0, 0, 64, Height) == 0); CHECK(c.get(64, 0) && c.get(127, 63));
  CHECK(litIn(c, 64, 0, 128, 64) < 64 * 64 && litIn(c, 64, 0, 128, 64) > 64 * 64 / 4);
  const int o = (64 - q.size() * 2) / 2; CHECK(!c.get(64 + o, o) && !c.get(64 + o + 1, o + 1));
}
TEST(wifi_open, "when the password is empty, the text describes an open network without a password field") {
  char w[54]; CHECK(wifiText(w, sizeof w, "cafe", "")); CHECK(!strcmp(w, "WIFI:T:nopass;S:cafe;;"));
  CHECK(wifiText(w, sizeof w, "cafe", nullptr)); CHECK(!strcmp(w, "WIFI:T:nopass;S:cafe;;"));
}
TEST(wifi_escape, "when the name has special characters, each is escaped with a backslash") {
  char w[80]; CHECK(wifiText(w, sizeof w, "a,b:c\"d\\e", "x")); CHECK(!strcmp(w, "WIFI:T:WPA;S:a\\,b\\:c\\\"d\\\\e;P:x;;"));
}
TEST(wifi_exact_fit, "when the text fills the buffer exactly, it is accepted and nothing is written past it, and one byte less is refused without writing past it") {
  const int need = (int)strlen("WIFI:T:WPA;S:ab;P:cd;;") + 1;
  char w[54]; memset(w, 0x7F, sizeof w);
  CHECK(wifiText(w, need, "ab", "cd")); CHECK(!strcmp(w, "WIFI:T:WPA;S:ab;P:cd;;"));
  for (int i = need; i < (int)sizeof w; i++) CHECK(w[i] == 0x7F);
  memset(w, 0x7F, sizeof w); CHECK(!wifiText(w, need - 1, "ab", "cd"));
  for (int i = need - 1; i < (int)sizeof w; i++) CHECK(w[i] == 0x7F);
}
TEST(qr_refused_keeps_symbol, "when a text is too long, it is refused and the symbol made before is still there") {
  QR q; CHECK(q.make("Tenbyo")); const int n = q.size(); bool before[25][25];
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) before[y][x] = q.module(x, y);
  CHECK(!q.make("123456789012345678901234567890123456789012345678901234")); CHECK(q.size() == n);
  for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) CHECK(q.module(x, y) == before[y][x]);
}
bool sameClip(const Canvas::Clip& a, const Canvas::Clip& b) { return a.x0 == b.x0 && a.y0 == b.y0 && a.x1 == b.x1 && a.y1 == b.y1; }
template <class F> void staysInClip(F draw) {
  Canvas c; c.clip(20, 10, 30, 30);
  const Canvas::Clip before = c.getClip();
  draw(c);
  CHECK(lit(c) > 0); CHECK(lit(c) == litIn(c, 20, 10, 50, 40)); CHECK(sameClip(c.getClip(), before));
  c.rect(0, 0, Width, Height); CHECK(lit(c) == 30 * 30);
}
TEST(clip_header, "when a header is drawn inside a clip, nothing is lit outside it and the clip is the same afterwards") {
  staysInClip([](Canvas& c) { header(c, "A long title here", "ok", Icon::Clock); });
  staysInClip([](Canvas& c) { header(c, "A long title here", Status("ok", 50, 3)); });
}
TEST(clip_list, "when a list is drawn inside a clip, nothing is lit outside it and the clip is the same afterwards") {
  const Item it[] = {{"First row", Icon::Gear, "v"}, {"Second row"}, {"Third row"}, {"Fourth row"}, {"Fifth row"}, {"Sixth row"}};
  List l; staysInClip([&](Canvas& c) { l.draw(c, it, 6, 16); });
  List few; staysInClip([&](Canvas& c) { few.draw(c, it, 2, 16); });
}
TEST(clip_message, "when a message is drawn inside a clip, nothing is lit outside it and the clip is the same afterwards") {
  Message m; staysInClip([&](Canvas& c) { m.draw(c, "one two three four five six seven eight nine ten eleven twelve", 16); });
}
TEST(clip_text_entry, "when a text editor is drawn inside a clip, nothing is lit outside it and the clip is the same afterwards") {
  char b[16] = "abc"; TextEntry e; e.begin(b, sizeof b);
  staysInClip([&](Canvas& c) { e.draw(c, 16); });
}
TEST(clip_set_outside, "when a clip reaching past the panel is set, drawing stays inside the panel and the clip is cut to it") {
  Canvas c; c.setClip({-10, -10, 500, 500}); c.px(300, 200); c.px(-3, -3); CHECK(lit(c) == 0);
  c.px(5, 5); CHECK(c.get(5, 5));
  const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 0 && k.y0 == 0 && k.x1 == Width && k.y1 == Height);
}
TEST(clip_huge, "when a clip has a huge width or height, it is cut to the panel without overflowing") {
  Canvas c; c.clip(100, 40, 0x7FFFFFFF, 0x7FFFFFFF); c.clipInside(110, 50, 0x7FFFFFFF, 0x7FFFFFFF);
  c.rect(0, 0, Width, Height); CHECK(lit(c) == (Width - 110) * (Height - 50));
}
TEST(frame_empty, "when a frame has no width or height, nothing is lit") {
  Canvas c; c.frame(10, 10, 0, 5); c.frame(10, 10, 5, 0); c.frame(10, 10, -4, 5); c.frame(10, 10, 5, -4); CHECK(lit(c) == 0);
}
TEST(wifi_no_room, "when the buffer has no room even for the terminator, nothing is written and it is refused") {
  char w[1] = {'x'}; CHECK(!wifiText(w, 0, "a", "b")); CHECK(w[0] == 'x'); CHECK(!wifiText(w, -3, "a", "b")); CHECK(w[0] == 'x');
  CHECK(!wifiText(w, 1, "a", "b")); CHECK(w[0] == 0);
}
TEST(append_bounded, "when the text does not fit before the limit, it is cut and still terminated without writing past the limit") {
  char t[8]; char* e = append(format(12, 0, t), "degrees Celsius", t + sizeof t);
  CHECK(!strcmp(t, "12degre") && e == t + 7);
  char u[8]; append(format(12, 0, u), "\xE2\x84\x83\xE2\x84\x83", u + sizeof u); CHECK(!strcmp(u, "12\xE2\x84\x83"));
  char v[4] = "abc"; CHECK(append(v + 3, "zz", v + 3) == v + 3 && !strcmp(v, "abc"));
  char w[4] = "ab"; CHECK(append(w + 2, nullptr, w + 4) == w + 2 && !strcmp(w, "ab"));
}
TEST(profile_long_unit, "when the unit is longer than the label buffer, the profile is drawn without writing past it") {
  Knot k[] = {{0, 0, nullptr}, {10, 50, "Heat"}, {20, 10, "Cool"}}; Canvas c;
  profile(c, k, 3, 5, "degrees Celsius (set point value)"); CHECK(lit(c) > 0);
}
TEST(wrap_small_kana, "when a small kana would start a line, the previous character moves down with it") {
  static const char* const small[] = {"ぁ", "ぃ", "ぅ", "ぇ", "ぉ", "ァ", "ィ", "ゥ", "ェ", "ォ"};
  for (const char* k : small) {
    char text[64] = "漢漢漢漢漢漢漢漢"; strcat(text, k); strcat(text, "漢漢");
    for (int w = 20; w <= 100; w += 3) {
      const char* n = text;
      for (const char* p = text; *p; p = n) { wrapLine(p, w, &n); if (p != text) CHECK(strncmp(p, k, 3) != 0); if (n <= p) break; }
    }
  }
}
Keys keys(int step, int value, bool ok, bool back) { Keys k; k.step = step; k.value = value; k.ok = ok; k.back = back; return k; }
// One key event for a Form that is being edited: the frame that sees it, then a quiet one.
void tap(Shell& s, int step, int value, bool ok, bool back) { s.keys.step = step; s.keys.value = value; s.keys.ok = ok; s.keys.back = back; s.frame(16); s.keys.swallow(); s.frame(16); }

TEST(entry_date, "when a date is edited, each field wraps inside its own range, OK moves on, and the last OK finishes") {
  Field d[] = {{2026, 2000, 2099, 4}, {12, 1, 12, 2}, {25, 1, 31, 2}}; FieldEntry e; e.begin(d, 3, "--");
  e.update(keys(0, 1, 0, 0)); CHECK(d[0].v == 2027); e.update(keys(0, -27, 0, 0)); CHECK(d[0].v == 2000);
  e.update(keys(0, -1, 0, 0)); CHECK(d[0].v == 2099); e.update(keys(0, 1, 0, 0)); CHECK(d[0].v == 2000); e.update(keys(0, 100, 0, 0)); CHECK(d[0].v == 2000);
  CHECK(e.update(keys(0, 0, 1, 0)) == Entry::Editing && e.current() == 1);
  e.update(keys(0, 1, 0, 0)); CHECK(d[1].v == 1); e.update(keys(0, -1, 0, 0)); CHECK(d[1].v == 12);
  CHECK(e.update(keys(0, 0, 1, 0)) == Entry::Editing && e.current() == 2); CHECK(d[2].v == 25);
  CHECK(e.update(keys(0, 0, 1, 0)) == Entry::Done); CHECK(d[0].v == 2000 && d[1].v == 12 && d[2].v == 25);
}
TEST(entry_clamped, "when a field starts outside its range, it is brought to the nearest end of the range") {
  Field d[] = {{5000, 2000, 2099, 4}, {0, 1, 12, 2}}; FieldEntry e; e.begin(d, 2, "-"); CHECK(d[0].v == 2099 && d[1].v == 1);
}
TEST(entry_ip, "when an address is edited, four fields of 0 to 255 are edited in turn and Back goes to the previous field until the first") {
  Field a[] = {{192, 0, 255, 3}, {168, 0, 255, 3}, {0, 0, 255, 3}, {1, 0, 255, 3}}; FieldEntry e; e.begin(a, 4, "...");
  e.update(keys(0, 64, 0, 0)); CHECK(a[0].v == 0); e.update(keys(0, -1, 0, 0)); CHECK(a[0].v == 255);
  for (int i = 1; i < 4; i++) { CHECK(e.update(keys(0, 0, 1, 0)) == Entry::Editing); CHECK(e.current() == i); }
  CHECK(e.update(keys(0, 0, 0, 1)) == Entry::Editing && e.current() == 2);
  CHECK(e.update(keys(0, 0, 1, 0)) == Entry::Editing && e.current() == 3); CHECK(e.update(keys(0, 0, 1, 0)) == Entry::Done);
  CHECK(a[1].v == 168 && a[3].v == 1);
  e.begin(a, 4, "..."); CHECK(e.update(keys(0, 0, 0, 1)) == Entry::Cancelled);
}
TEST(entry_pin, "when a PIN is edited, every digit wraps from 9 to 0 and the digits already set are not shown, but the one being edited is") {
  auto show = [](int first, int rest, bool secret) {
    Field p[] = {{(int16_t)first, 0, 9, 1}, {(int16_t)rest, 0, 9, 1}, {(int16_t)rest, 0, 9, 1}, {(int16_t)rest, 0, 9, 1}};
    FieldEntry e; e.begin(p, 4, "", secret); Canvas c; e.draw(c, 16); return c;
  };
  Field w[] = {{9, 0, 9, 1}}; FieldEntry e; e.begin(w, 1, ""); e.update(keys(0, 1, 0, 0)); CHECK(w[0].v == 0); e.update(keys(0, -1, 0, 0)); CHECK(w[0].v == 9);
  const Canvas a = show(1, 2, true), b = show(1, 7, true), c = show(2, 2, true);
  CHECK(!memcmp(a.buf, b.buf, sizeof a.buf)); CHECK(memcmp(a.buf, c.buf, sizeof a.buf));
  const Canvas p = show(1, 2, false), q = show(1, 7, false); CHECK(memcmp(p.buf, q.buf, sizeof p.buf));
}
TEST(entry_kana_delete, "when a kana is deleted, all three bytes of it go and nothing is left behind, on an empty text too") {
  static const TextEntry::Set ja[] = {{"kana", "あいう"}}; char b[16] = ""; TextEntry e; e.sets(ja, 1); e.begin(b, sizeof b);
  e.update(keys(0, 0, 1, 0)); e.update(keys(1, 0, 1, 0)); CHECK(!strcmp(b, "あい"));
  e.update(keys(-3, 0, 1, 0)); CHECK(!strcmp(b, "あ")); e.update(keys(0, 0, 1, 0)); CHECK(!strcmp(b, "")); e.update(keys(0, 0, 1, 0)); CHECK(!strcmp(b, ""));
  strcpy(b, "aあ"); e.begin(b, sizeof b); e.update(keys(-2, 0, 1, 0)); CHECK(!strcmp(b, "a"));
}
TEST(entry_kana_full, "when a kana would not leave room for the terminator, it is not added at all, never as a part of a character") {
  static const TextEntry::Set ja[] = {{"kana", "あいう"}}; char b[6] = ""; TextEntry e; e.sets(ja, 1); e.begin(b, sizeof b);
  e.update(keys(0, 0, 1, 0)); e.update(keys(0, 0, 1, 0)); e.update(keys(0, 0, 1, 0)); CHECK(!strcmp(b, "あ"));
}
TEST(entry_time_back, "when Back is pressed in the minutes of a time, the hours are edited again, and the time is saved only when OK has finished it") {
  Blank root; int t = 61; const Setting rows[] = {Setting::time("t", Icon::None, &t)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16);
  tap(s, 0, 0, 1, 0); tap(s, 0, 1, 0, 0); tap(s, 0, 0, 1, 0); tap(s, 0, 1, 0, 0);       // 02:02 in the editor
  tap(s, 0, 0, 0, 1); CHECK(t == 61);                                                  // back to the hours, still editing
  tap(s, 0, 0, 1, 0); tap(s, 0, 0, 1, 0); CHECK(t == 122);                             // OK, OK saves what was typed
  tap(s, 0, 0, 1, 0); tap(s, 0, 1, 0, 0); tap(s, 0, 0, 0, 1); CHECK(t == 122 && s.depth() == 1);   // Back in the hours drops the edit, not the form
  tap(s, 0, 0, 0, 1); CHECK(s.depth() == 0);
}
TEST(entry_text_back, "when Back is pressed while text is typed, what was typed is dropped, the old text stays and the form stays open") {
  Blank root; char x[6] = "ab"; const Setting rows[] = {Setting::text("x", Icon::None, x, sizeof x)};
  Form f("t", rows, 1); Shell s(root); s.push(f); s.frame(16);
  tap(s, 0, 0, 1, 0); tap(s, 0, 0, 1, 0); tap(s, 0, 0, 0, 1); CHECK(!strcmp(x, "ab") && s.depth() == 1);
  tap(s, 0, 0, 1, 0); tap(s, 0, 0, 1, 0); tap(s, -3, 0, 0, 0); tap(s, 0, 0, 1, 0); CHECK(!strcmp(x, "aba") && s.depth() == 1);   // typed again, then "finish"
}
TEST(no_value, "when a value was never measured, numbers, times, ages, readouts, the screensaver and tiles write -- instead of a number") {
  char t[14]; char* e = format(NoValue, 1, t); CHECK(!strcmp(t, "--") && e == t + 2);
  format(INT32_MIN + 1, 0, t); CHECK(!strcmp(t, "-2147483647"));
  formatAge(NoValue, t); CHECK(!strcmp(t, "--")); formatTime(NoValue, t); CHECK(!strcmp(t, "--"));
  Canvas a, b; readout(a, 0, 20, NoValue, nullptr); b.text(0, 20, "--", font::numL); CHECK(!memcmp(a.buf, b.buf, sizeof a.buf));
  Canvas d, e2; drift(d, 0, NoValue, nullptr); e2.text(0, 0, "--", font::numM); CHECK(!memcmp(d.buf, e2.buf, sizeof d.buf));
  const Reading r{Icon::None, nullptr, NoValue, nullptr}; Canvas f, g; tiles(f, &r, 1); g.textR(Width - 2, HeadH + 23, "--", font::numM); CHECK(!memcmp(f.buf, g.buf, sizeof f.buf));
}
TEST(age_units, "when the age of a value is written, it uses the largest whole unit and never goes below zero") {
  const struct { int32_t s; const char* want; } k[] = {{-5, "0s"}, {0, "0s"}, {59, "59s"}, {60, "1m"}, {3599, "59m"}, {3600, "1h"}, {86399, "23h"}, {86400, "1d"}, {INT32_MAX, "24855d"}};
  for (const auto& i : k) { char t[14]; char* e = formatAge(i.s, t); CHECK(!strcmp(t, i.want) && *e == 0); }
}

TEST(trend_gap, "when a measurement is missing in a trend, the line breaks there instead of bridging the gap or falling to zero") {
  int32_t v[21]; for (int i = 0; i < 21; i++) v[i] = 100 + i;
  Canvas whole; trend(whole, 0, 20, 128, 40, v, 21);
  for (int i = 8; i < 13; i++) v[i] = NoValue;
  Canvas gap; trend(gap, 0, 20, 128, 40, v, 21);
  int columns = 0;
  for (int x = 30; x < 120; x++) { CHECK(litIn(whole, x, 20, x + 1, 60) > 0); columns += litIn(gap, x, 20, x + 1, 60) == 0; }
  CHECK(columns > 20 && columns < 40);
  for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) CHECK(!gap.get(x, y) || whole.get(x, y));
}
TEST(trend_lone, "when one measurement stands alone between two gaps, it is still visible as a dot") {
  const int32_t v[] = {10, 20, NoValue, 15, NoValue, 10, 20};
  int32_t w[7]; memcpy(w, v, sizeof w); w[3] = NoValue;
  Canvas a, b; trend(a, 0, 16, 128, 48, v, 7); trend(b, 0, 16, 128, 48, w, 7); CHECK(lit(a) == lit(b) + 1);
}
TEST(trend_latest, "when the newest measurement is missing, no end mark claims an older one to be current") {
  int32_t v[] = {10, 20, 10, 20}; Canvas a, b; trend(a, 0, 16, 128, 48, v, 4);
  v[3] = NoValue; trend(b, 0, 16, 128, 48, v, 4);
  const auto marks = [](const Canvas& c) { int k = 0; for (int y = 16; y + 3 <= 64; y++) for (int x = 0; x + 3 <= 128; x++) k += litIn(c, x, y, x + 3, y + 3) == 9; return k; };
  CHECK(marks(a) == 1); CHECK(marks(b) == 0);
}
TEST(trend_limit, "when a limit lies between the lowest and the highest value it is drawn, and otherwise the trend looks as if there were none") {
  const int32_t v[] = {100, 200, 100}; Canvas none, in, above, below;
  trend(none, 0, 16, 128, 48, v, 3); trend(in, 0, 16, 128, 48, v, 3, 0, 150); trend(above, 0, 16, 128, 48, v, 3, 0, 201); trend(below, 0, 16, 128, 48, v, 3, 0, 99);
  CHECK(lit(in) > lit(none) + 20);
  CHECK(!memcmp(above.buf, none.buf, sizeof none.buf) && !memcmp(below.buf, none.buf, sizeof none.buf));
}
TEST(trend_extremes, "when a trend is empty, all missing, flat, tiny or spans the whole range of a value, it stays inside its box") {
  int32_t none[] = {NoValue, NoValue}, flat[] = {5, 5, 5}, wide[] = {INT32_MIN + 1, INT32_MAX, 0};
  const struct { const int32_t* v; int n; } k[] = {{none, 0}, {none, 2}, {flat, 1}, {flat, 3}, {wide, 3}};
  for (const auto& i : k) for (int w : {0, 1, 20, 60, 100}) for (int h : {0, 1, 9, 30}) {
    Canvas a; trend(a, 10, 20, w, h, i.v, i.n, 0, 5);
    CHECK(lit(a) == litIn(a, 10, 20, 10 + w, 20 + h));
  }
}

TEST(tiles_states, "when a reading is stale its icon becomes a clock, when it is out of range its tile stands out, and the other tiles stay the same") {
  Reading r[] = {{Icon::Temp, "Temp", 236, "C", 1}, {Icon::Drop, "Hum", 48, "%"}};
  for (const Theme* th : {&theme::link, &theme::band, &theme::quiet}) {
    setTheme(*th);
    Canvas ok, stale, alert;
    r[0].state = Reading::State::Ok; tiles(ok, r, 2);
    r[0].state = Reading::State::Stale; tiles(stale, r, 2);
    r[0].state = Reading::State::Alert; tiles(alert, r, 2);
    Canvas clock; clock.icon(2, HeadH + 6, Icon::Clock);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) CHECK(stale.get(2 + x, HeadH + 6 + y) == clock.get(2 + x, HeadH + 6 + y));
    CHECK(lit(alert) > lit(ok) + 100);
    for (int y = 0; y < Height; y++) for (int x = 64; x < Width; x++) CHECK(ok.get(x, y) == stale.get(x, y) && ok.get(x, y) == alert.get(x, y));
  }
  setTheme(theme::link);
}
TEST(tiles_value_first, "when a label is too long for its tile, it is cut and the value stays whole") {
  Reading a[] = {{Icon::Temp, "", 1013, "hPa"}, {Icon::Temp, "", 1013, "hPa"}, {Icon::Temp, "", -1234, "hPa", 1}}, b[3];
  for (int i = 0; i < 3; i++) { b[i] = a[i]; b[i].label = "A label that is far too long for the panel"; }
  Canvas x, y; tiles(x, a, 3); tiles(y, b, 3);
  for (int r = 0; r < 3; r++) {
    const int top = HeadH + r * 16; int from = 12;
    while (litIn(x, from, top, from + 1, top + 16) == 0) from++;
    int changed = 0; for (int j = top; j < top + 16; j++) for (int i = from; i < Width; i++) changed += x.get(i, j) != y.get(i, j);
    CHECK(from > 40 && changed == 0 && litIn(y, 12, top, from, top + 16) > 0);
  }
}
TEST(tiles_wide, "when a number is too wide for its tile, no digit is cut: two tiles go one above the other, and the longest numbers get smaller") {
  const Reading fits[] = {{Icon::None, nullptr, 236, "C", 1}, {Icon::None, nullptr, 1013, "hPa"}};
  Canvas side; tiles(side, fits, 2); CHECK(litIn(side, 0, 16, 63, 64) > 0 && litIn(side, 65, 16, 128, 64) > 0 && litIn(side, 0, 16, 128, 36) == 0);
  for (int32_t v : {10132, -12345, INT32_MAX, INT32_MIN + 1}) for (int n = 1; n <= 3; n++) {
    const Reading r[] = {{Icon::None, nullptr, v, "hPa", 1}, {Icon::None, nullptr, v, "hPa", 1}, {Icon::None, nullptr, v, "hPa", 1}};
    char t[14]; format(v, 1, t); Canvas c, digits, medium, unit; tiles(c, r, n); digits.text(0, 0, t); medium.text(0, 0, t, font::numM); unit.text(0, 0, "hPa");
    const int drawn = lit(c) - n * lit(unit);
    CHECK(drawn == n * lit(medium) || drawn == 4 * n * lit(digits) || drawn == n * lit(digits));
  }
}
TEST(tiles_count, "when more readings are given than fit, the first three are drawn, and with none nothing is") {
  const Reading r[] = {{Icon::Temp, "a", 1, nullptr}, {Icon::Temp, nullptr, 2, "C"}, {Icon::Temp, "c", NoValue, "C"}, {Icon::Temp, "d", 4, "C"}};
  Canvas a, b, none; tiles(a, r, 4); tiles(b, r, 3); tiles(none, r, 0);
  CHECK(!memcmp(a.buf, b.buf, sizeof a.buf)); CHECK(lit(none) == 0);
}

TEST(progress_full, "when work is almost done, 100% is not claimed until it is complete, and values outside 0 to 1 are held at the ends") {
  auto shot = [](float v) { Canvas c; progress(c, "Copy", v); return c; };
  const Canvas full = shot(1), almost = shot(.999f), over = shot(7), zero = shot(0), under = shot(-3);
  CHECK(memcmp(full.buf, almost.buf, sizeof full.buf)); CHECK(!memcmp(full.buf, over.buf, sizeof full.buf)); CHECK(!memcmp(zero.buf, under.buf, sizeof zero.buf));
  Canvas t; t.textR(Width - 2, HeadH + 5, "99%");
  for (int y = HeadH; y < 34; y++) for (int x = 100; x < Width; x++) CHECK(almost.get(x, y) == t.get(x, y));
}
TEST(checklist_window, "when there are more steps than rows, the current one is always on screen, and after the last step all are ticked") {
  const char* s[] = {"a", "b", "c", "d", "e", "f", "g"};
  auto marks = [](const Canvas& c, Icon i) {
    int n = 0;
    for (int r = 0; r < 4; r++) {
      const int top = HeadH + r * RowH + 2; Canvas k; k.icon(2, top, i); bool same = true;
      for (int y = top; y < top + 8; y++) for (int x = 2; x < 10; x++) same &= c.get(x, y) == k.get(x, y);
      n += same;
    }
    return n;
  };
  for (int i = 0; i < 7; i++) { Canvas a, b; checklist(a, s, 7, i, 0); checklist(b, s, 7, i, 360); CHECK(memcmp(a.buf, b.buf, sizeof a.buf)); }
  Canvas done; checklist(done, s, 7, 7, 0); CHECK(marks(done, Icon::Check) == 4);
  Canvas start; checklist(start, s, 7, 0, 0); CHECK(marks(start, Icon::Check) == 0);
  setTheme(theme::quiet); Canvas bad; checklist(bad, s, 7, 3, 0, true); CHECK(marks(bad, Icon::Cross) == 1 && marks(bad, Icon::Check) == 2); setTheme(theme::link);
  Canvas none; checklist(none, s, 0, 0, 0); CHECK(lit(none) == 0);
  Canvas before, lowest, highest; checklist(before, s, 7, -1, 0); checklist(lowest, s, 7, INT32_MIN, 0); checklist(highest, s, 7, INT32_MAX, 0);
  CHECK(marks(before, Icon::Check) == 0 && !memcmp(before.buf, lowest.buf, sizeof before.buf) && !memcmp(done.buf, highest.buf, sizeof done.buf));
}
TEST(spinner_shape, "when the spinner turns, it stays inside 8x8, keeps the same number of dots, and covers a ring that is the same from every side") {
  Canvas turn, first; spinner(first, 0, 0, 0); const int dots = lit(first); int changes = 0;
  for (int ms = -720; ms < 1440; ms += 12) {
    Canvas a, b; spinner(a, 0, 0, ms); spinner(b, 0, 0, ms + 36);
    CHECK(lit(a) == dots && litIn(a, 0, 0, 8, 8) == dots); changes += ms >= 0 && memcmp(a.buf, b.buf, sizeof a.buf);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) if (a.get(x, y)) turn.px(x, y);
  }
  CHECK(changes == 120);
  for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) CHECK(turn.get(x, y) == turn.get(7 - x, y) && turn.get(x, y) == turn.get(y, x));
}
TEST(odd_times, "when a time is negative, enormous, infinite or not a number, everything that moves by itself is still drawn, and the spinner keeps its shape") {
  Canvas usual; spinner(usual, 0, 0, 0); const Icon stops[] = {Icon::Chip, Icon::Wifi};
  for (float ms : {-1.0f, -5000.0f, 1e10f, 1e30f, -1e30f, INFINITY, -INFINITY, NAN}) {
    Canvas s, b, m, a, r; spinner(s, 0, 0, ms); CHECK(lit(s) == lit(usual) && litIn(s, 0, 0, 8, 8) == lit(s));
    busy(b, "Busy", ms); marquee(m, 0, 0, 30, "a label that does not fit", ms); alarm(a, Icon::Warn, "Hot", nullptr, ms); route(r, 20, stops, 2, ms);
    CHECK(lit(b) > 0 && lit(m) > 0 && lit(a) > 0 && lit(r) > 0);
  }
}
TEST(header_busy, "when work is going on, the header shows a turning spinner in all three themes, and no leader dots are left around it") {
  const Theme* all[] = {&theme::link, &theme::band, &theme::quiet};
  for (const Theme* t : all) {
    setTheme(*t); const bool band = t == &theme::band; const int x0 = band ? 118 : 120; Status s, idle; s.busy = 100;
    Canvas a, ring, still, plain; header(a, "Sync", s); spinner(ring, x0, 3, 100);
    for (int y = 3; y < 11; y++) for (int x = x0 - 3; x < x0 + 8; x++) CHECK(a.get(x, y) == (ring.get(x, y) != band));
    header(still, "Sync", idle); header(plain, "Sync"); CHECK(!memcmp(still.buf, plain.buf, sizeof still.buf));
  }
  setTheme(theme::link);
}
TEST(route_cut, "when a connection is cut, traffic moves only up to the cut, a cross marks it, and nothing moves beyond it") {
  const Icon stops[] = {Icon::Chip, Icon::Home, Icon::Cloud};
  auto moves = [&](int cut, int x0, int x1) {
    Canvas a, b; route(a, 20, stops, 3, 0, cut); route(b, 20, stops, 3, 600, cut); int n = 0;
    for (int y = 0; y < Height; y++) for (int x = x0; x < x1; x++) n += a.get(x, y) != b.get(x, y);
    return n > 0;
  };
  CHECK(moves(-1, 0, 64) && moves(-1, 64, 128));
  CHECK(moves(1, 0, 64) && !moves(1, 64, 128));
  CHECK(!moves(0, 0, 128));
  auto crossed = [&](int cut, int x0, int x1) {
    Canvas a; route(a, 20, stops, 3, 0, cut);
    for (int x = x0; x + 8 <= x1; x++) { Canvas k; k.icon(x, 24, Icon::Cross); bool same = true; for (int j = 16; j < 40; j++) for (int i = x; i < x + 8; i++) same &= a.get(i, j) == k.get(i, j); if (same) return true; }
    return false;
  };
  CHECK(!crossed(-1, 18, 110) && crossed(0, 18, 55) && !crossed(0, 73, 110) && crossed(1, 73, 110) && !crossed(1, 18, 55));
  Canvas a; route(a, 20, stops, 1, 0); CHECK(lit(a) == 0);
}
TEST(code_size, "when a code fits it is drawn at twice the size, and when it is too long for that it is drawn whole at the normal size") {
  Canvas a, one; code(a, "A7K2 M9PX"); one.text(0, 0, "A7K2 M9PX"); CHECK(lit(a) == 4 * lit(one));
  Canvas b, two; code(b, "A7K2M9PXQ3TW44Z"); two.text(0, 0, "A7K2M9PXQ3TW44Z"); CHECK(lit(b) == lit(two));
}
TEST(code_time, "when a code has a time limit the time left is shown down to zero, and without one nothing is") {
  Canvas none, zero, some; code(none, "1234"); code(zero, "1234", nullptr, 0); code(some, "1234", nullptr, 75);
  CHECK(litIn(none, 0, 53, Width, Height) == 0);
  Canvas t; t.textC(64, 53, "01:15");
  for (int y = 53; y < Height; y++) for (int x = 0; x < Width; x++) CHECK(some.get(x, y) == t.get(x, y));
  CHECK(litIn(zero, 0, 53, Width, Height) > 0);
}
TEST(new_parts_clip, "when the caller has set a clip, tiles, trend, progress, checklist, route and code draw only inside it and leave it as it was") {
  const Reading r[] = {{Icon::Temp, "Temp", 236, "C", 1, Reading::State::Alert}, {Icon::Drop, "Hum", 48, "%"}, {Icon::Drop, "x", 4, "%"}};
  const int32_t v[] = {1, 5, 2}; const char* s[] = {"a very long step that has to scroll by", "b"}; const Icon stops[] = {Icon::Chip, Icon::Cloud};
  for (int id = 0; id < 7; id++) {
    Canvas c; c.clip(40, 25, 30, 20);
    if (id < 2) tiles(c, r, id + 2); else if (id == 2) trend(c, 0, 16, 128, 48, v, 3); else if (id == 3) progress(c, "Copy", 1, "detail");
    else if (id == 4) checklist(c, s, 2, 0, 0, true); else if (id == 5) route(c, 25, stops, 2, 0); else code(c, "1234 5678", "hint", 5);
    CHECK(lit(c) == litIn(c, 40, 25, 70, 45)); const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 40 && k.y0 == 25 && k.x1 == 70 && k.y1 == 45);
  }
}
TEST(check_marks, "when a list has check marks, each row shows whether it is on, also on the selected row, and no row changes another") {
  const Theme* all[] = {&theme::link, &theme::band, &theme::quiet};
  for (const Theme* t : all) {
    setTheme(*t);
    auto draw = [](Canvas& c, bool a, bool b) { const Item m[] = {Item("Temp").check(a), Item("Hum").check(b)}; List l; l.draw(c, m, 2, 16); };
    Canvas none, first, second; draw(none, false, false); draw(first, true, false); draw(second, false, true);
    auto differ = [](const Canvas& a, const Canvas& b, int y0, int y1) { int n = 0; for (int y = y0; y < y1; y++) for (int x = 0; x < Width; x++) n += a.get(x, y) != b.get(x, y); return n; };
    CHECK(differ(none, first, 16, 28) >= 15 && differ(none, first, 28, 64) == 0);
    CHECK(differ(none, second, 28, 40) >= 15 && differ(none, second, 16, 28) == 0);
    CHECK(litIn(second, 0, 28, Width, 40) > litIn(none, 0, 28, Width, 40));
  }
  setTheme(theme::link);
}
TEST(list_signal, "when a list row has a signal strength, its bars are at the right edge, also on the selected row, and no other row changes") {
  const Theme* all[] = {&theme::link, &theme::band, &theme::quiet};
  for (const Theme* t : all) {
    setTheme(*t);
    for (int sel = 0; sel < 2; sel++) for (int lv = 0; lv <= 4; lv++) {
      const Item with[] = {Item("Cafe").signal(lv), Item("Home")}, without[] = {Item("Cafe"), Item("Home")};
      Canvas a, b, want; List l, m; l.sel = m.sel = sel; l.draw(a, with, 2, 16); m.draw(b, without, 2, 16); signal(want, 107, 18, lv);
      for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) CHECK((a.get(x, y) != b.get(x, y)) == want.get(x, y));
    }
  }
  setTheme(theme::link);
}
TEST(list_signal_beside, "when a row with a signal strength also has a value, a switch or a mark, that moves left and both are drawn whole") {
  static const bool on = true;
  Item items[] = {Item("A", Icon::None, "12"), Item("B", Icon::None, &on), Item("C").locked(), Item("D")};   // D takes the selection
  Canvas alone; List l; l.sel = 3; l.draw(alone, items, 4, 16);
  for (int i = 0; i < 3; i++) items[i].signal(3);
  Canvas both; List m; m.sel = 3; m.draw(both, items, 4, 16);
  Canvas bars; for (int i = 0; i < 3; i++) signal(bars, 107, 18 + i * RowH, 3);
  for (int y = HeadH; y < HeadH + 3 * RowH - 2; y++) {
    for (int x = 107; x < 116; x++) CHECK(both.get(x, y) == bars.get(x, y));
    for (int x = 80; x < 107; x++) CHECK(both.get(x, y) == (x + 11 < 116 && alone.get(x + 11, y)));
  }
}
TEST(list_signal_long, "when the label of a row with a signal strength is too long, it stops before the bars") {
  const Item with[] = {Item("MMMMMMMMMMMMMMMMMMMMMMMM").signal(4)};
  for (int sel = 0; sel < 2; sel++) {
    Canvas c; List l; l.sel = sel; const Item two[] = {with[0], Item("x")}; l.draw(c, two, 2, 16);
    Canvas bars; signal(bars, 107, 18, 4);
    for (int y = 18; y < 26; y++) for (int x = 105; x < 116; x++) CHECK(c.get(x, y) == (bars.get(x, y) != (sel == 0)));
  }
}
TEST(list_signal_range, "when a signal strength is below 0 no bars are drawn, and above 4 it shows as 4") {
  CHECK(Item("a").level == -1); CHECK(Item("a").signal(-70).level == -1); CHECK(Item("a").signal(200).level == 4); CHECK(Item("a").signal(0).level == 0);
}
TEST(dialog_lines, "when a question is one, two or three lines long, every line is drawn above the answers, and a longer one stops after three") {
  const char* a[] = {"No", "Yes"}; const char* q[] = {"", "One?", "One\nTwo?", "One\nTwo\nThree?", "One\nTwo\nThree?\nFour"};
  Canvas answers; choice(answers, Height - 14, a, 2, 0);
  for (int n = 0; n < 5; n++) {
    Canvas c; dialog(c, q[n], a, 2, 0); int rows = 0; bool in = false;
    for (int y = 0; y < Height - 14; y++) { const bool on = litIn(c, 0, y, Width, y + 1) > 0; rows += on && !in; in = on; }
    CHECK(litIn(c, 0, 0, Width, HeadH) == 0); CHECK(n ? rows >= 1 : rows == 0);
    for (int y = Height - 14; y < Height; y++) for (int x = 0; x < Width; x++) CHECK(c.get(x, y) == answers.get(x, y));
  }
  Canvas three, four; dialog(three, q[3], a, 2, 0); dialog(four, q[4], a, 2, 0); CHECK(!memcmp(three.buf, four.buf, sizeof three.buf));
  Canvas one, two; dialog(one, q[1], a, 2, 0); dialog(two, q[2], a, 2, 0); CHECK(lit(one) < lit(two) && lit(two) < lit(three));
}
TEST(countdown_steady, "when the seconds pass, the digits that stay the same do not move, although a 1 is narrower than the others") {
  Canvas a, b, d; countdown(a, 611); countdown(b, 612); countdown(d, 618);
  for (int y = HeadH; y < Height; y++) for (int x = 0; x < 82; x++) CHECK(a.get(x, y) == b.get(x, y) && b.get(x, y) == d.get(x, y));
  CHECK(memcmp(a.buf, b.buf, sizeof a.buf));
}
TEST(countdown_bar, "when a total is given, a bar shows what is left of it, held at both ends, and without a total there is none") {
  auto bar = [](int32_t sec, int32_t total) { Canvas c; countdown(c, sec, total); return litIn(c, 0, 54, Width, Height); };
  CHECK(bar(60, 0) == 0 && bar(60, -5) == 0);
  CHECK(bar(0, 100) > 0 && bar(0, 100) < bar(50, 100) && bar(50, 100) < bar(100, 100));
  CHECK(bar(100, 100) == bar(500, 100) && bar(0, 100) == bar(-30, 100));
}
TEST(countdown_paused, "when a countdown is paused, a mark appears beside digits that stay where they were, for minutes and for hours") {
  for (int32_t sec : {75, 3675, 36000, -5}) {
    Canvas run, held; countdown(run, sec, 7200); countdown(held, sec, 7200, true); int added = 0;
    for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) { CHECK(held.get(x, y) || !run.get(x, y)); added += held.get(x, y) && !run.get(x, y); }
    CHECK(added > 0);
  }
}
TEST(countdown_extremes, "when the time is missing, 100 hours below zero or as large as it can be, it is written whole inside the panel") {
  for (int decimals = 0, unit = 1; decimals <= 2; decimals++, unit *= 10) for (int32_t sec : {NoValue, -359999 * unit, -1, 0, 359999 * unit, INT32_MAX}) {
    Canvas c; countdown(c, sec, 60, false, BodyH, decimals); CHECK(litIn(c, 0, HeadH, Width, 50) > 0); CHECK(litIn(c, 0, HeadH, 1, 50) == 0 && litIn(c, Width - 1, HeadH, Width, 50) == 0);
  }
  Canvas none, dash; countdown(none, NoValue); countdown(dash, 0); CHECK(lit(none) > 0 && lit(none) < lit(dash));
}
TEST(countdown_softkeys, "when a countdown is given the rows above softkeys, the digits are whole, the bar is apart from them and the bottom row stays free") {
  for (int32_t sec : {1500, 3600, -5}) for (int paused = 0; paused < 2; paused++) {
    Canvas whole, alone, barred; countdown(whole, sec, 0, paused);
    countdown(alone, sec, 0, paused, BodyH - RowH); countdown(barred, sec, 7200, paused, BodyH - RowH);
    CHECK(lit(alone) == lit(whole) && litIn(alone, 0, Height - RowH, Width, Height) == 0);
    CHECK(litIn(barred, 0, 0, Width, 44) == lit(whole)); CHECK(litIn(barred, 0, 44, Width, 46) == 0);
    CHECK(litIn(barred, 0, 46, Width, 51) > 0); CHECK(litIn(barred, 0, 51, Width, Height) == 0);
  }
  auto bar = [](int32_t sec) { Canvas c; countdown(c, sec, 100, false, BodyH - RowH); return litIn(c, 0, 46, Width, 51); };
  CHECK(bar(0) > 0 && bar(0) < bar(50) && bar(50) < bar(100));
}
TEST(countdown_rows, "when a countdown is given any number of rows, it draws only in them and leaves the clip as it was") {
  for (int h = 0; h <= BodyH; h++) for (int32_t total : {0, 7200}) {
    Canvas c; countdown(c, 3675, total, true, h);
    CHECK(lit(c) == litIn(c, 0, HeadH, Width, HeadH + h)); CHECK((lit(c) > 0) == (h > 0));
    const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 0 && k.y0 == 0 && k.x1 == Width && k.y1 == Height);
  }
}
TEST(countdown_bar_room, "when there are too few rows for the digits and a bar, the bar is left out instead of being drawn over them, and more than the body counts as the body") {
  for (int h = 17; h <= BodyH; h++) {
    Canvas whole, barred; countdown(whole, 3675, 0, false, h >= 27 && h < 31 ? 26 : h); countdown(barred, 3675, 7200, false, h);
    if (h < 20) CHECK(!memcmp(whole.buf, barred.buf, sizeof whole.buf));
    else { const int bar = lit(barred) - lit(whole); countdown(barred, 3675, 3675, false, h); CHECK(bar > 0 && (lit(barred) - lit(whole)) % 112 == 0); }
  }
  Canvas body, over; countdown(body, 75, 100); countdown(over, 75, 100, false, Height);
  CHECK(!memcmp(body.buf, over.buf, sizeof body.buf));
}
TEST(countdown_decimals, "when decimals are given, that many digits follow the point, and a time just below zero keeps its sign") {
  const struct { int32_t v; uint8_t decimals; const char* text; } cases[] = {
    {5, 1, "00:00.5"}, {-5, 1, "-00:00.5"}, {2005, 1, "03:20.5"}, {2005, 2, "00:20.05"}, {-5, 2, "-00:00.05"}, {NoValue, 1, "--"}};
  for (const auto& k : cases) {
    Canvas c, want; countdown(c, k.v, 0, false, BodyH, k.decimals);
    const bool large = textWidth(k.text, font::numL) <= Width - 20;
    want.textC(64, large ? 26 : 31, k.text, large ? font::numL : font::numM);
    CHECK(!memcmp(c.buf, want.buf, sizeof c.buf));
  }
}
namespace {
Canvas levelAt(int v, int lo, int hi, const char* unit = nullptr, uint8_t dec = 0) {
  Canvas c; Toast t; t.level(Icon::Speaker, v, lo, hi, unit, dec); for (int i = 0; i < 60; i++) { c.clear(); t.draw(c, 16); } return c;
}
}
TEST(level_value, "when a value changes, its bar grows with it from the lowest to the highest, and the bar keeps its length while the digits change") {
  setTheme(theme::quiet);
  int before = -1; for (int v = 0; v <= 10; v++) { const int n = litIn(levelAt(v, 0, 10), 16, 52, 107, 59); CHECK(n > before); before = n; }
  CHECK(litIn(levelAt(10, 10, 20), 16, 52, 90, 59) == litIn(levelAt(0, 0, 10), 16, 52, 90, 59));
  const Canvas nine = levelAt(9, 0, 100), all = levelAt(100, 0, 100);
  for (int x = 14; x < 90; x++) CHECK(nine.get(x, 59) == all.get(x, 59));
  setTheme(theme::link);
}
TEST(level_ends, "when a value or its range is unusual, the panel still shows the number and nothing is drawn above the bottom 17 rows") {
  setTheme(theme::quiet);
  for (const Canvas& c : {levelAt(5, 5, 5), levelAt(-99, 0, 10), levelAt(99, 0, 10), levelAt(INT32_MAX, NoValue + 1, INT32_MAX), levelAt(235, 100, 300, " a very long unit that cannot fit", 1)})
    CHECK(litIn(c, 0, 0, Width, 47) == 0 && lit(c) > 300);
  setTheme(theme::link);
}
TEST(level_and_toast, "when a level follows a toast or a toast follows a level, only the newer one is shown, and it goes away by itself") {
  Toast t; Canvas both, only; t.show("Saved"); for (int i = 0; i < 60; i++) t.draw(both, 16);
  t.level(Icon::Sun, 3, 0, 10); both.clear(); t.draw(both, 16); only = levelAt(3, 0, 10);
  Toast u; u.level(Icon::Sun, 3, 0, 10); for (int i = 0; i < 60; i++) { only.clear(); u.draw(only, 16); }
  CHECK(!memcmp(both.buf, only.buf, sizeof both.buf));
  t.show("Saved"); both.clear(); t.draw(both, 16); Toast v; v.show("Saved"); for (int i = 0; i < 60; i++) { only.clear(); v.draw(only, 16); }
  CHECK(!memcmp(both.buf, only.buf, sizeof both.buf));
  t.level(Icon::Sun, 3, 0, 10); for (int i = 0; i < 400; i++) t.draw(both, 16);
  both.clear(); t.draw(both, 16); CHECK(lit(both) == 0);
}
namespace { int asked; void yes(Shell&) { asked++; } void again(Shell& s) { asked++; s.ask("B", "Really?", "No", "Yes", yes); } }
TEST(ask_no, "when a question is answered with OK straight away or with Back, nothing runs, the question closes and the screen below stays") {
  for (int back = 0; back < 2; back++) {
    asked = 0; Probe a, b; Shell s(a); s.push(b); s.ask("Wi-Fi", "Turn it off?", "No", "Yes", yes); CHECK(s.asking());
    const int before = b.inputs; idle(s, 1000); CHECK(s.asking() && b.inputs == before && lit(s.c) > 0);
    press(s, !back, back); CHECK(!s.asking() && asked == 0 && s.depth() == 1 && b.inputs == before);
  }
}
TEST(ask_yes, "when the second answer is chosen, the function runs once, and Back does not run it even while that answer is selected") {
  Probe p; Shell s(p); asked = 0;
  auto step = [&](int d) { s.keys.step = d; s.frame(16); s.keys.swallow(); };
  s.ask("Wi-Fi", "Turn it off?", "No", "Yes", yes); step(1); press(s, true, false); CHECK(asked == 1 && !s.asking());
  s.ask("Wi-Fi", "Turn it off?", "No", "Yes", yes); step(-1); press(s, false, true); CHECK(asked == 1 && !s.asking());
  s.ask("Wi-Fi", "Turn it off?", "No", "Yes", yes); step(1); step(1); press(s, true, false); CHECK(asked == 1 && !s.asking());
  s.ask("Wi-Fi", "Turn it off?", "No", "Yes", nullptr); step(1); press(s, true, false); CHECK(!s.asking());
  s.ask("A", "Sure?", "No", "Yes", again); step(1); press(s, true, false); CHECK(asked == 2 && s.asking());
  press(s, true, false); CHECK(asked == 2 && !s.asking());
}
TEST(ask_interrupted, "when an alert or the burn-in guard comes over a question, the press that ends it does not answer, and the question is still there") {
  Probe p; Shell s(p); s.dimMs = 1000; s.guardMs = 2000; asked = 0;
  s.ask("Wi-Fi", "Turn it off?", "No", "Yes", yes); s.alert("Hot"); press(s, true, false); CHECK(!s.alerting() && s.asking());
  idle(s, 2500); CHECK(s.power() == Power::Guard); press(s, true, false); CHECK(s.power() == Power::Active && s.asking() && asked == 0);
  idle(s, 500); press(s, true, false); CHECK(!s.asking() && asked == 0);
}
TEST(newer_parts_clip, "when the caller has set a clip, a dialog, a countdown and a level draw only inside it and leave it as it was") {
  const char* a[] = {"No", "Yes"};
  for (int id = 0; id < 3; id++) {
    Canvas c; c.clip(40, 25, 30, 30); Toast t;
    if (id == 0) dialog(c, "A question that is long enough to need three lines on this panel, no less", a, 2, 1); else if (id == 1) countdown(c, 3675, 7200, true);
    else { t.level(Icon::Sun, 5, 0, 10); for (int i = 0; i < 60; i++) t.draw(c, 16); }
    CHECK(lit(c) > 0 && lit(c) == litIn(c, 40, 25, 70, 55)); const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 40 && k.y0 == 25 && k.x1 == 70 && k.y1 == 55);
  }
}
TEST(pie_shares, "when a pie is drawn, the percentages add up to 100 and each slice covers its share of the circle") {
  setTheme(theme::link);
  const Amount thirds[] = {{"a", 1}, {"b", 1}, {"c", 1}}; Canvas c, want; pie(c, thirds, 3);
  want.textR(Width - 1, HeadH + 1, "34%"); want.textR(Width - 1, HeadH + RowH + 1, "33%"); want.textR(Width - 1, HeadH + 2 * RowH + 1, "33%");
  for (int y = HeadH; y < Height; y++) for (int x = 100; x < Width; x++) CHECK(c.get(x, y) == want.get(x, y));
  for (int share : {10, 25, 50, 75, 90}) {
    const Amount two[] = {{nullptr, share}, {nullptr, 0}, {nullptr, 0}, {nullptr, 100 - share}}; Canvas p; pie(p, two, 4);
    const int area = 47 * 47 * 355 / 113 / 4, solid = litIn(p, 0, HeadH, 47, Height);
    CHECK(solid > area * share / 100 - 60 && solid < area * share / 100 + 120);
  }
}
TEST(pie_quarter, "when the first slice is a quarter, it fills the upper right and leaves the other three quarters empty") {
  const Amount a[] = {{nullptr, 1}, {nullptr, 0}, {nullptr, 0}, {nullptr, 3}}; Canvas c; pie(c, a, 4);
  CHECK(litIn(c, 27, HeadH + 8, 35, HeadH + 20) == 8 * 12);
  CHECK(litIn(c, 27, HeadH + 28, 35, HeadH + 40) == 0 && litIn(c, 12, HeadH + 28, 20, HeadH + 40) == 0 && litIn(c, 12, HeadH + 8, 20, HeadH + 20) == 0);
}
TEST(pie_rest, "when there are more than four amounts, the fourth slice holds all the others and says how many they are") {
  const Amount many[] = {{"a", 40}, {"b", 30}, {"c", 10}, {"d", 5}, {"e", 5}, {"f", 10}}, folded[] = {{"a", 40}, {"b", 30}, {"c", 10}, {"+3", 20}};
  Canvas a, b; pie(a, many, 6); pie(b, folded, 4); CHECK(!memcmp(a.buf, b.buf, sizeof a.buf));
}
TEST(pie_nothing, "when the amounts are zero, negative or missing, they take no share, and with no share at all every row shows --") {
  const Amount some[] = {{"a", 3}, {"b", -5}, {"c", NoValue}, {"d", 1}}, zero[] = {{"a", 3}, {"b", 0}, {"c", 0}, {"d", 1}}, none[] = {{"a", 0}, {"b", NoValue}}, huge[] = {{"a", INT32_MAX}, {"b", INT32_MAX}, {"c", INT32_MAX}, {"d", INT32_MAX}};
  Canvas a, b, n, h, want; pie(a, some, 4); pie(b, zero, 4); CHECK(!memcmp(a.buf, b.buf, sizeof a.buf));
  pie(n, none, 2); want.textR(Width - 1, HeadH + 1, "--%"); for (int x = 100; x < Width; x++) for (int y = HeadH; y < HeadH + RowH; y++) CHECK(n.get(x, y) == want.get(x, y));
  pie(h, huge, 4, "all"); CHECK(litIn(h, 24, HeadH + 2, 40, HeadH + 10) > 60);
  Canvas e; pie(e, none, 0); CHECK(lit(e) == 0);
}
TEST(bars_peak, "when bars are given the largest value of each, a line as wide as the bar stands at that height, also above a bar that is not selected, and the rest is drawn as without it") {
  const uint8_t v[] = {0, 100, 200}, top[] = {255, 180, 210};
  for (int sel = -1; sel < 3; sel++) {
    Canvas plain, c, want; bars(plain, 1, 20, 126, 43, v, 3, sel); bars(c, 1, 20, 126, 43, v, 3, sel, top);
    bars(want, 1, 20, 126, 43, v, 3, sel);
    for (int i = 0; i < 3; i++) want.rect(1 + i * 127 / 3, 62 - top[i] * 42 / 255, (i + 1) * 127 / 3 - i * 127 / 3 - 1, 1);
    CHECK(!memcmp(c.buf, want.buf, sizeof c.buf)); CHECK(memcmp(c.buf, plain.buf, sizeof c.buf));
  }
}
TEST(bars_peak_not_above, "when the largest value of a bar is the same as the bar, below it, or too close to show, nothing is added") {
  const uint8_t v[] = {0, 100, 200, 100}, top[] = {0, 100, 50, 101};
  for (int sel = -1; sel < 4; sel++) {
    Canvas plain, c; bars(plain, 1, 20, 126, 43, v, 4, sel); bars(c, 1, 20, 126, 43, v, 4, sel, top);
    CHECK(!memcmp(c.buf, plain.buf, sizeof c.buf));
  }
}
TEST(hbars_length, "when amounts are listed as bars, the largest fills the room, half of it is half as long, and one too small to show still leaves a mark") {
  const Amount a[] = {{"ab", 1000}, {"cd", 500}, {"ef", 1}, {"gh", 0}}; Canvas c; hbars(c, a, 4);
  int n[4]; for (int i = 0; i < 4; i++) n[i] = litIn(c, 14, HeadH + i * RowH + 5, 108, HeadH + i * RowH + 6);
  CHECK(n[0] > 70 && n[1] >= n[0] / 2 - 1 && n[1] <= n[0] / 2 + 1 && n[2] == n[3] + 1);
}
TEST(hbars_values, "when a label is long or a value is negative, missing or the largest there is, the value is written whole") {
  const Amount a[] = {{"A label that is far too long", INT32_MAX}, {"b", -40}, {"c", NoValue}, {nullptr, 7}, {"never drawn", 9}}; Canvas c, want, four; hbars(c, a, 5, 1);
  char t[14]; for (int i = 0; i < 4; i++) {
    format(a[i].value, 1, t); want.textR(Width - 1, HeadH + i * RowH + 1, t); const int left = Width - 1 - textWidth(t);
    for (int y = HeadH + i * RowH; y < HeadH + (i + 1) * RowH; y++) for (int x = left; x < Width; x++) CHECK(c.get(x, y) == want.get(x, y));
  }
  hbars(four, a, 4, 1); CHECK(!memcmp(c.buf, four.buf, sizeof c.buf));
}
TEST(quartiles, "when quartiles are taken from measurements in any order, they are the lowest, the three quarter points and the highest, and missing ones do not count") {
  const auto is = [](const Quartiles& q, int32_t a, int32_t b, int32_t c, int32_t d, int32_t e) { return q.lo == a && q.q1 == b && q.mid == c && q.q3 == d && q.hi == e; };
  const int32_t five[] = {30, 10, 50, 20, 40}, gaps[] = {NoValue, 30, 10, NoValue, 50, 20, 40}, four[] = {40, 0, 20, 10}, same[] = {7, 7, 7}, one[] = {NoValue, -3}, none[] = {NoValue}, wide[] = {INT32_MAX, INT32_MIN + 1};
  CHECK(is(Quartiles::of("", five, 5), 10, 20, 30, 40, 50) && is(Quartiles::of("", gaps, 7), 10, 20, 30, 40, 50));
  CHECK(is(Quartiles::of("", four, 4), 0, 8, 15, 25, 40)); CHECK(is(Quartiles::of("", same, 3), 7, 7, 7, 7, 7)); CHECK(is(Quartiles::of("", one, 2), -3, -3, -3, -3, -3));
  CHECK(is(Quartiles::of("", none, 1), NoValue, NoValue, NoValue, NoValue, NoValue) && is(Quartiles::of("", none, 0), NoValue, NoValue, NoValue, NoValue, NoValue));
  const Quartiles w = Quartiles::of("", wide, 2); CHECK(w.lo == INT32_MIN + 1 && w.hi == INT32_MAX && w.q1 < w.mid && w.mid < w.q3);
}
TEST(charts_missing, "when one day was not measured, its place stays empty and its label and the other days stay as they were") {
  const Quartiles q[] = {{"a", 1, 2, 3, 4, 5}, {"b", 2, 3, 4, 5, 5}, {"c", 1, 2, 3, 4, 5}}; Quartiles qm[] = {q[0], {"b", NoValue, NoValue, NoValue, NoValue, NoValue}, q[2]};
  const Range r[] = {{"a", 1, 5}, {"b", 2, 4}, {"c", 1, 5}}; Range rm[] = {r[0], {"b", NoValue, NoValue}, r[2]};
  for (int id = 0; id < 2; id++) {
    Canvas a, b; if (id) { ranges(a, 0, 16, 128, 48, r, 3); ranges(b, 0, 16, 128, 48, rm, 3); } else { boxes(a, 0, 16, 128, 48, q, 3); boxes(b, 0, 16, 128, 48, qm, 3); }
    CHECK(litIn(a, 52, 16, 86, 52) > 0 && litIn(b, 52, 16, 86, 52) == 0);
    for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) if (x < 52 || x >= 86 || y >= 53) CHECK(a.get(x, y) == b.get(x, y));
  }
}
TEST(ranges_selected, "when one range is selected, only that one is solid, and with none selected all are") {
  const Range r[] = {{nullptr, 0, 10}, {nullptr, 0, 10}, {nullptr, 0, 10}}; Canvas all, one, off;
  ranges(all, 0, 16, 128, 48, r, 3); ranges(one, 0, 16, 128, 48, r, 3, 0, 1); ranges(off, 0, 16, 128, 48, r, 3, 0, 9);
  int solid = 0; for (int x = 10; x < Width; x++) solid += litIn(one, x, 20, x + 1, 60) == 40; CHECK(solid == 9 + 4);
  CHECK(lit(all) > lit(one) && lit(one) > lit(off));
}
TEST(compare_lines, "when two series are compared, both share one scale, the second is broken into dashes and each ends in its own mark") {
  const int32_t hi[] = {100, 100, 100}, lo[] = {0, 0, 0}; Canvas c, swapped; compare(c, 0, 16, 128, 48, hi, lo, 3); compare(swapped, 0, 16, 128, 48, lo, hi, 3);
  const int top = litIn(c, 30, 17, 120, 18), bottom = litIn(c, 30, 62, 120, 63);
  CHECK(top == 90 && bottom >= 43 && bottom <= 47); CHECK(litIn(swapped, 30, 17, 120, 18) == bottom && litIn(swapped, 30, 62, 120, 63) == 90);
  Canvas named, bare; compare(named, 0, 16, 128, 48, hi, lo, 3, 0, "In", "Out"); compare(bare, 0, 28, 128, 36, hi, lo, 3);
  CHECK(litIn(named, 0, 16, 64, 27) > 10 && litIn(named, 64, 16, 128, 27) > 5); for (int y = 28; y < Height; y++) for (int x = 0; x < Width; x++) CHECK(named.get(x, y) == bare.get(x, y));
}
TEST(scatter_pairs, "when points are plotted, a pair with a missing half is left out and does not stretch the scale") {
  const int32_t x[] = {0, 10, 5, NoValue}, y[] = {0, 10, NoValue, 900}; Canvas a, b; scatter(a, 0, 16, 128, 48, x, y, 4); scatter(b, 0, 16, 128, 48, x, y, 2);
  CHECK(!memcmp(a.buf, b.buf, sizeof a.buf)); CHECK(a.get(126, 17) && a.get(125, 18));
}
TEST(heatmap_levels, "when a cell is higher, it is lit more, from a single dot at 0 to solid at 255") {
  const uint8_t v[] = {0, 64, 128, 191, 255}; Canvas c; heatmap(c, 0, 16, 49, 9, v, 5, 1);
  int before = 0; for (int i = 0; i < 5; i++) { const int n = litIn(c, i * 10, 16, i * 10 + 9, 25); CHECK(n > before); before = n; }
  CHECK(litIn(c, 0, 16, 9, 25) == 1 && litIn(c, 40, 16, 49, 25) == 81);
}
TEST(dial_needle, "when the value goes from 0 to 1, the needle turns from left to right through the top, and a value outside or not a number stays on the dial") {
  const auto at = [](float v) { Canvas c; dial(c, 64, 60, 40, v); return c; };
  const auto same = [](const Canvas& a, const Canvas& b) { return !memcmp(a.buf, b.buf, sizeof a.buf); };
  CHECK(at(0).get(40, 60) && at(.5f).get(64, 35) && at(1).get(88, 60) && !at(0).get(88, 60) && !at(1).get(64, 35));
  CHECK(at(.25f).get(48, 44) && at(.75f).get(80, 44));
  CHECK(same(at(-3), at(0)) && same(at(9), at(1)) && !at(NAN).get(40, 60) && lit(at(NAN)) < lit(at(0)));
  Canvas zone, all; dial(zone, 64, 60, 40, 0, .75f, 1); dial(all, 64, 60, 40, 0, 0, 1);
  CHECK(litIn(zone, 64, 16, 80, 30) == litIn(at(0), 64, 16, 80, 30) && litIn(zone, 98, 40, 106, 61) > litIn(at(0), 98, 40, 106, 61) + 40 && lit(all) > lit(zone));
}
TEST(boxes_shape, "when a box plot is drawn, the box spans the two quarter points with a line at the median, and the whiskers end at the lowest and the highest value") {
  const Quartiles q[] = {{nullptr, 0, 25, 50, 75, 100}}; Canvas c; boxes(c, 0, 10, 128, 43, q, 1);
  const struct { int y, lit; } rows[] = {{10, 0}, {11, 7}, {16, 1}, {21, 13}, {26, 2}, {31, 13}, {36, 2}, {41, 13}, {46, 1}, {51, 7}, {52, 0}};
  for (const auto& r : rows) CHECK(litIn(c, 40, r.y, 110, r.y + 1) == r.lit);
}
TEST(ranges_ends, "when a range is drawn, its bar reaches from the lowest to the highest value, also when they are given the other way round") {
  const Range r[] = {{nullptr, 25, 75}, {nullptr, 0, 100}}, turned[] = {{nullptr, 75, 25}, {nullptr, 0, 100}}; Canvas c, d; ranges(c, 0, 10, 128, 43, r, 2); ranges(d, 0, 10, 128, 43, turned, 2);
  CHECK(litIn(c, 30, 20, 70, 21) == 0 && litIn(c, 30, 21, 70, 42) == 9 * 21 && litIn(c, 30, 42, 70, 43) == 0); CHECK(!memcmp(c.buf, d.buf, sizeof c.buf));
}
TEST(charts_half_missing, "when one end of a range is missing or quartiles are out of order, that one is left out and does not stretch the scale") {
  const Range r[] = {{"a", 1, 5}, {"b", NoValue, 1000}}, rm[] = {{"a", 1, 5}, {"b", NoValue, NoValue}}; const Quartiles q[] = {{"a", 1, 2, 3, 4, 5}, {"b", 0, 800, 500, 200, 1000}}, qm[] = {{"a", 1, 2, 3, 4, 5}, {"b", NoValue, NoValue, NoValue, NoValue, NoValue}};
  Canvas a, b, e, f; ranges(a, 0, 16, 128, 48, r, 2); ranges(b, 0, 16, 128, 48, rm, 2); boxes(e, 0, 16, 128, 48, q, 2); boxes(f, 0, 16, 128, 48, qm, 2);
  CHECK(!memcmp(a.buf, b.buf, sizeof a.buf) && !memcmp(e.buf, f.buf, sizeof e.buf));
}
TEST(pie_patterns, "when a pie has four slices, each has its own pattern, and the mark beside each name shows the same one") {
  const Amount a[] = {{nullptr, 1}, {nullptr, 1}, {nullptr, 1}, {nullptr, 1}}; Canvas c; pie(c, a, 4);
  const int slice[] = {litIn(c, 27, HeadH + 8, 35, HeadH + 20), litIn(c, 27, HeadH + 28, 35, HeadH + 40), litIn(c, 12, HeadH + 28, 20, HeadH + 40), litIn(c, 12, HeadH + 8, 20, HeadH + 20)}, want[] = {96, 48, 24, 0};
  for (int i = 0; i < 4; i++) { CHECK(slice[i] == want[i]); const int mark = litIn(c, 52, HeadH + i * RowH + 3, 58, HeadH + i * RowH + 9); CHECK(mark >= want[i] * 36 / 96 - 1 && mark <= want[i] * 36 / 96 + 1); }
}
TEST(pie_center, "when the text for the middle of a ring does not fit, it is left out instead of running over the slices") {
  const Amount a[] = {{nullptr, 1}}; Canvas wide, blank, fits; pie(wide, a, 1, "8.4kWh"); pie(blank, a, 1, ""); pie(fits, a, 1, "100%");
  CHECK(!memcmp(wide.buf, blank.buf, sizeof wide.buf) && lit(fits) > lit(blank) + 20);
}
TEST(charts_words, "when a chart has numbers at its scale or names at its bars, they are written whole, and those without room are left out") {
  const auto has = [](const Canvas& c, const char* s, int x, int y, const Font& f) { Canvas w; w.text(x, y, s, f); bool ok = true; for (int j = y; j < y + f.height; j++) for (int i = x; i < x + textWidth(s, f) - 1; i++) ok = ok && c.get(i, j) == w.get(i, j); return ok; };
  const int32_t vx[] = {200, 700}, vy[] = {100, 900}; Canvas s, t, h, few, many; scatter(s, 0, 16, 128, 48, vx, vy, 2); trend(t, 0, 16, 128, 48, vy, 2);
  CHECK(has(s, "900", 0, 16, font::small) && has(s, "100", 0, 47, font::small) && has(s, "700", Width - textWidth("700", font::small), 56, font::small)); CHECK(has(t, "900", 0, 16, font::small) && has(t, "100", 0, 56, font::small));
  const Amount a[] = {{"Hall", 5}}; hbars(h, a, 1); CHECK(has(h, "Hall", 1, HeadH + 1, font::body));
  Range r[14], bare[14]; for (int i = 0; i < 14; i++) { r[i] = {"10", 0, i + 1}; bare[i] = {"", 0, i + 1}; } ranges(few, 0, 16, 100, 48, r, 14); ranges(many, 0, 16, 100, 48, bare, 14); CHECK(!memcmp(few.buf, many.buf, sizeof few.buf));
  const int32_t big[] = {100000, 200000}; Canvas n; trend(n, 0, 16, 18, 40, big, 2); compare(n, 30, 16, 18, 40, big, big, 2); scatter(n, 60, 16, 30, 40, big, big, 2); CHECK(lit(n) == 0);
}
TEST(heatmap_small, "when cells are as small as one or two pixels, the lowest and the highest value still look different, and with fewer pixels than cells nothing is drawn") {
  uint8_t low[168], high[168]; memset(low, 0, sizeof low); memset(high, 255, sizeof high);
  for (int step : {2, 3}) { Canvas a, b; heatmap(a, 0, 0, 24 * step - 1, 7 * step - 1, low, 24, 7); heatmap(b, 0, 0, 24 * step - 1, 7 * step - 1, high, 24, 7); CHECK(lit(a) == 0 && lit(b) == 168 * (step - 1) * (step - 1)); }
  Canvas none; heatmap(none, 0, 0, 23, 40, high, 24, 7); heatmap(none, 0, 0, 100, 6, high, 24, 7); CHECK(lit(none) == 0);
}
TEST(charts_extremes, "when a chart is empty, all missing, flat, tiny or spans the whole range of a value, it stays inside its box") {
  const int32_t none[] = {NoValue, NoValue}, flat[] = {5, 5, 5}, wide[] = {INT32_MIN + 1, INT32_MAX, 0};
  const struct { const int32_t* v; int n; } k[] = {{none, 0}, {none, 2}, {flat, 1}, {flat, 3}, {wide, 3}};
  const uint8_t cell[] = {0, 128, 255};
  for (const auto& i : k) for (int w : {0, 1, 20, 60, 100}) for (int h : {0, 1, 9, 30}) for (int id = 0; id < 6; id++) {
    Quartiles q[3]; Range r[3]; Canvas a;
    for (int j = 0; j < i.n; j++) { q[j] = Quartiles::of("name", i.v, i.n); r[j] = {"name", i.v[j], i.v[j]}; }
    if (i.v == wide) r[0] = {"name", wide[0], wide[1]};
    if (id == 0) boxes(a, 10, 20, w, h, q, i.n, 1); else if (id == 1) ranges(a, 10, 20, w, h, r, i.n, 1, 0); else if (id == 2) compare(a, 10, 20, w, h, i.v, i.v, i.n);
    else if (id == 3) compare(a, 10, 20, w, h, i.v, i.v, i.n, 1, "first", "second"); else if (id == 4) scatter(a, 10, 20, w, h, i.v, i.v, i.n); else heatmap(a, 10, 20, w, h, cell, i.n, 1);
    CHECK(lit(a) == litIn(a, 10, 20, 10 + w, 20 + h));
  }
  for (int r : {-5, 0, 1, 5, 9, 60, 100000}) { Canvas a; dial(a, 64, 40, r, .3f, .1f, .9f); CHECK((lit(a) > 0) == (r >= 8)); }
}
TEST(charts_clip, "when the caller has set a clip, every chart draws only inside it and leaves it as it was") {
  const Amount m[] = {{"a long name", 5}, {"b", 3}, {"c", 2}}; const Quartiles q[] = {{"a", 1, 2, 3, 4, 5}, {"b", 2, 3, 4, 5, 6}}; const Range r[] = {{"a", 1, 5}, {"b", 2, 4}};
  const int32_t v[] = {0, 6, 10}, w[] = {0, 3, 10}; const uint8_t cell[] = {255, 255, 255, 255};
  for (int id = 0; id < 8; id++) {
    Canvas c; c.clip(40, 25, 30, 20);
    if (id == 0) pie(c, m, 3, "10"); else if (id == 1) hbars(c, m, 3); else if (id == 2) boxes(c, 0, 16, 128, 48, q, 2); else if (id == 3) ranges(c, 0, 16, 128, 48, r, 2);
    else if (id == 4) compare(c, 0, 16, 128, 48, v, w, 3, 0, "a", "b"); else if (id == 5) scatter(c, 0, 16, 128, 48, w, v, 3); else if (id == 6) heatmap(c, 0, 16, 128, 48, cell, 2, 2); else dial(c, 64, 60, 40, .3f, 0, 1);
    CHECK(lit(c) > 0 && lit(c) == litIn(c, 40, 25, 70, 45)); const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 40 && k.y0 == 25 && k.x1 == 70 && k.y1 == 45);
  }
}

uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
uint32_t crc32of(const uint8_t* p, size_t n) { uint32_t c = 0xFFFFFFFFu; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
bool readPNG(const char* path, uint32_t* w, uint32_t* h, uint8_t* rows, size_t cap) {
  static uint8_t file[300000];
  FILE* f = fopen(path, "rb"); if (!f) return false;
  const size_t n = fread(file, 1, sizeof file, f); fclose(f);
  if (n < 8 || memcmp(file, "\x89PNG\r\n\x1a\n", 8)) return false;
  const char* order[] = {"IHDR", "IDAT", "IEND"};
  size_t at = 8, out = 0;
  for (int k = 0; k < 3; k++) {
    if (at + 12 > n) return false;
    const uint32_t len = be32(file + at); const uint8_t* body = file + at + 8;
    if (at + 12 + len > n || memcmp(file + at + 4, order[k], 4) || crc32of(file + at + 4, len + 4) != be32(body + len)) return false;
    if (k == 0) { *w = be32(body); *h = be32(body + 4); if (len != 13 || memcmp(body + 8, "\x01\x00\x00\x00\x00", 5)) return false; }
    if (k == 1) {
      if (len < 6 || body[0] != 0x78 || (body[0] * 256 + body[1]) % 31) return false;
      size_t i = 2; bool last = false;
      while (!last) {
        if (i + 5 > len - 4) return false;
        last = body[i] & 1;
        const uint16_t m = body[i + 1] | body[i + 2] << 8, inv = body[i + 3] | body[i + 4] << 8;
        if (body[i] > 1 || (uint16_t)~m != inv || i + 5 + m > len - 4 || out + m > cap) return false;
        memcpy(rows + out, body + i + 5, m); out += m; i += 5 + m;
      }
      uint32_t a = 1, b = 0; for (size_t j = 0; j < out; j++) { a = (a + rows[j]) % 65521; b = (b + a) % 65521; }
      if (i != len - 4 || be32(body + i) != (b << 16 | a)) return false;
    }
    at += 12 + len;
  }
  return at == n && out == (size_t)*h * (1 + *w / 8);
}
const char* tempFile(const char* name) {
  static char p[512]; const char* d = getenv("TMPDIR"); snprintf(p, sizeof p, "%s/%s", d && *d ? d : "/tmp", name); return p;
}
TEST(png_pixels, "when a canvas is saved as PNG at any scale, every lit pixel is a white square of that size and the rest is black") {
  Canvas c; c.px(0, 0); c.px(127, 0); c.px(0, 63); c.px(127, 63); c.text(20, 20, "Tenbyo"); c.line(3, 40, 90, 61);
  static uint8_t rows[300000];
  for (int scale : {1, 3, 4, 16}) {
    const char* p = tempFile("tenbyo-spec.png"); uint32_t w = 0, h = 0;
    CHECK(savePNG(c, p, scale)); CHECK(readPNG(p, &w, &h, rows, sizeof rows));
    CHECK(w == 128u * scale && h == 64u * scale);
    int wrong = 0;
    for (uint32_t y = 0; y < h; y++) {
      const uint8_t* row = rows + y * (1 + w / 8);
      wrong += row[0] != 0;
      for (uint32_t x = 0; x < w; x++) wrong += (row[1 + x / 8] >> (7 - x % 8) & 1) != c.get(x / scale, y / scale);
    }
    CHECK(wrong == 0); remove(p);
  }
}
TEST(png_default_scale, "when no scale is given, the PNG is four times the size of the panel") {
  Canvas c; const char* p = tempFile("tenbyo-spec.png"); uint32_t w = 0, h = 0; static uint8_t rows[20000];
  CHECK(savePNG(c, p)); CHECK(readPNG(p, &w, &h, rows, sizeof rows)); CHECK(w == 512 && h == 256); remove(p);
}
TEST(png_refused, "when the scale is out of range or the file cannot be written, savePNG returns false") {
  Canvas c; const char* p = tempFile("tenbyo-spec-none.png"); remove(p);
  CHECK(!savePNG(c, p, 0)); CHECK(!savePNG(c, p, -1)); CHECK(!savePNG(c, p, 17)); CHECK(!fopen(p, "rb"));
  CHECK(!savePNG(c, tempFile("tenbyo-no-such-folder/a.png")));
#ifdef __linux__
  CHECK(!savePNG(c, "/dev/full"));
#endif
}

std::string remoteSays;
void remoteWrite(const char* s) { remoteSays += s; }
std::string tell(Remote& r, const std::string& bytes, const Canvas& c = Canvas()) {
  remoteSays.clear(); for (unsigned char ch : bytes) r.feed(ch, c, remoteWrite); return remoteSays;
}
TEST(remote_shot, "when the PC asks for the screen, the reply is one line holding every byte of the canvas in hex") {
  Canvas c; c.px(0, 0); c.px(127, 63); c.text(20, 20, "Tenbyo");
  Remote r; const std::string got = tell(r, "tb shot\n", c);
  CHECK(got.size() == 8 + 2048 + 1); CHECK(got.compare(0, 8, "tb:shot ") == 0); CHECK(got.back() == '\n');
  int wrong = 0; for (int i = 0; i < 1024; i++) wrong += (int)strtol(got.substr(8 + 2 * i, 2).c_str(), nullptr, 16) != c.buf[i];
  CHECK(wrong == 0);
}
TEST(remote_key, "when the PC presses a button, it is held until a frame that much later than the first one, then released") {
  Remote r; CHECK(tell(r, "tb key down 40\n") == "tb:ok\n");
  int held = 0; for (int i = 0; i < 10; i++) { r.frame(16); held += r.down; CHECK(!r.up && !r.ok && !r.back); }
  CHECK(held == 4); CHECK(!r.down);
}
TEST(remote_each_key, "when each of the four buttons is named, only that one is held") {
  const char* names[] = {"up", "down", "ok", "back"};
  for (int k = 0; k < 4; k++) {
    Remote r; CHECK(tell(r, std::string("tb key ") + names[k] + " 1\n") == "tb:ok\n"); r.frame(16);
    const bool held[] = {r.up, r.down, r.ok, r.back};
    for (int i = 0; i < 4; i++) CHECK(held[i] == (i == k));
  }
}
TEST(remote_short_key, "when the press is shorter than a frame, the sketch still sees it and then sees it released") {
  Remote r; tell(r, "tb key ok 1\n"); r.frame(100); CHECK(r.ok); r.frame(100); CHECK(r.ok); r.frame(100); CHECK(!r.ok);
}
TEST(remote_long_press, "when OK is pressed for 500 ms, three buttons read Back and one button reads OK, and for 400 ms they read a tap") {
  for (int ms : {500, 400}) {
    Remote a, b; Keys three, one; int ok = 0, back = 0, select = 0, next = 0;
    const std::string line = "tb key ok " + std::to_string(ms) + "\n";
    tell(a, line); tell(b, line);
    for (int i = 0; i < 80; i++) {
      a.frame(16); three.buttons(false, false, a.ok, 16); ok += three.ok; back += three.back;
      b.frame(16); one.single(b.ok, 16); select += one.ok; next += one.step;
    }
    CHECK(ok == (ms < 500) && back == (ms == 500)); CHECK(select == (ms == 500) && next == (ms < 500));
  }
}
TEST(remote_double_tap, "when a second press is accepted as soon as the first is released, one button reads it as a double tap") {
  Remote r; Keys k; int back = 0, next = 0, sent = 0;
  for (int i = 0; i < 80; i++) {
    if (sent < 2 && tell(r, "tb key ok 100\n") == "tb:ok\n") sent++;
    r.frame(16); k.single(r.ok, 16); back += k.back; next += k.step;
  }
  CHECK(back == 1 && next == 0);
}
TEST(remote_busy, "when a second press arrives before the sketch has seen the release, the reply is busy so that two presses never merge") {
  Remote r; tell(r, "tb key ok 16\n");
  CHECK(tell(r, "tb key ok 16\n") == "tb:busy\n"); r.frame(16); r.frame(16); CHECK(r.ok);
  CHECK(tell(r, "tb turn 1\n") == "tb:busy\n"); r.frame(16); CHECK(!r.ok);
  CHECK(tell(r, "tb key ok 16\n") == "tb:ok\n");
}
TEST(remote_idle, "when the PC asks whether everything is released, the reply is busy until the sketch has seen the release") {
  Remote r; CHECK(tell(r, "tb idle\n") == "tb:ok\n");
  tell(r, "tb key ok 40\n");
  for (int i = 0; i < 4; i++) { r.frame(16); CHECK(r.ok); CHECK(tell(r, "tb idle\n") == "tb:busy\n"); }
  r.frame(16); CHECK(!r.ok); CHECK(tell(r, "tb idle\n") == "tb:ok\n");
}
TEST(remote_turn, "when the PC turns the encoder, the detents are reported in one frame only") {
  Remote r; CHECK(tell(r, "tb turn -2\n") == "tb:ok\n");
  r.frame(16); CHECK(r.turn == -2); CHECK(tell(r, "tb turn 1\n") == "tb:busy\n");
  r.frame(16); CHECK(r.turn == 0); CHECK(tell(r, "tb turn 100\n") == "tb:ok\n");
}
TEST(remote_refused, "when a request is malformed or out of range, the reply is an error and nothing is pressed") {
  Remote r;
  for (const char* bad : {"tb \n", "tb shot 1\n", "tb key\n", "tb key left 10\n", "tb key ok\n", "tb key ok 0\n", "tb key ok 10001\n",
                          "tb key ok -5\n", "tb key ok 10x\n", "tb key ok 99999999999999999999\n", "tb turn 0\n", "tb turn 101\n", "tb turn x\n"})
    CHECK(tell(r, bad) == "tb:err\n");
  r.frame(16); CHECK(!r.up && !r.down && !r.ok && !r.back && r.turn == 0);
}
TEST(remote_other_lines, "when the line is not for Tenbyo or too long, it is left alone and the next request still works") {
  Remote r;
  CHECK(tell(r, "reboot\n\r\ntbshot\n").empty());
  CHECK(tell(r, "tb shot" + std::string(100, ' ') + "\n").empty());
  CHECK(tell(r, "tb key ok 10\r\n") == "tb:ok\n");
}
TEST(remote_nothing_received, "when -1 is fed because nothing was received, the line being read is not changed") {
  Remote r; Canvas c; remoteSays.clear();
  for (const char* p = "tb key ok 10\n"; *p; p++) { r.feed(-1, c, remoteWrite); r.feed(*p, c, remoteWrite); }
  CHECK(remoteSays == "tb:ok\n");
}

bool sameDate(Date a, int y, int m, int d) { return a.year == y && a.month == m && a.day == d; }
int daysOf(int y, int m) { const int n[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; return m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0) ? 29 : n[m - 1]; }
struct Cell { int x, y; };
Cell cellOf(int col, int row, int weeks) { return {1 + col * 18, weeks > 5 ? 22 + row * 7 : 24 + row * 8}; }
int litCell(const Canvas& c, int col, int row, int weeks) { const Cell k = cellOf(col, row, weeks); return litIn(c, k.x, k.y + 1, k.x + 17, k.y + 7); }
int differ(const Canvas& a, const Canvas& b, int x0 = 0, int y0 = 0, int x1 = Width, int y1 = Height) { int n = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) n += a.get(x, y) != b.get(x, y); return n; }

TEST(add_days_ends, "when days are added to a date, it crosses the end of a month and of a year, and a negative count goes back") {
  CHECK(sameDate(addDays({2026, 12, 31}, 1), 2027, 1, 1)); CHECK(sameDate(addDays({2027, 1, 1}, -1), 2026, 12, 31));
  CHECK(sameDate(addDays({2026, 4, 30}, 1), 2026, 5, 1)); CHECK(sameDate(addDays({2026, 12, 27}, 7), 2027, 1, 3));
  CHECK(sameDate(addDays({2026, 1, 1}, 365), 2027, 1, 1)); CHECK(sameDate(addDays({2024, 1, 1}, 366), 2025, 1, 1));
  CHECK(sameDate(addDays({2026, 6, 15}, 0), 2026, 6, 15)); CHECK(sameDate(addDays({1970, 1, 1}, -1), 1969, 12, 31));
}
TEST(add_days_leap, "when February ends, the next day is the 29th only in a leap year: every fourth year, but 1900 and 2100 not, and 2000 yes") {
  CHECK(sameDate(addDays({2024, 2, 28}, 1), 2024, 2, 29)); CHECK(sameDate(addDays({2024, 2, 29}, 1), 2024, 3, 1));
  CHECK(sameDate(addDays({2026, 2, 28}, 1), 2026, 3, 1)); CHECK(sameDate(addDays({2000, 2, 28}, 1), 2000, 2, 29));
  CHECK(sameDate(addDays({1900, 2, 28}, 1), 1900, 3, 1)); CHECK(sameDate(addDays({2100, 2, 28}, 1), 2100, 3, 1));
  CHECK(sameDate(addDays({2024, 3, 1}, -1), 2024, 2, 29)); CHECK(sameDate(addDays({2025, 3, 1}, -1), 2025, 2, 28));
}
TEST(add_days_walk, "when a date is moved one day at a time through 400 years, every day of every month comes once and in order, and one jump of the same length ends on the same day") {
  Date d = {2000, 1, 1}; int32_t steps = 0; bool inOrder = true;
  for (int y = 2000; y < 2400; y++) for (int m = 1; m <= 12; m++) for (int k = 1; k <= daysOf(y, m); k++) { inOrder = inOrder && sameDate(d, y, m, k); d = addDays(d, 1); steps++; }
  CHECK(inOrder); CHECK(steps == 146097); CHECK(sameDate(d, 2400, 1, 1));
  CHECK(sameDate(addDays({2000, 1, 1}, 146097), 2400, 1, 1)); CHECK(sameDate(addDays({2400, 1, 1}, -146097), 2000, 1, 1));
}
const Row kFacts[] = {{"Version", "1.4.0"}, {"Built", "2026-12-27"}, {"MAC", "A4:CF:12:9B:00:7E"}, {"Last boot", "Power on"},
                      {"Free heap", "182KB"}, {"Flash", "4MB"}, {"Uptime", "3d 4h"}};
struct FactsAsked { int log[16]; int n; char value[24]; };
FactsAsked facts;
Row factAt(int i, const void*) {
  if (facts.n < 16) facts.log[facts.n++] = i;
  strcpy(facts.value, kFacts[i].value);
  return Row(kFacts[i].label, facts.value);
}
struct FactsPage : Screen {
  InfoList list;
  void enter(Shell&) override { list.reset(); }
  void input(Shell& s) override { list.move(s.keys.step, 7); Screen::input(s); }
  void draw(Shell& s) override { header(s.c, "Device"); list.draw(s.c, factAt, nullptr, 7, s.dt); }
};
struct Home : Screen { void draw(Shell&) override {} };
bool shows(const Canvas& c, int first, int count) {
  Canvas want;
  for (int i = 0; i < 4 && first + i < count; i++) row(want, i, kFacts[first + i].label, kFacts[first + i].value);
  if (count <= 4) { for (int y = HeadH; y < Height; y++) for (int x = 0; x < Width; x++) if (c.get(x, y) != want.get(x, y)) return false; return true; }
  InfoList l; l.top = first; Canvas same; l.draw(same, kFacts, count, 16);
  for (int y = HeadH; y < Height; y++) for (int x = 0; x < Width; x++) if (c.get(x, y) != same.get(x, y)) return false;
  return true;
}
template <class Next, class Back> void readToTheEndAndBack(Next next, Back back) {
  Home home; FactsPage page; Shell sh(home); sh.push(page);
  auto settle = [&] { for (int i = 0; i < 60; i++) { facts.n = 0; next(sh, false); } };
  settle(); CHECK(page.list.top == 0 && facts.n == 4 && facts.log[0] == 0 && facts.log[3] == 3);
  for (int want = 1; want <= 3; want++) { next(sh, true); settle(); CHECK(page.list.top == want); CHECK(shows(sh.c, want, 7)); }
  settle(); CHECK(facts.n == 4 && facts.log[0] == 3 && facts.log[3] == 6);
  next(sh, true); settle(); CHECK(page.list.top == 0); CHECK(shows(sh.c, 0, 7));
  back(sh); CHECK(sh.depth() == 0);
}
void hold(Shell& sh, void (*poll)(Keys&, bool), bool on, int ms) { for (int t = 0; t < ms; t += 16) { poll(sh.keys, on); sh.frame(16); } }
TEST(info_list_buttons, "when seven rows are read with up, down and OK, Down reaches the last row, one more returns to the first, Up goes the other way and holding OK leaves the page") {
  auto down = [](Keys& k, bool on) { k.buttons(false, on, false, 16); };
  readToTheEndAndBack([&](Shell& sh, bool press) { hold(sh, down, press, press ? 48 : 16); if (press) hold(sh, down, false, 48); },
                      [](Shell& sh) { hold(sh, [](Keys& k, bool on) { k.buttons(false, false, on, 16); }, true, 600); });
  Home home; FactsPage page; Shell sh(home); sh.push(page);
  sh.keys.buttons(true, false, false, 16); sh.frame(16); CHECK(page.list.top == 3);
}
TEST(info_list_encoder, "when seven rows are read with a rotary encoder, turning reaches the last row, one more detent returns to the first and holding the switch leaves the page") {
  auto turn = [](Keys& k, bool on) { k.encoder(on ? 1 : 0, false, 16); };
  readToTheEndAndBack([&](Shell& sh, bool press) { hold(sh, turn, press, 16); },
                      [](Shell& sh) { hold(sh, [](Keys& k, bool on) { k.encoder(0, on, 16); }, true, 600); });
}
TEST(info_list_single, "when seven rows are read with one button, taps reach the last row, one more tap returns to the first and a double tap leaves the page") {
  auto button = [](Keys& k, bool on) { k.single(on, 16); };
  readToTheEndAndBack([&](Shell& sh, bool press) { hold(sh, button, press, press ? 80 : 16); if (press) hold(sh, button, false, 400); },
                      [&](Shell& sh) { hold(sh, button, true, 80); hold(sh, button, false, 80); hold(sh, button, true, 80); hold(sh, button, false, 80); });
}
TEST(info_list_short, "when there are four rows or fewer, they are drawn as row() draws them, with no rail, and nothing scrolls") {
  for (int n = 1; n <= 4; n++) { InfoList l; l.move(1, n); CHECK(l.top == 0); l.move(-1, n); CHECK(l.top == 0);
    Canvas c; l.draw(c, kFacts, n, 16); CHECK(shows(c, 0, n)); }
}
TEST(info_list_gap, "when there are more than four rows, a rail stands at the right and three blank columns keep it apart from every value, also while scrolling and with a value wider than the panel") {
  Row long_[6]; for (Row& r : long_) r = Row("Name", "0123456789012345678901234567890123456789");
  InfoList l;
  for (int step = 0; step < 6; step++) {
    for (int f = 0; f < 8; f++) { Canvas c; l.draw(c, long_, 6, 16); CHECK(litIn(c, 122, HeadH, 125, Height) == 0); CHECK(litIn(c, 125, HeadH, Width, Height) > 0); }
    l.move(1, 6);
  }
}
TEST(info_list_thumb, "when the list is at its first or last row, the thumb of the rail stands at the top or the bottom") {
  InfoList a; Canvas first; a.draw(first, kFacts, 7, 16);
  CHECK(first.get(125, HeadH) && !first.get(125, Height - 1));
  InfoList b; b.top = 3; Canvas last; b.draw(last, kFacts, 7, 16);
  CHECK(!last.get(125, HeadH) && last.get(125, Height - 1));
}
TEST(info_list_wrap, "when the list is moved past either end, or several steps at once, it wraps around like List") {
  InfoList l; l.move(-1, 7); CHECK(l.top == 3); l.move(1, 7); CHECK(l.top == 0); l.move(6, 7); CHECK(l.top == 2);
  l.move(-7, 7); CHECK(l.top == 3); l.reset(); CHECK(l.top == 0); l.move(1, 0); CHECK(l.top == 0); l.move(1, 5); CHECK(l.top == 1);
}
TEST(info_list_shrinks, "when rows are taken away while the list is scrolled, it stays within what is left, and with no rows nothing is drawn") {
  InfoList l; l.top = 3; Canvas c; l.draw(c, kFacts, 5, 16); CHECK(l.top == 1);
  for (int i = 0; i < 60; i++) { c.clear(); l.draw(c, kFacts, 5, 16); }
  CHECK(shows(c, 1, 5));
  c.clear(); l.draw(c, kFacts, 2, 16); CHECK(l.top == 0);
  Canvas none; l.draw(none, kFacts, 0, 16); CHECK(lit(none) == 0);
}
TEST(info_list_clip, "when the caller has set a clip, the list draws only inside it and under the header, and leaves it as it was") {
  Canvas c; c.clip(0, 0, 64, 40); InfoList l; l.draw(c, kFacts, 7, 16);
  CHECK(litIn(c, 64, 0, Width, Height) == 0 && litIn(c, 0, 40, Width, Height) == 0 && litIn(c, 0, 0, Width, HeadH) == 0);
  const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 0 && k.y0 == 0 && k.x1 == 64 && k.y1 == 40);
}
const Row kLong[] = {{"Name", "Sensor"}, {"MAC", "A4:CF:12:9B:00:7E"}, {"RSSI", "-60dBm"}, {"Company", "Example Semiconductor Industries"}};
TEST(info_list_wrap_below, "when wrap is set and a value does not fit beside its name, the name stands alone and the value follows on the lines below, right-aligned and whole") {
  InfoList l; l.wrap = true; const Row one[] = {{"Company", "Example Semiconductor Industries"}};
  Canvas c, want; l.draw(c, one, 1, 16);
  want.text(1, HeadH + 1, "Company");
  int line = 1;
  for (const char *p = one[0].value, *n; *p; p = n, line++) { const char* e = wrapLine(p, Width - 2, &n); char t[64]{}; memcpy(t, p, e - p); want.textR(Width - 1, HeadH + line * RowH + 1, t); }
  CHECK(line == 3); CHECK(!memcmp(c.buf, want.buf, sizeof c.buf));
}
TEST(info_list_wrap_fits, "when wrap is set and every value fits beside its name, the list is drawn as without it, also with a rail") {
  for (int n : {3, 7}) { InfoList a, b; b.wrap = true; Canvas plain, c; a.draw(plain, kFacts, n, 16); b.draw(c, kFacts, n, 16); CHECK(!memcmp(c.buf, plain.buf, sizeof c.buf)); }
}
TEST(info_list_wrap_lines, "when wrapped rows take more than four lines, one line moves at a time until the last line is at the bottom, the next step returns to the top, and the rail stays clear of the values") {
  InfoList l; l.wrap = true; Canvas seen[8]; int steps = 0;
  l.draw(seen[0], kLong, 4, 16); CHECK(litIn(seen[0], 125, HeadH, Width, Height) > 0);
  do { l.move(1, 4); steps++; for (int f = 0; f < 60; f++) { seen[steps].clear(); l.draw(seen[steps], kLong, 4, 16); CHECK(litIn(seen[steps], 122, HeadH, 125, Height) == 0); } } while (l.top && steps < 7);
  CHECK(steps == 3); CHECK(!memcmp(seen[steps].buf, seen[0].buf, sizeof seen[0].buf));
  l.move(-1, 4); CHECK(l.top == 2);
  Canvas last; for (int f = 0; f < 60; f++) { last.clear(); l.draw(last, kLong, 4, 16); }
  Canvas want; want.textR(122, Height - RowH + 1, "Industries");
  for (int y = Height - RowH; y < Height; y++) for (int x = 40; x < 125; x++) CHECK(last.get(x, y) == want.get(x, y));
}
TEST(info_list_wrap_newline, "when wrap is set and a value has a line break, it is written on the lines below its name") {
  InfoList l; l.wrap = true; const Row one[] = {{"IP", "10.0.0.2\nfe80::1"}};
  Canvas c, want; l.draw(c, one, 1, 16);
  want.text(1, HeadH + 1, "IP"); want.textR(Width - 1, HeadH + RowH + 1, "10.0.0.2"); want.textR(Width - 1, HeadH + 2 * RowH + 1, "fe80::1");
  CHECK(!memcmp(c.buf, want.buf, sizeof c.buf));
}
TEST(info_list_wrap_padded, "when wrap is set and a value is padded with spaces at the end, its text is still on the panel, right-aligned") {
  InfoList l; l.wrap = true; const Row one[] = {{"Model", "WD10EZEX                            "}};
  Canvas c, want; l.draw(c, one, 1, 16);
  want.text(1, HeadH + 1, "Model"); want.textR(Width - 1, HeadH + RowH + 1, "WD10EZEX");
  CHECK(!memcmp(c.buf, want.buf, sizeof c.buf));
}
TEST(info_list_wrap_shrinks, "when rows are taken away or wrap is turned off while the list is scrolled, it stays within what is left") {
  InfoList l; l.wrap = true; Canvas c; l.top = 9; l.draw(c, kLong, 4, 16); CHECK(l.top == 2);
  l.wrap = false; l.draw(c, kLong, 4, 16); CHECK(l.top == 0); l.move(1, 4); CHECK(l.top == 0);
  l.wrap = true; l.draw(c, kLong, 0, 16); l.move(1, 0); CHECK(l.top == 0);
}
const Row kSections[] = {Row("Sensor").heading(), {"Temp", "21C"}, {"Battery", ""}, Row("Device").heading(), {"Name", "Tag"}, {"MAC", "A4:CF:12"}};
int litRows(const Canvas& c, int i, int x0, int x1) { return litIn(c, x0, HeadH + i * RowH, x1, HeadH + (i + 1) * RowH); }
TEST(info_list_heading, "when a row is a heading, its label stands centred between two rules with no dotted leader, and it does not look like a row whose value is empty") {
  InfoList l; const Row one[] = {Row("Device").heading()}; Canvas c, want, empty; l.draw(c, one, 1, 16);
  const int w = textWidth("Device"), x = (Width - w) / 2, y = HeadH + 1;
  want.text(x, y, "Device"); want.rect(1, y + 5, x - 4, 1); want.rect(x + w + 3, y + 5, Width - 1 - x - w - 3, 1);
  CHECK(!memcmp(c.buf, want.buf, sizeof c.buf));
  row(empty, 0, "Device", ""); CHECK(memcmp(c.buf, empty.buf, sizeof c.buf));
}
TEST(info_list_heading_scroll, "when a list with headings is scrolled, each heading counts as one row, moves with the others and stays clear of the rail") {
  InfoList l; Canvas first; l.draw(first, kSections, 6, 16); CHECK(litRows(first, 3, 1, 20) > 0);
  l.move(-1, 6); CHECK(l.top == 2); Canvas last; for (int f = 0; f < 60; f++) { last.clear(); l.draw(last, kSections, 6, 16); CHECK(litIn(last, 122, HeadH, 125, Height) == 0); }
  InfoList alone; const Row one[] = {kSections[3]}; Canvas h; alone.draw(h, one, 1, 16);
  CHECK(litRows(last, 1, 1, 30) == litRows(h, 0, 1, 30));
}
TEST(info_list_heading_wrap, "when wrap is set, a heading takes one line, is drawn as without it and is given by a function as well as by an array") {
  InfoList a, b, f; b.wrap = true; Canvas plain, wrapped, asked; a.draw(plain, kSections, 6, 16); b.draw(wrapped, kSections, 6, 16);
  CHECK(!memcmp(wrapped.buf, plain.buf, sizeof plain.buf));
  f.draw(asked, [](int i, const void*) { return kSections[i]; }, nullptr, 6, 16);
  CHECK(!memcmp(asked.buf, plain.buf, sizeof plain.buf));
  b.move(7, 6); CHECK(b.top == 1);
}
TEST(info_list_heading_long, "when a heading is wider than the list, it starts at the left edge and is cut before the rail, and an empty one is one unbroken rule") {
  Row rows_[5] = {Row("A heading that is far too long to fit on the panel").heading(), Row("").heading()};
  InfoList l; Canvas c; l.draw(c, rows_, 5, 16);
  CHECK(litRows(c, 0, 1, 8) > 0 && litRows(c, 0, 122, 125) == 0);
  CHECK(litRows(c, 1, 1, 122) == 121);
}
TEST(calendar_first_day, "when a month is drawn, the 1st stands under its weekday and the cells before it and after the last day are empty") {
  Canvas dec; calendar(dec, {2026, 12, 0});                                  // 1 December 2026 is a Tuesday, the 31st a Thursday
  CHECK(litCell(dec, 0, 0, 5) == 0 && litCell(dec, 1, 0, 5) == 0 && litCell(dec, 2, 0, 5) > 0);
  CHECK(litCell(dec, 4, 4, 5) > 0 && litCell(dec, 5, 4, 5) == 0 && litCell(dec, 6, 4, 5) == 0);
  Canvas feb; calendar(feb, {2026, 2, 0});                                   // 1 February 2026 is a Sunday
  CHECK(litCell(feb, 0, 0, 4) > 0 && litCell(feb, 6, 3, 4) > 0);
}
TEST(calendar_rows, "when a month needs four or five weeks, the rows are 8 px apart, and when it needs six, they are 7 px apart so that the last one still fits") {
  Canvas four; calendar(four, {2026, 2, 0}); CHECK(litIn(four, 0, 56, Width, Height) == 0 && litIn(four, 0, 48, Width, 56) > 0);
  Canvas five; calendar(five, {2026, 12, 0}); CHECK(litIn(five, 0, 57, Width, 63) > 0 && litIn(five, 0, 55, Width, 57) == 0);
  Canvas six; calendar(six, {2027, 1, 0});                                   // 1 January 2027 is a Friday, the 31st a Sunday
  CHECK(litCell(six, 5, 0, 6) > 0 && litCell(six, 4, 0, 6) == 0 && litCell(six, 0, 5, 6) > 0 && litCell(six, 1, 5, 6) == 0);
  for (int r = 0; r < 6; r++) CHECK(litIn(six, 0, 22 + r * 7, Width, 23 + r * 7) == 0);
}
TEST(calendar_every_month, "when any month from 2020 to 2031, or of 1900, 2000 or 2100, is drawn with either first weekday, as many cells as the month has days are filled and nothing is drawn over the header") {
  bool counts = true, below = true;
  for (int y : {1900, 2000, 2100, 2020, 2021, 2022, 2023, 2024, 2025, 2026, 2027, 2028, 2029, 2030, 2031}) for (int m = 1; m <= 12; m++) for (int mon = 0; mon < 2; mon++) {
    Canvas c; calendar(c, {(int16_t)y, (uint8_t)m, 0}, Date(), 0, mon);
    const int weeks = litIn(c, 0, 23, Width, 24) ? 6 : 5; int days = 0;
    for (int k = 0; k < 7 * weeks; k++) days += litCell(c, k % 7, k / 7, weeks) > 0;
    counts = counts && days == daysOf(y, m); below = below && litIn(c, 0, 0, Width, HeadH) == 0;
  }
  CHECK(counts); CHECK(below);
}
TEST(calendar_monday, "when the week starts on Monday, the weekday letters and every day move one column to the left, and Sunday is the last column") {
  Canvas sun, mon; calendar(sun, {2026, 12, 0}); calendar(mon, {2026, 12, 0}, Date(), 0, true);
  CHECK(differ(sun, mon) > 0); bool shifted = true;
  for (int y = HeadH; y < 24; y++) for (int x = 1; x < 109; x++) shifted = shifted && mon.get(x, y) == sun.get(x + 18, y);
  CHECK(shifted); CHECK(litCell(mon, 0, 0, 5) == 0 && litCell(mon, 1, 0, 5) > 0);
  Canvas feb; calendar(feb, {2026, 2, 0}, Date(), 0, true);                  // the 1st is a Sunday: alone in the first row
  for (int col = 0; col < 7; col++) CHECK((litCell(feb, col, 0, 5) > 0) == (col == 6));
  CHECK(litCell(feb, 5, 4, 5) > 0 && litCell(feb, 6, 4, 5) == 0);
}
TEST(calendar_selected, "when a day is selected, its cell is filled and the digits are dark, with the quiet theme it is framed, and day 0 or a day past the end selects nothing") {
  setTheme(theme::link);
  Canvas none, on, past; calendar(none, {2026, 12, 0}); calendar(on, {2026, 12, 9}); calendar(past, {2026, 2, 30});
  const Cell k = cellOf(3, 1, 5);                                            // 9 December 2026 is a Wednesday in the second row
  CHECK(differ(none, on) == 17 * 8 && differ(none, on, k.x, k.y, k.x + 17, k.y + 8) == 17 * 8);
  CHECK(litIn(on, k.x, k.y, k.x + 17, k.y + 8) > 17 * 8 / 2);
  Canvas feb; calendar(feb, {2026, 2, 0}); CHECK(differ(feb, past) == 0);
  setTheme(theme::quiet);
  Canvas quiet; calendar(quiet, {2026, 12, 9});
  CHECK(differ(none, quiet) == 2 * 17 + 2 * 6); CHECK(quiet.get(k.x, k.y) && quiet.get(k.x + 16, k.y + 7) && quiet.get(k.x + 8, k.y) && !quiet.get(k.x + 1, k.y + 1));
  setTheme(theme::link);
}
TEST(calendar_today, "when today is in the month shown, it stands between brackets, and when it is in another month, another year or is the selected day, the picture does not change") {
  Canvas plain, today; calendar(plain, {2026, 12, 9}); calendar(today, {2026, 12, 9}, {2026, 12, 24});
  const Cell k = cellOf(4, 3, 5);                                            // 24 December 2026 is a Thursday in the fourth row
  CHECK(differ(plain, today) == 2 * 8 + 4 * 2 && differ(plain, today, k.x, k.y, k.x + 17, k.y + 8) == differ(plain, today));
  CHECK(today.get(k.x, k.y + 4) && today.get(k.x + 16, k.y + 4) && today.get(k.x + 2, k.y) && !today.get(k.x + 3, k.y) && !today.get(k.x + 8, k.y));
  Canvas month, year, same; calendar(month, {2026, 12, 9}, {2026, 11, 24}); calendar(year, {2026, 12, 9}, {2025, 12, 24}); calendar(same, {2026, 12, 9}, {2026, 12, 9});
  CHECK(differ(plain, month) == 0 && differ(plain, year) == 0 && differ(plain, same) == 0);
}
TEST(calendar_marks, "when a bit of marks is set, a 2 by 2 dot is added in the cell of that day, dark if the day is selected, and a bit past the end of the month adds nothing") {
  Canvas plain, dot; calendar(plain, {2026, 12, 9}); calendar(dot, {2026, 12, 9}, Date(), 1u << 0 | 1u << 30);
  const Cell first = cellOf(2, 0, 5), last = cellOf(4, 4, 5);
  CHECK(differ(plain, dot) == 8 && differ(plain, dot, first.x, first.y, first.x + 17, first.y + 8) == 4 && differ(plain, dot, last.x, last.y, last.x + 17, last.y + 8) == 4);
  Canvas sel; calendar(sel, {2026, 12, 9}, Date(), 1u << 8); const Cell k = cellOf(3, 1, 5);
  CHECK(differ(plain, sel) == 4 && lit(sel) == lit(plain) - 4 && differ(plain, sel, k.x, k.y, k.x + 17, k.y + 8) == 4);
  Canvas feb, over; calendar(feb, {2026, 2, 0}); calendar(over, {2026, 2, 0}, Date(), 1u << 28 | 1u << 31); CHECK(differ(feb, over) == 0);
}
TEST(calendar_bad_month, "when the month is not 1 to 12, nothing is drawn") {
  for (int m : {0, 13, 255}) { Canvas c; calendar(c, {2026, (uint8_t)m, 1}, {2026, (uint8_t)m, 1}, ~0u); CHECK(lit(c) == 0); }
}
TEST(calendar_clip, "when the caller has set a clip, the calendar draws only inside it and leaves it as it was") {
  Canvas c; c.clip(40, 25, 30, 30); calendar(c, {2027, 1, 12}, {2027, 1, 14}, ~0u);
  CHECK(lit(c) > 0 && lit(c) == litIn(c, 40, 25, 70, 55)); const Canvas::Clip k = c.getClip(); CHECK(k.x0 == 40 && k.y0 == 25 && k.x1 == 70 && k.y1 == 55);
}
struct Pad {
  Keys k; int steps = 0, ok = 0, okDown = 0, back = 0, chords = 0; uint8_t chord = 0;
  Pad(uint16_t ms = 80) { k.chordMs = ms; }
  void three(int ms, int down) { for (int t = 0; t < ms; t += 16) { k.buttons(down & Keys::Up, down & Keys::Down, down & Keys::Ok, 16); count(); } }
  void four(int ms, int down) { for (int t = 0; t < ms; t += 16) { k.buttons(down & Keys::Up, down & Keys::Down, down & Keys::Ok, down & Keys::Back, 16); count(); } }
  void count() { steps += k.step != 0; ok += k.ok; okDown += k.okDown; back += k.back; if (k.chord) { chords++; chord = k.chord; } }
  bool nothing() const { return !steps && !ok && !okDown && !back; }
};
const uint8_t AllFour = Keys::Up | Keys::Down | Keys::Ok | Keys::Back;
TEST(chord_off, "when chordMs is left at zero, every button acts in the frame it goes down and no chord is told") {
  Pad p(0); p.four(16, Keys::Up); CHECK(p.steps == 1); p.four(16, Keys::Up | Keys::Back); CHECK(p.back == 1); p.four(16, AllFour); CHECK(p.okDown == 1 && p.chords == 0);
}
TEST(chord_single_waits, "when one button goes down with chordMs set, it acts once that long has passed and not before") {
  Pad p; p.four(80, Keys::Back); CHECK(p.back == 0 && !p.k.any); p.four(16, Keys::Back); CHECK(p.back == 1 && p.k.any && p.chords == 0);
  p.four(400, Keys::Back); CHECK(p.back == 1);
}
TEST(chord_short_tap, "when a button is let go before chordMs has passed, it still acts once, as it is let go") {
  Pad p; p.four(32, Keys::Back); CHECK(p.back == 0); p.four(200, 0); CHECK(p.back == 1);
  Pad q; q.three(32, Keys::Ok); CHECK(q.okDown == 0); q.three(200, 0); CHECK(q.okDown == 1 && q.ok == 1);
  Pad u; u.three(16, Keys::Up); u.three(200, 0); CHECK(u.steps == 1 && u.chords == 0);
}
TEST(chord_four, "when four buttons go down one after another within chordMs of each other, the chord of all four is told once and no button does anything, on the way down or up") {
  Pad p; p.four(48, Keys::Up); p.four(48, Keys::Up | Keys::Down); p.four(48, Keys::Up | Keys::Down | Keys::Ok); p.four(1000, AllFour);
  CHECK(p.chords == 1 && p.chord == AllFour && p.nothing() && p.k.any);
  p.four(48, Keys::Up | Keys::Ok); p.four(48, Keys::Ok); p.four(200, 0); CHECK(p.chords == 1 && p.nothing() && !p.k.any);
}
TEST(chord_two, "when two buttons of three go down together, the chord names those two and neither steps nor goes back") {
  Pad p; p.three(400, Keys::Up | Keys::Down); CHECK(p.chords == 1 && p.chord == (Keys::Up | Keys::Down) && p.nothing());
  p.three(200, 0); Pad q; q.three(1000, Keys::Down | Keys::Ok); q.three(200, 0); CHECK(q.chord == (Keys::Down | Keys::Ok) && q.nothing());
}
TEST(chord_tapped, "when two buttons are tapped together for less than chordMs, their chord is told once") {
  Pad p; p.four(32, Keys::Ok | Keys::Back); p.four(200, 0); CHECK(p.chords == 1 && p.chord == (Keys::Ok | Keys::Back) && p.nothing());
}
TEST(chord_after_release, "when every button has been let go after a chord, the next press acts as usual") {
  Pad p; p.four(200, Keys::Up | Keys::Down); p.four(100, Keys::Down); p.four(16, 0); p.four(200, Keys::Down); CHECK(p.steps == 1 && p.chords == 1);
  p.four(100, 0); p.four(200, Keys::Up | Keys::Down); CHECK(p.chords == 2);
}
TEST(chord_apart, "when a second button goes down later than chordMs after the first, both act and there is no chord") {
  Pad p; p.four(160, Keys::Up); p.four(160, Keys::Up | Keys::Back); CHECK(p.steps == 1 && p.back == 1 && p.chords == 0);
}
TEST(chord_swap, "when one button is let go in the same frame as another goes down, the two act one after the other and there is no chord") {
  Pad p; p.four(32, Keys::Up); p.four(200, Keys::Back); CHECK(p.steps == 1 && p.back == 1 && p.chords == 0);
}
TEST(chord_joins_held_ok, "when two buttons join an OK that was already acting, the chord names all three and letting go of them does not fire OK") {
  for (bool keys4 : {true, false}) {
    Pad p; auto run = [&](int ms, int d) { if (keys4) p.four(ms, d); else p.three(ms, d); };
    run(160, Keys::Ok); CHECK(p.okDown == 1); run(160, Keys::Ok | Keys::Up | Keys::Down); run(200, 0);
    CHECK(p.chords == 1 && p.chord == (Keys::Ok | Keys::Up | Keys::Down) && p.ok == 0 && p.steps == 0 && p.back == 0 && !p.k.okHeld);
  }
}
TEST(chord_other_inputs, "when the encoder or the single button is read after a chord, no chord is left over") {
  Keys k; k.chordMs = 80; for (int i = 0; i < 10; i++) k.buttons(true, true, false, 16);
  k.buttons(false, false, false, 16); k.encoder(1, false, 16); CHECK(k.chord == 0 && k.step == 1);
  k.chord = AllFour; k.single(false, 16); CHECK(k.chord == 0);
}
struct Chords : Screen {
  int chords = 0, keyed = 0;
  void input(Shell& s) override { chords += s.keys.chord != 0; keyed += s.keys.step || s.keys.ok || s.keys.back; }
  void draw(Shell&) override {}
};
TEST(shell_chord_reaches, "when a chord is pressed, the screen sees it in one frame and no button with it") {
  Chords c; Shell s(c); s.keys.chordMs = 80; four(s, 400, 1, 1, 1, 1); four(s, 200, 0, 0, 0, 0); CHECK(c.chords == 1 && c.keyed == 0);
}
TEST(shell_chord_wake, "when the press that wakes a guarded panel is a chord, the panel is lit and the screen does not see the chord") {
  Chords c; Shell s(c); s.keys.chordMs = 80; s.dimMs = 100; s.guardMs = 1000; idle(s, 1500); CHECK(s.power() == Power::Guard);
  four(s, 400, 1, 1, 1, 1); CHECK(s.power() == Power::Active && c.chords == 0 && s.keys.chord == 0); four(s, 400, 0, 0, 0, 0);
  four(s, 400, 1, 1, 1, 1); CHECK(c.chords == 1);
}
TEST(shell_chord_keeps_alert, "when a chord is pressed on an alert, the alert stays up and the chord can still be read after the frame, and one button still closes it") {
  for (bool any : {false, true}) {
    Chords c; Shell s(c); s.keys.chordMs = 80; four(s, 400, 0, 0, 0, 0); s.alert("x", nullptr, Icon::Bell, any);
    int seen = 0; for (int t = 0; t < 400; t += 16) { s.keys.buttons(true, true, false, false, 16); s.frame(16); seen += s.keys.chord != 0; }
    four(s, 400, 0, 0, 0, 0); CHECK(seen == 1 && s.alerting() && c.chords == 0);
    four(s, 200, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(!s.alerting() && c.keyed == 0);
  }
}
TEST(shell_chord_alert_while_waiting, "when an alert that any key closes comes up while a press is still waiting for a chord, that press does not close it") {
  Chords c; Shell s(c); s.keys.chordMs = 80; four(s, 400, 0, 0, 0, 0); four(s, 32, 1, 0, 0, 0); s.alert("x", nullptr, Icon::Bell, true);
  four(s, 400, 1, 0, 0, 0); CHECK(s.alerting()); four(s, 400, 0, 0, 0, 0); four(s, 200, 1, 0, 0, 0); CHECK(!s.alerting());
}
TEST(shell_chord_pushes, "when a screen pushes another on a chord, the new screen gets nothing from the buttons still held") {
  static Chords next; next = Chords();
  struct Opens : Screen { void input(Shell& s) override { if (s.keys.chord) s.push(next); } void draw(Shell&) override {} } root;
  Shell s(root); s.keys.chordMs = 80; four(s, 1000, 1, 1, 1, 1); four(s, 100, 0, 0, 1, 0); four(s, 400, 0, 0, 0, 0); CHECK(s.depth() == 1 && next.chords == 0 && next.keyed == 0);
}

template <class F> void fastForward(F frame, double ms, double step = 4096) { for (; ms > step; ms -= step) frame((float)step); frame((float)ms); }
void leave(Shell& s, double ms, double step = 4096) { fastForward([&](float dt) { s.frame(dt); }, ms, step); }
template <class F> int picturesChangedInAMinute(const Canvas& c, F frame, int dt) {
  uint8_t was[sizeof c.buf]; int n = 0; frame((float)dt); memcpy(was, c.buf, sizeof was);
  for (int t = 0; t < 60000; t += dt) { frame((float)dt); n += memcmp(was, c.buf, sizeof was) != 0; memcpy(was, c.buf, sizeof was); }
  return n;
}
int picturesChangedInAMinute(Shell& s, int dt) { return picturesChangedInAMinute(s.c, [&](float d) { s.frame(d); }, dt); }
const double Day = 86400000.0, Week = 7 * Day;
const char* const LongLabel = "a label that is much too long to fit on one row of the panel";

TEST(guard_after_a_week, "when nothing is touched for a week, the burn-in guard still moves a pixel every 0.4 seconds, with frames of 1, 16 or 20 ms") {
  for (int dt : {1, 16, 20}) {
    Blank b; Shell s(b); leave(s, Week); CHECK(s.power() == Power::Guard);
    const int n = picturesChangedInAMinute(s, dt); CHECK(n >= 149 && n <= 151);
  }
}
TEST(guard_time_no_jump, "when the idle time given to the burn-in guard turns back, after 9 hours and again after 14, the picture does not jump") {
  Blank b; Shell s(b);
  double at = 0;
  for (double turn : {33554432.0, 50331648.0}) {
    leave(s, turn - 4000 - at); at = turn + 4000;
    int px = -1, py = -1, steps = 0;
    for (int t = 0; t < 8000; t += 16) {
      s.frame(16);
      int x0 = Width, y0 = Height;
      for (int y = 0; y < Height; y++) for (int x = 0; x < Width; x++) if (s.c.get(x, y)) { if (x < x0) x0 = x; if (y < y0) y0 = y; }
      if (px >= 0) { CHECK(abs(x0 - px) <= 1 && abs(y0 - py) <= 1); steps += x0 != px || y0 != py; }
      px = x0; py = y0;
    }
    CHECK(steps >= 17);
  }
}
TEST(off_after_six_hours, "when frames are 1 ms apart and the off time is 6 hours, the panel switches off after 6 hours, not before") {
  Blank b; Shell s(b); s.offMs = 6 * 3600000u;
  leave(s, s.offMs - 60000.0);
  for (int i = 0; i < 59999; i++) s.frame(1);
  CHECK(s.power() == Power::Guard);
  s.frame(1); CHECK(s.power() == Power::Off);
}
TEST(off_stays_off, "when a panel that switched off is left for 60 days, longer than the count of milliseconds holds, it stays off") {
  Blank b; Shell s(b); s.offMs = 6 * 3600000u;
  for (int i = 0; i < 60; i++) { leave(s, Day, 1e6); CHECK(s.power() == Power::Off); }
}
TEST(guard_after_60_days, "when nothing is touched for 60 days, the burn-in guard still moves") {
  Blank b; Shell s(b); leave(s, 60 * Day, 1e6); const int n = picturesChangedInAMinute(s, 16); CHECK(n >= 149 && n <= 151);
}
TEST(fraction_of_a_ms, "when frames are a quarter of a millisecond apart, the quarters add up and the panel switches off at the set time") {
  Blank b; Shell s(b); s.offMs = 1000;
  for (int i = 0; i < 3999; i++) s.frame(0.25f);
  CHECK(s.power() != Power::Off);
  s.frame(0.25f); CHECK(s.power() == Power::Off);
}
TEST(uptime_after_a_week, "when a sketch has run for a week, the time since start still counts the frames") {
  Blank b; Shell s(b); leave(s, Week);
  const float from = s.ms; for (int i = 0; i < 60000; i++) s.frame(1);
  CHECK(fabsf(s.ms - from - 60000) <= 128);
}
TEST(alarm_after_a_week, "when an alert is left for a week, it still blinks and its stripes still move") {
  for (int dt : {1, 16}) {
    Blank b; Shell s(b); s.alert("Overheat"); const int fresh = picturesChangedInAMinute(s, dt); leave(s, Week);
    const int n = picturesChangedInAMinute(s, dt); CHECK(fresh >= 1000 && abs(n - fresh) <= 10);
  }
}
TEST(long_label_after_a_week, "when a long label stays selected for a week, it still scrolls") {
  Canvas c; List l; const Item it[] = {{LongLabel}};
  auto frame = [&](float dt) { c.clear(); l.draw(c, it, 1, dt); };
  frame(16); const int fresh = picturesChangedInAMinute(c, frame, 16); CHECK(fresh > 1000);
  fastForward(frame, Week);
  CHECK(picturesChangedInAMinute(c, frame, 16) > fresh - 100);
}
TEST(cursor_after_a_week, "when text entry is left open for a week, the cursor still blinks") {
  Canvas c; TextEntry e; char text[8] = ""; e.begin(text, sizeof text);
  auto frame = [&](float dt) { c.clear(); e.draw(c, dt); };
  fastForward(frame, Week);
  const int n = picturesChangedInAMinute(c, frame, 16); CHECK(n >= 132 && n <= 134);
}
TEST(hot_plate_after_a_week, "when the hot plate example is left for a week, its burn-in guard still moves") {
  App app; auto frame = [&](float dt) { app.frame(dt); };
  fastForward(frame, Week);
  const int n = picturesChangedInAMinute(app.c, frame, 16); CHECK(n >= 149 && n <= 151);
}
std::string heard;
void hear(const char* s, int, int) { heard += s; heard += '|'; }
void listen(Canvas& c) { heard.clear(); c.onText = hear; }
bool told(const char* s) { return ("|" + heard).find("|" + std::string(s) + "|") != std::string::npos; }
int times(const char* s) { int n = 0; const std::string all = "|" + heard, one = "|" + std::string(s) + "|"; for (size_t at = 0; (at = all.find(one, at)) != std::string::npos; at += one.size() - 1) n++; return n; }

TEST(told_states, "when a screen is waiting, found nothing, failed or shows a list, the strings told say which") {
  struct Search : Screen {
    int state = 0; List list;
    void draw(Shell& s) override {
      static const Item found[] = {{"Kitchen"}, {"Porch"}};
      header(s.c, "Search");
      if (state == 0) busy(s.c, "Searching", s.ms);
      else if (state == 1) list.draw(s.c, found, 2, s.dt);
      else empty(s.c, Icon::Info, state == 2 ? "No devices" : "Search failed");
    }
  } search;
  Shell s(search); listen(s.c);
  const char* said[] = {"Searching", "Kitchen", "No devices", "Search failed"};
  for (int state = 0; state < 4; state++) {
    search.state = state; idle(s, 500); heard.clear(); s.frame(16);
    for (int i = 0; i < 4; i++) CHECK(told(said[i]) == (i == state));
    CHECK(told("Search"));
  }
}
TEST(told_where, "when a string is told, x is its left edge and y its top, also when it is centred or right-aligned") {
  static int at[2];
  Canvas c; c.onText = [](const char*, int x, int y) { at[0] = x; at[1] = y; };
  c.text(3, 20, "ab"); CHECK(at[0] == 3 && at[1] == 20);
  c.textC(64, 30, "ab"); CHECK(at[0] == 64 - textWidth("ab") / 2 && at[1] == 30);
  c.textR(127, 40, "ab"); CHECK(at[0] == 128 - textWidth("ab") && at[1] == 40);
}
TEST(told_clip, "when a string is wholly outside the clip or the panel, or is empty, it is not told, and one that shows in part is told whole") {
  Canvas c; listen(c);
  c.text(128, 0, "right"); c.text(0, 64, "below"); c.textR(-1, 0, "left"); c.text(0, 0, "");
  c.clip(0, 16, 128, 48); c.text(0, 0, "above"); c.clip(10, 10, 0, 0); c.text(0, 5, "nowhere"); c.unclip();
  CHECK(heard.empty());
  c.clip(0, 0, 5, 64); c.text(0, 0, "partly"); CHECK(heard == "partly|");
}
TEST(told_list_rows, "when a list is longer than the screen, only the rows on screen are told") {
  Item it[8] = {{"r0"}, {"r1"}, {"r2"}, {"r3"}, {"r4"}, {"r5"}, {"r6"}, {"r7"}};
  Canvas c; listen(c); List l; l.draw(c, it, 8, 16);
  CHECK(told("r0") && told("r3") && !told("r4") && !told("r7"));
}
TEST(told_marquee, "when a long label scrolls, it is told once a frame although it is drawn twice, and the listener stays") {
  const char* s = "a label that does not fit";
  for (float ms : {0.f, 3000.f}) {
    Canvas c; listen(c); marquee(c, 0, 0, 30, s, ms);
    CHECK(times(s) == 1 && c.onText == hear);
  }
}
TEST(told_countdown, "when a time is counted down, it is told as one string and not digit by digit") {
  Canvas c; listen(c); countdown(c, 75); CHECK(heard == "01:15|" && c.onText == hear);
  listen(c); countdown(c, 75, 0, false, BodyH, 1); CHECK(heard == "00:07.5|");
}
TEST(told_big, "when a code or a tile is drawn at twice the size, it is told") {
  Canvas c; listen(c); code(c, "4821", "Pair"); CHECK(told("Pair") && times("4821") == 1);
  const Reading r[] = {{Icon::Temp, "Room", 235, "C", 1}};
  listen(c); tiles(c, r, 1); CHECK(told("Room") && times("23.5") == 1 && told("C"));
}
TEST(told_fields, "when a time or an address is edited, each field is told as one number, and a hidden field is not told") {
  Field t[] = {{7, 0, 23, 2}, {30, 0, 59, 2}};
  Canvas c; listen(c); FieldEntry e; e.begin(t, 2, ":"); e.draw(c, 16);
  CHECK(told("07") && told(":") && told("30") && !told("0") && c.onText == hear);
  listen(c); e.begin(t, 2, ":", true); e.draw(c, 16); CHECK(told("07") && !told("30"));
}
TEST(told_no_digits, "when a field of no digits holds a negative value, nothing is told for it") {
  Field t[] = {{-1, -5, 5, 0}};
  Canvas c; listen(c); FieldEntry e; e.begin(t, 1, ""); e.draw(c, 16);
  CHECK(heard.empty());
}
TEST(told_nothing_changes, "when a listener is set, the pixels are the same as without one, and clear keeps it") {
  Canvas a, b; listen(b);
  Field t[] = {{7, 0, 23, 2}}; const Reading r[] = {{Icon::Temp, "Room", 235, "C", 1}};
  for (Canvas* c : {&a, &b}) {
    FieldEntry e; e.begin(t, 1, ""); e.draw(*c, 16);
    c->clear(); countdown(*c, 75); marquee(*c, 0, 0, 30, "a label that does not fit", 3000); tiles(*c, r, 1);
  }
  CHECK(memcmp(a.buf, b.buf, sizeof a.buf) == 0 && !heard.empty()); b.clear(); CHECK(b.onText == hear);
}
}

std::string attr(const char* s) {
  std::string out;
  for (; *s; s++) {
    if (*s == '&') out += "&amp;"; else if (*s == '<') out += "&lt;"; else if (*s == '"') out += "&quot;"; else out += *s;
  }
  return out;
}

bool report(const std::string& results) {
  const char* dir = getenv("TENBYO_REPORTS");
  if (!dir || !*dir) return true;
  const std::string path = std::string(dir) + "/spec.xml";
  FILE* f = fopen(path.c_str(), "w");
  if (!f) { perror(path.c_str()); return false; }
  fprintf(f, "<testsuite>\n%s</testsuite>\n", results.c_str());
  return fclose(f) == 0;
}

int main(int argc, char** argv) {
  int ran = 0;
  std::string results;
  for (int i = 0; i < count; i++) {
    if (argc > 1 && !strstr(cases[i].name, argv[1])) continue;
    const int before = failures;
    current = cases[i].name; cases[i].run(); ran++;
    results += "<testcase name=\"" + attr(current) + "\" file=\"extras/test/spec.cpp\">";
    results += failures == before ? "</testcase>\n" : "<failure/></testcase>\n";
  }
  if (failures) printf("%d checks failed in %d cases\n", failures, ran); else printf("all %d behaviour cases passed\n", ran);
  return !report(results) || failures != 0;
}
