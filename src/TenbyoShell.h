// The frame of a whole product: screens on a stack, transitions, toasts, alerts,
// idle handling, and settings pages generated from a table.
// SPDX-License-Identifier: MIT
#pragma once
#include "TenbyoEntry.h"
#include "Tenbyo.h"

namespace tenbyo {
class Shell;

class Screen {
 public:
  virtual ~Screen() {}
  virtual void enter(Shell&) {}            // pushed
  virtual void resume(Shell&) {}           // the screen above it was closed
  virtual void input(Shell& s);            // read s.keys, push or pop here. Default: Back closes
  virtual void draw(Shell& s) = 0;         // draw to s.c, already cleared
  virtual void guard(Shell& s, float ms);  // burn-in guard. Default: a drifting "..."
};

enum class Cue : uint8_t { Move, Ok, Back, Toast, Alert };   // for a buzzer or a vibration motor
enum class Power : uint8_t { Active, Dim, Guard, Off };

class Shell {
 public:
  Canvas c;
  Keys keys;                               // call keys.buttons / encoder / single, then frame()
  float dt = 16, ms = 0;                   // this frame, and time since start
  uint8_t contrast = 143;                  // brightness while active
  uint32_t dimMs = 20000, guardMs = 60000, offMs = 0;   // idle time to each stage, 0 = never
  void (*cue)(Cue) = nullptr;
  Status status;

  explicit Shell(Screen& root) { stack_[0] = &root; }
  void push(Screen& s);
  void pop();
  void home();                             // back to the root screen
  Screen& top() { return *stack_[depth_]; }
  int depth() const { return depth_; }
  // Strings must stay valid while they are shown.
  void toast(const char* s, Icon i = Icon::Check, bool onTop = false);
  // Until OK or Back. With anyKey, any button or a turn of the knob closes it. Buttons that were down when it
  // came up do not count, and the closing press is kept from the screen until everything has been let go.
  void alert(const char* title, const char* line = nullptr, Icon i = Icon::Warn, bool anyKey = false);
  void ask(const char* title, const char* text, const char* no, const char* yes, void (*run)(Shell&));
  bool asking() const { return askText_ != nullptr; }
  void level(Icon i, int v, int lo, int hi, const char* unit = nullptr, uint8_t decimals = 0);
  void dismiss() { alertTitle_ = nullptr; }
  bool alerting() const { return alertTitle_ != nullptr; }
  void wake() { idle_.reset(); }
  Power power() const;
  void frame(float dtMs);
  // Sends the frame and applies contrast and panel power. For the panels in TenbyoI2C.h / TenbyoSPI.h.
  // Returns false if a send failed; the next call repeats it.
  template <class P> bool show(P& panel) {
    Power p = power(); int want = p == Power::Off ? -1 : p == Power::Active ? contrast : contrast / 8;
    bool ok = true;
    if (want != sent_) {
      bool done = want < 0 ? panel.power(false) : panel.contrast((uint8_t)want) && (sent_ != -1 || panel.power(true));
      if (done) sent_ = want; else ok = false;
    }
    if (p != Power::Off && !panel.show(c)) ok = false;
    return ok;
  }
 private:
  friend class Form;
  static constexpr int Max = 8;
  static constexpr int Settle = 300;       // ms with nothing touched that tells one press from the next
  Screen* stack_[Max]; int8_t depth_ = 0; bool started_ = false, swallow_ = false, dropOk_ = false, anyKey_ = false, onTop_ = false;
  Elapsed up_, idle_, alertMs_;
  float quiet_ = 0, untouched_ = Settle; int sent_ = -2;
  Wipe wipe_; Toast toast_;
  const char *alertTitle_ = nullptr, *alertLine_ = nullptr; Icon alertIcon_ = Icon::Warn;
  void answer();
  const char *askTitle_ = nullptr, *askText_ = nullptr, *answers_[2] = {}; void (*askRun_)(Shell&) = nullptr; int8_t answer_ = 0;
};

// One line of a settings page.
struct Setting {
  enum Type : uint8_t { Flag, Number, Choice, Time, Text, Action, Page, Info } type;
  const char* label; Icon icon;
  void* data;                              // bool*, int*, char* or Screen*
  int lo, hi, step; const char* unit; uint8_t decimals; bool secret;
  const char* const* names;
  void (*run)(Shell&); const char* warning;
  const char* shown;                       // the value of a page row, read on every draw

  static Setting flag(const char* l, Icon i, bool* v);
  static Setting number(const char* l, Icon i, int* v, int lo, int hi, int step = 1, const char* unit = nullptr, uint8_t decimals = 0);
  static Setting choice(const char* l, Icon i, int* v, const char* const* names, int count);
  static Setting time(const char* l, Icon i, int* minutes);                       // minutes since midnight
  static Setting text(const char* l, Icon i, char* buf, int size, bool secret = false);   // size up to 65
  static Setting action(const char* l, Icon i, void (*run)(Shell&), const char* warning = nullptr);   // a warning asks for a hold
  static Setting page(const char* l, Icon i, Screen& s, const char* value = nullptr);
  static Setting info(const char* l, Icon i, const char* value);
};
// A complete settings page: the list, and the right editor for every type.
class Form : public Screen {
 public:
  static constexpr int MaxRows = 20;
  const char* title;
  const char* holdText = "Hold to confirm";
  void (*changed)(Shell&, const Setting&) = nullptr;       // after a value was changed; save it here
  Form(const char* title, const Setting* s, int count) : title(title), s_(s), n_(count < MaxRows ? count : MaxRows) {}
  void enter(Shell&) override { list_.reset(); edit_ = -1; }
  void input(Shell& s) override;
  void draw(Shell& s) override;
 private:
  void open(Shell& s);
  void close(Shell& s, bool save);
  const Setting* s_; int n_, edit_ = -1, v_ = 0; float shown_ = 0;
  List list_, options_; Hold hold_; TextEntry text_; FieldEntry fields_; Field hm_[2]; char tmp_[65];
};
}  // namespace tenbyo
