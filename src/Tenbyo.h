// Tenbyo - a UI kit for 128x64 1-bit OLED panels (0.96" SSD1306, 1.3" SH1106).
// The core has no Arduino dependency: it only draws into a 1024-byte frame buffer.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define TENBYO_VERSION "0.10.0"

namespace tenbyo {

// ---- Layout tokens ---------------------------------------------------------
constexpr int Width = 128, Height = 64;
constexpr int HeadH = 16;               // matches the yellow band of two-colour panels
constexpr int BodyH = Height - HeadH;   // 48
constexpr int RowH = 12;                // BodyH == RowH * 4

enum class Ink : uint8_t { Off, On, Invert };

// ---- Fonts -----------------------------------------------------------------
struct Glyph { uint16_t cp; uint8_t w, h; int8_t x, y; uint8_t adv; uint16_t off; };
struct Font { const Glyph* glyphs; uint16_t count; const uint8_t* bits; uint8_t height; };
namespace font {
extern const Font small;   // 8px, Latin / digits / kana. Avoid kanji at this size
extern const Font body;    // 10px
extern const Font numM;    // 17px, digits and - . :
extern const Font numL;    // 27px, digits and - . :
}
// Adds glyphs on top of the built-in Latin set (see extras/mkfont.py). Either may be null.
void setExtraFonts(const Font* small, const Font* body);

enum class Icon : uint8_t { None, Flame, Gear, Bell, Check, Cross, Target, Curve, Info,
                            Sun, Lock, Clock, Drift, Bolt, Warn, Play, Stop,
                            Right, Left, Up, Down, Plus, Minus, Pause, Next, Prev, RadioOn,
                            RadioOff, Backspace, Shift, Wifi, Bluetooth, Link, Cloud, Upload,
                            Download, Refresh, Home, User, Key, Eye, Trash, File, Folder, Save,
                            Mail, Calendar, Alarm, Temp, Drop, Fan, Plug, Bulb, Moon, Speaker, Mute,
                            Mic, Camera, Heart, Star, Music, Unlock, Wrench, Pin, Chip, Chart, Menu,
                            Shield, Leaf, Power, CheckOn, CheckOff, Search, Edit, Copy, Undo, Redo,
                            Enter, Exit, Filter, Sort, More, Help, Ban, Record, Eject, Forward,
                            Rewind, Repeat, Shuffle, Flag, Tag, Bookmark, Send, Share, Printer,
                            Image, Book, Phone, Chat, Globe, Battery, Usb, SdCard, Antenna, Server,
                            Terminal, Bug, Hourglass, Stopwatch, Gauge, Weight, Ruler, Wave, Pulse,
                            Sliders, Compass, Snow, Rain, Wind, Umbrella, Tree, Door, Car, Cup,
                            Cart, Smile, Sleep, Grid, Count };
// Your own 8x8 icons (8 bytes each, MSB = left). Use them as customIcon(0), customIcon(1)...
void setExtraIcons(const uint8_t (*icons)[8], uint8_t count);
constexpr uint8_t CustomIconBase = 192;
inline Icon customIcon(uint8_t i) { return (Icon)(CustomIconBase + i); }

// ---- Themes ----------------------------------------------------------------
struct Theme {
  enum class Head : uint8_t { Leader, Band, Rule } head;     // dotted leader / filled band / underline
  enum class Select : uint8_t { Link, Bar, Marker } select;  // bar joined to rail / plain bar / edge marker
  bool solidToast;                                           // filled or outlined toast
};
namespace theme {
extern const Theme link;    // default
extern const Theme band;    // strongest contrast, suits yellow/blue panels
extern const Theme quiet;   // fewest lit pixels: slows burn-in, saves power
}
void setTheme(const Theme& t);
const Theme& currentTheme();

// ---- Drawing ---------------------------------------------------------------
class Canvas {
 public:
  uint8_t buf[Width * Height / 8] = {};   // SSD1306 page format
  // Set it to ask what is on the screen, in a test for example: it is called with each string as it is drawn,
  // where x is the left edge and y the top. clear() keeps it. The string is valid only during the call.
  void (*onText)(const char* s, int x, int y) = nullptr;
  void clear();
  void clip(int x, int y, int w, int h);
  void unclip() { clip(0, 0, Width, Height); }
  struct Clip { int x0, y0, x1, y1; };
  Clip getClip() const { return {x0_, y0_, x1_, y1_}; }
  void setClip(const Clip& k);                              // limited to the panel, like clip()
  void clipInside(int x, int y, int w, int h);              // intersect with the current clip
  void px(int x, int y, Ink k = Ink::On);
  bool get(int x, int y) const;                             // false outside the panel
  void rect(int x, int y, int w, int h, Ink k = Ink::On);   // filled
  void frame(int x, int y, int w, int h, Ink k = Ink::On);  // 1px outline
  void line(int x0, int y0, int x1, int y1, int dash = 0);  // dash: one dot every n px
  void dither(int x, int y, int w, int h);                  // 50% checkerboard
  // UTF-8 text. text/textC return the end x, textR returns the start x.
  int text(int x, int y, const char* s, const Font& f = font::body, Ink k = Ink::On);
  int textR(int xr, int y, const char* s, const Font& f = font::body, Ink k = Ink::On);
  int textC(int xc, int y, const char* s, const Font& f = font::body, Ink k = Ink::On);
  void icon(int x, int y, Icon i, Ink k = Ink::On, uint8_t scale = 1);   // 8x8 times scale
  // Row-major 1-bit image, MSB = left, rows padded to bytes (see extras/mkimage.py)
  void image(int x, int y, int w, int h, const uint8_t* bits, Ink k = Ink::On);
 private:
  int x0_ = 0, y0_ = 0, x1_ = Width, y1_ = Height;
};
int textWidth(const char* s, const Font& f = font::body);
namespace detail {   // for components that draw one string in pieces: reports it to c.onText unless the clip hides it
void say(const Canvas& c, const char* s, int x, int y, const Font& f, int scale = 1);
}
// Writes v with `decimals` implied decimal places: format(235, 1, s) -> "23.5".
// `out` needs 14 bytes. Returns the terminator, so units can be appended.
char* format(int32_t v, uint8_t decimals, char* out);
constexpr int32_t NoValue = INT32_MIN;
char* formatAge(int32_t sec, char* out);
char* append(char* end, const char* s);                      // `end` must have room for all of s
// Same, but never writes at or past `limit` (the end of the buffer) and keeps the text terminated.
// What does not fit is left out, whole UTF-8 characters at a time.
char* append(char* end, const char* s, const char* limit);
char* formatTime(int32_t sec, char* out);                    // 75 -> "01:15", 3675 -> "1:01:15"
// End of the first line of s that fits in w px; *next is where the following line starts.
// Breaks at spaces, between CJK characters and at \n. Keeps closing punctuation off line starts.
const char* wrapLine(const char* s, int w, const char** next, const Font& f = font::body);
float approach(float cur, float target, float dtMs, float tauMs = 45);

// ---- Input -----------------------------------------------------------------
// Call exactly one of buttons / encoder / single per frame, then read the fields.
struct Keys {
  enum : uint8_t { Up = 1, Down = 2, Ok = 4, Back = 8 };
  int8_t step = 0;       // list movement: + is next, - is previous
  int8_t value = 0;      // value change: + is increase
  bool ok = false, back = false;
  bool okDown = false;
  bool okHeld = false;   // feed this to Hold
  bool any = false;      // something is pressed or turned
  bool upOnly = false;   // one button: a value can only go up, so an editor at its top should wrap
  uint16_t chordMs = 0;
  uint8_t chord = 0;
  // Up / Down / OK. Up and Down repeat while held. Holding OK for 500ms is back.
  void buttons(bool up, bool down, bool ok, float dtMs);
  // Up / Down / OK / Back on four keys. Holding OK does nothing extra.
  void buttons(bool up, bool down, bool ok, bool back, float dtMs);
  // Rotary encoder with a push switch. Holding the switch for 500ms is back.
  void encoder(int detents, bool push, float dtMs);
  // One button: tap = next, double tap = back, hold 500ms = OK.
  void single(bool pressed, float dtMs);
  void swallow() { step = value = 0; ok = back = okDown = okHeld = false; chord = 0; }
 private:
  friend class Shell;
  uint8_t together(uint8_t down, float dt);
  uint8_t last_ = 0, waiting_ = 0;
  bool spent_ = false;
  float waited_ = 0;
  void push(bool o, float dt);
  void steps(bool u, bool d, float dt);
  bool pb_ = false;
  bool pu_ = false, pd_ = false, po_ = false, fired_ = false, wait_ = false, held_ = false;
  float tr_ = 0, to_ = 0, gap_ = 0;
};

class PressClock {
 public:
  static constexpr uint32_t Settle = 20;
  __attribute__((always_inline)) void edge(bool down, uint32_t ms) {
    if (ms - last_ >= Settle) { start_ = ms; armed_ = !down_; }
    if (down && armed_) { armed_ = false; at_ = start_; count_ = count_ + 1; }
    last_ = ms; down_ = down;
  }
  bool read(bool down, uint32_t ms) {
    const uint8_t n = count_;
    const bool fresh = n != seen_;
    seen_ = n;
    if (down && !was_ && !fresh) at_ = ms;
    return was_ = down || fresh;
  }
  uint32_t at() const { return at_; }
 private:
  volatile uint32_t at_ = 0;
  volatile uint8_t count_ = 0;
  uint32_t last_ = 0, start_ = 0;
  uint8_t seen_ = 0;
  bool down_ = false, armed_ = false, was_ = false;
};

struct Elapsed {
  static constexpr uint32_t PingPongPeriod = 1u << 25;
  uint32_t ms = 0;
  float underOneMs = 0;
  void add(float dtMs);
  void reset() { ms = 0; underOneMs = 0; }
  float wrapped(uint32_t periodMs = 14400000) const { return (float)(ms % periodMs); }
  float pingPong() const;
};

// ---- Components ------------------------------------------------------------
void header(Canvas& c, const char* title, const char* status = nullptr, Icon icon = Icon::None);
struct Status {            // everything is optional; drawn right to left: busy, battery, signal, text
  const char* text;
  int8_t battery;          // 0-100, -1 hides it
  int8_t signal;           // 0-4, -1 hides it
  bool charging;
  float busy = -1;         // milliseconds since the work began turn a spinner, -1 hides it
  Status(const char* t = nullptr, int8_t b = -1, int8_t s = -1, bool ch = false) : text(t), battery(b), signal(s), charging(ch) {}
};
void header(Canvas& c, const char* title, const Status& s, Icon icon = Icon::None);

struct Item {
  const char* label;
  Icon icon;
  const char* value;     // right-aligned text
  const bool* toggle;    // right-aligned switch, wins over value
  Icon mark = Icon::None;   // right-aligned icon, used when there is no switch; a value moves left of it
  int8_t level = -1;        // signal strength 0-4 at the right edge, -1 hides it
  Item(const char* l = "", Icon i = Icon::None, const char* v = nullptr) : label(l), icon(i), value(v), toggle(nullptr) {}
  Item(const char* l, Icon i, const bool* t) : label(l), icon(i), value(nullptr), toggle(t) {}
  Item& radio(bool on) { mark = on ? Icon::RadioOn : Icon::RadioOff; return *this; }   // one of many
  Item& check(bool on) { mark = on ? Icon::CheckOn : Icon::CheckOff; return *this; }
  Item& sub() { mark = Icon::Right; return *this; }                                    // opens a page
  Item& locked() { mark = Icon::Lock; return *this; }                                  // shown, not available
  Item& signal(int n) { level = n < 0 ? -1 : n > 4 ? 4 : n; return *this; }           // beside any of the above
};
class List {
 public:
  int sel = 0;
  void move(int d, int count);            // wraps around
  void reset(int s = 0) { sel = s; first_ = true; }
  void draw(Canvas& c, const Item* items, int count, float dtMs);
  void draw(Canvas& c, Item (*at)(int, const void*), const void* ctx, int count, float dtMs);   // a long list: asks only for the rows on screen
 private:
  float pos_ = 0, top_ = 0;   // a long selected label scrolls once it has rested
  Elapsed still_;
  int was_ = 0;
  bool first_ = true;
};
// Home screen launcher: one large icon at a time, neighbours at the sides.
class Carousel {
 public:
  int sel = 0;
  void move(int d, int count);
  void draw(Canvas& c, const Item* items, int count, float dtMs);
 private:
  float pos_ = 0; bool first_ = true;
};

void toggle(Canvas& c, int x, int y, bool on);   // 15x8
// Fixed needle, moving scale. v, lo, hi and step share the same implied decimals.
void ruler(Canvas& c, float v, int lo, int hi, int step, const char* unit, uint8_t decimals = 0);
void readout(Canvas& c, int x, int y, int32_t v, const char* unit, const Font& f = font::numL, uint8_t decimals = 0);
void spark(Canvas& c, int x, int y, int w, int h, const uint8_t* v, int n, int ref = -1);  // v, ref: 0-255
void meter(Canvas& c, int x, int y, int w, int cells, float v01);                          // 8px tall

struct Knot { uint16_t sec, val; const char* stage; };   // stage: name of the span ending here
void profile(Canvas& c, const Knot* k, int n, float sec, const char* unit);

// Hold-to-confirm: fills while pressed, drains on release.
class Hold {
 public:
  float v = 0;
  bool update(bool down, float dtMs, float holdMs = 900);   // true once, when full
  void reset() { v = 0; armed_ = false; }                   // ignores input until released once
  void draw(Canvas& c, const char* line1, const char* line2, const char* action) const;
 private:
  bool armed_ = false;
};
class Toast {
 public:
  void show(const char* s, Icon i = Icon::Check, float ms = 1400) { s_ = s; i_ = i; left_ = ms; level_ = false; }
  void level(Icon i, int v, int lo, int hi, const char* unit = nullptr, uint8_t decimals = 0, float ms = 1400);
  void draw(Canvas& c, float dtMs);
 private:
  void drawLevel(Canvas& c, int y) const;
  const char* s_ = nullptr; Icon i_ = Icon::None; float left_ = 0, y_ = 0;
  const char* unit_ = nullptr; int v_ = 0, lo_ = 0, hi_ = 0; uint8_t dec_ = 0; bool level_ = false;
};
// Scrolls s inside w px when it does not fit. ms: time since it became visible.
void marquee(Canvas& c, int x, int y, int w, const char* s, float ms, const Font& f = font::body, Ink k = Ink::On);

// ---- Waiting, messages, choices ----
void busy(Canvas& c, const char* label, float ms, const char* detail = nullptr);   // unknown duration
void spinner(Canvas& c, int x, int y, float ms, Ink k = Ink::On);                  // 8x8
class Message {                            // wrapped text over four rows, scrolls by line
 public:
  void move(int d) { top_ += d; }
  void reset() { top_ = 0; pos_ = 0; }
  bool atEnd() const { return end_; }
  void draw(Canvas& c, const char* text, float dtMs);
 private:
  int top_ = 0; float pos_ = 0; bool end_ = false;
};
void choice(Canvas& c, int y, const char* const* labels, int n, int sel);          // 14px, side by side
void dialog(Canvas& c, const char* text, const char* const* labels, int n, int sel);
void alarm(Canvas& c, Icon icon, const char* title, const char* line, float ms);   // whole panel
void empty(Canvas& c, Icon icon, const char* line1, const char* line2 = nullptr);
void softkeys(Canvas& c, const char* left, const char* mid = nullptr, const char* right = nullptr);  // bottom 12px
void pager(Canvas& c, int y, int page, int pages);                                 // 3px tall, centred
void row(Canvas& c, int i, const char* label, const char* value);                  // i: 0-3, dotted leader
struct Row {
  const char* label;
  const char* value;
  bool head = false;
  Row(const char* l = "", const char* v = "") : label(l), value(v) {}
  Row& heading() { head = true; return *this; }
};
class InfoList {
 public:
  int top = 0;
  bool wrap = false;
  void move(int d, int count);
  void reset() { top = 0; lines_ = 0; first_ = true; }
  void draw(Canvas& c, const Row* rows, int count, float dtMs);
  void draw(Canvas& c, Row (*at)(int, const void*), const void* ctx, int count, float dtMs);
 private:
  float pos_ = 0; int lines_ = 0; bool first_ = true;
};

// ---- Measurements ----
void bars(Canvas& c, int x, int y, int w, int h, const uint8_t* v, int n, int sel = -1, const uint8_t* peak = nullptr);   // v, peak: 0-255
void gauge(Canvas& c, int x, int y, int w, float v01, float lo01, float hi01);     // 13px, target zone
void balance(Canvas& c, int x, int y, int w, float v);                             // 8px, -1.0 to 1.0
void battery(Canvas& c, int x, int y, int percent, bool charging = false, Ink k = Ink::On);  // 13x8
void signal(Canvas& c, int x, int y, int level, Ink k = Ink::On);                  // 9x8, level 0-4

void trend(Canvas& c, int x, int y, int w, int h, const int32_t* v, int n, uint8_t decimals = 0, int32_t limit = NoValue);
struct Reading {
  enum class State : uint8_t { Ok, Stale, Alert };
  Icon icon;
  const char* label;
  int32_t value;
  const char* unit;
  uint8_t decimals;
  State state;
  Reading(Icon i = Icon::None, const char* l = nullptr, int32_t v = NoValue, const char* u = nullptr, uint8_t d = 0, State s = State::Ok) : icon(i), label(l), value(v), unit(u), decimals(d), state(s) {}
};
void tiles(Canvas& c, const Reading* r, int n);

struct Amount { const char* label; int32_t value; };
struct Range { const char* label; int32_t lo, hi; };
struct Quartiles {
  const char* label;
  int32_t lo, q1, mid, q3, hi;
  static Quartiles of(const char* label, const int32_t* v, int n);
};
void pie(Canvas& c, const Amount* a, int n, const char* center = nullptr);
void hbars(Canvas& c, const Amount* a, int n, uint8_t decimals = 0);
void boxes(Canvas& c, int x, int y, int w, int h, const Quartiles* q, int n, uint8_t decimals = 0);
void ranges(Canvas& c, int x, int y, int w, int h, const Range* r, int n, uint8_t decimals = 0, int sel = -1);
void compare(Canvas& c, int x, int y, int w, int h, const int32_t* a, const int32_t* b, int n, uint8_t decimals = 0, const char* labelA = nullptr, const char* labelB = nullptr);
void scatter(Canvas& c, int x, int y, int w, int h, const int32_t* vx, const int32_t* vy, int n, uint8_t decimalsX = 0, uint8_t decimalsY = 0);
void heatmap(Canvas& c, int x, int y, int w, int h, const uint8_t* v, int cols, int rows);
void dial(Canvas& c, int cx, int cy, int r, float v01, float lo01 = 0, float hi01 = 0);

// ---- Setup and connection ----
void progress(Canvas& c, const char* label, float v01, const char* detail = nullptr);
void countdown(Canvas& c, int32_t sec, int32_t total = 0, bool paused = false, int h = BodyH, uint8_t decimals = 0);
void checklist(Canvas& c, const char* const* labels, int n, int current, float ms, bool failed = false);
void route(Canvas& c, int y, const Icon* stops, int n, float ms, int brokenAfter = -1);
void code(Canvas& c, const char* s, const char* hint = nullptr, int32_t secondsLeft = -1);

// ---- Dates ----
struct Date { int16_t year; uint8_t month, day; };         // month 1-12, day 1-31
Date addDays(Date d, int32_t days);                        // crosses months and years, so +7 is a week later
// A month under the header: a row of weekdays, then four to six weeks.
// sel.day is highlighted (0: none), today stands between brackets when it is in this month, bit 0 of marks puts a dot on the 1st.
void calendar(Canvas& c, Date sel, Date today = Date(), uint32_t marks = 0, bool mondayFirst = false);

// Scrolling text log for diagnostics. Copies what you add.
class Log {
 public:
  static constexpr int Lines = 16, Chars = 40;
  void add(const char* s);
  void move(int d) { back_ -= d; }         // looks at older lines, returns when scrolled down
  void draw(Canvas& c);
 private:
  char t_[Lines][Chars]; uint8_t head_ = 0, n_ = 0; int back_ = 0;
};

// Burn-in guard: only a number, slowly bouncing across the whole panel.
void drift(Canvas& c, float ms, int32_t v, const char* unit, uint8_t decimals = 0);
void drift(Canvas& c, float ms, const char* text, const Font& f = font::body);

// Screen transition. begin() with the outgoing frame, then apply() after drawing.
class Wipe {
 public:
  void begin(const Canvas& from, bool back);
  void apply(Canvas& c, float dtMs);
 private:
  uint8_t old_[Width * Height / 8]; float t_ = 1; bool back_ = false;
};
}  // namespace tenbyo
