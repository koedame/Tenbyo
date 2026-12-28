// SPDX-License-Identifier: MIT
#include "TenbyoShell.h"
#include <string.h>

namespace tenbyo {
void Screen::input(Shell& s) { if (s.keys.back) s.pop(); }
void Screen::guard(Shell& s, float ms) { drift(s.c, ms, "..."); }

void Shell::push(Screen& s) {
  if (depth_ + 1 >= Max) return;
  wipe_.begin(c, false);
  stack_[++depth_] = &s;
  s.enter(*this);
}
void Shell::pop() {
  if (depth_ == 0) return;
  wipe_.begin(c, true);
  stack_[--depth_]->resume(*this);
}
void Shell::home() {
  if (depth_ == 0) return;
  wipe_.begin(c, true);
  depth_ = 0;
  stack_[0]->resume(*this);
}
void Shell::toast(const char* t, Icon i, bool onTop) { toast_.show(t, i); onTop_ = onTop; if (cue) cue(Cue::Toast); }
void Shell::alert(const char* t, const char* l, Icon i, bool anyKey) {
  alertTitle_ = t; alertLine_ = l; alertIcon_ = i; alertMs_.reset(); idle_.reset(); anyKey_ = anyKey;
  if (keys.waiting_) untouched_ = 0;
  if (cue) cue(Cue::Alert);
}
void Shell::ask(const char* title, const char* text, const char* no, const char* yes, void (*run)(Shell&)) {
  askTitle_ = title; askText_ = text; answers_[0] = no; answers_[1] = yes; askRun_ = run; answer_ = 0; idle_.reset();
}
void Shell::answer() {
  if (keys.step) answer_ = (answer_ + keys.step) & 1;
  if (!keys.ok && !keys.back) return;
  askText_ = nullptr;
  if (!keys.back && answer_ && askRun_) askRun_(*this);
}
void Shell::level(Icon i, int v, int lo, int hi, const char* unit, uint8_t dec) { toast_.level(i, v, lo, hi, unit, dec); onTop_ = false; }
Power Shell::power() const {
  if (alertTitle_) return Power::Active;
  if (offMs && idle_.ms >= offMs) return Power::Off;
  if (guardMs && idle_.ms >= guardMs) return Power::Guard;
  if (dimMs && idle_.ms >= dimMs) return Power::Dim;
  return Power::Active;
}
void Shell::frame(float d) {
  dt = d; up_.add(d); ms = (float)up_.ms;
  if (!started_) { started_ = true; stack_[0]->enter(*this); }
  const bool touched = keys.any || keys.step || keys.ok || keys.back;
  if (touched) {
    if (power() >= Power::Guard) { swallow_ = true; quiet_ = 0; }   // the waking press does nothing else
    idle_.reset();
  } else idle_.add(d);
  const bool fresh = touched && untouched_ >= Settle;   // not a button still down, nor the late tap of a single button
  untouched_ = touched ? 0 : untouched_ + d;
  if (dropOk_) { keys.ok = false; dropOk_ = keys.okHeld; }
  if (swallow_) {
    if (touched) quiet_ = 0; else if ((quiet_ += d) > Settle) swallow_ = false;
    keys.swallow();
  }
  if (cue) { if (keys.step) cue(Cue::Move); if (keys.ok) cue(Cue::Ok); if (keys.back) cue(Cue::Back); }
  const Power p = power();
  if (alertTitle_) {
    alertMs_.add(d);
    if (anyKey_ ? fresh && !keys.chord : keys.ok || keys.back) {
      alertTitle_ = nullptr;
      if (anyKey_) { swallow_ = true; quiet_ = 0; keys.swallow(); }   // OK and a single button report after the press
    }
  }
  else if (p < Power::Guard) {
    if (askText_) answer();
    else {
      const int depth = depth_;
      const Screen* screen = stack_[depth_];
      top().input(*this);
      const bool opened = depth_ != depth || stack_[depth_] != screen || alertTitle_ || askText_;
      if (keys.okDown && opened) { swallow_ = true; quiet_ = 0; }
      else if (keys.okHeld && opened) dropOk_ = true;
    }
  }
  c.clear(); c.unclip();
  if (alertTitle_) {
    alarm(c, alertIcon_, alertTitle_, alertLine_, alertMs_.wrapped());
    if (onTop_) toast_.draw(c, d);
    return;
  }
  if (p == Power::Off) return;
  if (p == Power::Guard) { stack_[0]->guard(*this, idle_.pingPong()); return; }
  if (askText_) { header(c, askTitle_, status); dialog(c, askText_, answers_, 2, answer_); } else top().draw(*this);
  c.unclip();
  toast_.draw(c, d);
  wipe_.apply(c, d);
}

// ---- Settings --------------------------------------------------------------
static Setting make(Setting::Type t, const char* l, Icon i, void* d) {
  Setting s; s.type = t; s.label = l; s.icon = i; s.data = d; s.lo = 0; s.hi = 0; s.step = 1; s.unit = nullptr;
  s.decimals = 0; s.secret = false; s.names = nullptr; s.run = nullptr; s.warning = nullptr; s.shown = nullptr;
  return s;
}
Setting Setting::flag(const char* l, Icon i, bool* v) { return make(Flag, l, i, v); }
Setting Setting::number(const char* l, Icon i, int* v, int lo, int hi, int step, const char* u, uint8_t dec) {
  Setting s = make(Number, l, i, v); s.lo = lo; s.hi = hi; s.step = step; s.unit = u; s.decimals = dec; return s;
}
Setting Setting::choice(const char* l, Icon i, int* v, const char* const* n, int count) { Setting s = make(Choice, l, i, v); s.names = n; s.hi = count; return s; }
Setting Setting::time(const char* l, Icon i, int* m) { return make(Time, l, i, m); }
Setting Setting::text(const char* l, Icon i, char* b, int size, bool secret) { Setting s = make(Text, l, i, b); s.hi = size; s.secret = secret; return s; }
Setting Setting::action(const char* l, Icon i, void (*run)(Shell&), const char* w) { Setting s = make(Action, l, i, nullptr); s.run = run; s.warning = w; return s; }
Setting Setting::page(const char* l, Icon i, Screen& p, const char* v) { Setting s = make(Page, l, i, &p); s.shown = v; return s; }
Setting Setting::info(const char* l, Icon i, const char* v) { return make(Info, l, i, const_cast<char*>(v)); }

void Form::open(Shell& sh) {
  const Setting& s = s_[list_.sel];
  switch (s.type) {
    case Setting::Flag: *(bool*)s.data = !*(bool*)s.data; if (changed) changed(sh, s); return;
    case Setting::Number: v_ = *(int*)s.data; shown_ = v_; break;
    case Setting::Choice: options_.reset(*(int*)s.data); break;
    case Setting::Time: { int m = *(int*)s.data; hm_[0] = {(int16_t)(m / 60), 0, 23, 2}; hm_[1] = {(int16_t)(m % 60), 0, 59, 2}; fields_.begin(hm_, 2, ":"); break; }
    case Setting::Text: {
      int cap = s.hi < (int)sizeof tmp_ ? s.hi : (int)sizeof tmp_;
      strncpy(tmp_, (const char*)s.data, cap - 1); tmp_[cap - 1] = 0;
      text_.begin(tmp_, cap, s.secret); break;
    }
    case Setting::Action: if (!s.warning) { s.run(sh); return; } hold_.reset(); break;
    case Setting::Page: sh.push(*(Screen*)s.data); return;
    case Setting::Info: return;
  }
  edit_ = list_.sel;
}
void Form::close(Shell& sh, bool save) {
  const Setting& s = s_[edit_];
  edit_ = -1;
  if (!save) return;
  switch (s.type) {
    case Setting::Number: *(int*)s.data = v_; break;
    case Setting::Choice: *(int*)s.data = options_.sel; break;
    case Setting::Time: *(int*)s.data = hm_[0].v * 60 + hm_[1].v; break;
    case Setting::Text: strcpy((char*)s.data, tmp_); break;
    default: return;
  }
  if (changed) changed(sh, s);
}
void Form::input(Shell& sh) {
  const Keys& k = sh.keys;
  if (edit_ < 0) {
    if (k.step) list_.move(k.step, n_);
    if (k.back) sh.pop(); else if (k.ok && n_ > 0) open(sh);
    return;
  }
  const Setting& s = s_[edit_];
  Entry e = k.back ? Entry::Cancelled : k.ok ? Entry::Done : Entry::Editing;
  switch (s.type) {
    case Setting::Number:
      if (k.upOnly && k.value > 0 && v_ >= s.hi) v_ = s.lo;   // one button cannot go down: past the top is the bottom
      else { v_ += k.value * s.step; if (v_ < s.lo) v_ = s.lo; if (v_ > s.hi) v_ = s.hi; }
      break;
    case Setting::Choice: options_.move(k.step, s.hi); break;
    case Setting::Time: e = fields_.update(k); break;
    case Setting::Text: e = text_.update(k); break;
    case Setting::Action:                                  // holding must not count as Back
      e = k.step || (k.back && !k.okHeld) ? Entry::Cancelled : Entry::Editing;   // the Back of a long press comes with OK still held
      if (hold_.update(k.okHeld, sh.dt)) { edit_ = -1; sh.dropOk_ = true; s.run(sh); return; }
      break;
    default: break;
  }
  if (e != Entry::Editing) close(sh, e == Entry::Done);
}
void Form::draw(Shell& sh) {
  Canvas& c = sh.c;
  if (edit_ >= 0) {
    const Setting& s = s_[edit_];
    header(c, s.label, sh.status, s.icon);
    switch (s.type) {
      case Setting::Number: shown_ = approach(shown_, v_, sh.dt, 60); ruler(c, shown_, s.lo, s.hi, s.step, s.unit, s.decimals); break;
      case Setting::Choice: {
        options_.draw(c, [](int i, const void* p) { const Setting& t = *static_cast<const Setting*>(p); return Item(t.names[i]).radio(i == *(int*)t.data); }, &s, s.hi, sh.dt); break;
      }
      case Setting::Time: fields_.draw(c, sh.dt); break;
      case Setting::Text: text_.draw(c, sh.dt); break;
      case Setting::Action: hold_.draw(c, s.warning, nullptr, holdText); break;
      default: break;
    }
    return;
  }
  Item it[MaxRows]; char t[MaxRows][24];
  for (int i = 0; i < n_; i++) {
    const Setting& s = s_[i];
    const char* v = nullptr;
    switch (s.type) {
      case Setting::Flag: it[i] = Item(s.label, s.icon, (const bool*)s.data); continue;
      case Setting::Number: { char* e = format(*(int*)s.data, s.decimals, t[i]); if (s.unit && strlen(s.unit) < 9) append(e, s.unit, t[i] + sizeof t[i]); v = t[i]; break; }
      case Setting::Choice: { int k = *(int*)s.data; v = k >= 0 && k < s.hi ? s.names[k] : "-"; break; }
      case Setting::Time: { int m = *(int*)s.data; formatTime(m, t[i]); if (m >= 3600) formatTime(0, t[i]); v = t[i]; break; }
      case Setting::Text: v = s.secret ? (*(const char*)s.data ? "****" : "-") : nullptr; if (!s.secret) { const char* d = (const char*)s.data; v = textWidth(d) <= 48 ? d : "..."; } break;
      case Setting::Info: v = (const char*)s.data; break;
      case Setting::Action: break;
      case Setting::Page: it[i] = Item(s.label, s.icon, s.shown).sub(); continue;
    }
    it[i] = Item(s.label, s.icon, v);
  }
  header(c, title, sh.status);
  list_.draw(c, it, n_, sh.dt);
}
}  // namespace tenbyo
