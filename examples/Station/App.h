// A complete small product: a desk sensor with Wi-Fi setup, timer, settings, PIN lock and logs.
// All measurements, networks and results are simulated. Works with every input mode.
#pragma once
#include <TenbyoQR.h>
#include <TenbyoShell.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
using namespace tenbyo;

namespace station {
extern bool japanese;                                      // needs an extra font
inline const char* T(const char* en, const char* ja) { return japanese ? ja : en; }

struct Data {
  int clock = 9 * 3600 + 41 * 60, temp = 235, hum = 46, co2 = 640;   // temp has one implied decimal
  int volume = 6, unit = 0, report = 7 * 60 + 30, pin = 0; bool upload = true, online = false;
  char name[17] = "desk-01", pass[33] = "";
  uint8_t hist[3][32]; float acc = 0; Log log;
  Data() { for (int k = 0; k < 3; k++) for (int i = 0; i < 32; i++) hist[k][i] = (uint8_t)(110 + 50 * sinf(i * .3f + k * 2) + 25 * sinf(i * .8f + k)); }
  void tick(float dt) {
    acc += dt;
    if (acc < 1000) return;
    acc -= 1000; clock = (clock + 1) % 86400;
    float t = clock * .12f;
    for (int k = 0; k < 3; k++) { memmove(hist[k], hist[k] + 1, 31); hist[k][31] = (uint8_t)(120 + 60 * sinf(t + k * 2) + 25 * sinf(t * 2.7f + k)); }
    temp = 210 + hist[0][31] / 5; hum = 35 + hist[1][31] / 10; co2 = 450 + hist[2][31] * 2;
  }
};
extern Data data;

class Measure : public Screen {
  int page_ = 0;
  void input(Shell& s) override { if (s.keys.step) page_ = ((page_ + s.keys.step) % 3 + 3) % 3; if (s.keys.back) s.pop(); }
  void draw(Shell& s) override {
    const char* name[] = {T("Temperature", "気温"), T("Humidity", "湿度"), T("CO2", "CO2濃度")};
    header(s.c, name[page_], page_ == 2 && data.co2 > 800 ? T("Air out", "換気") : T("Good", "良好"), page_ == 0 ? Icon::Temp : page_ == 1 ? Icon::Drop : Icon::Leaf);
    if (page_ == 0) readout(s.c, 1, 18, data.unit ? data.temp * 9 / 5 + 320 : data.temp, data.unit ? "℉" : "℃", font::numL, 1);
    else readout(s.c, 1, 18, page_ == 1 ? data.hum : data.co2, page_ == 1 ? "%" : "ppm");
    if (page_ == 1) gauge(s.c, 1, 49, 126, data.hum / 100.0f, .4f, .6f);
    else if (page_ == 0) spark(s.c, 1, 49, 125, 14, data.hist[0], 32);
    else bars(s.c, 1, 48, 126, 15, data.hist[2], 32, 31);
    pager(s.c, 42, page_, 3);
  }
};

class Timer : public Screen {
  Field f_[2]; FieldEntry entry_; bool set_ = true, run_ = false; float left_ = 0, total_ = 1;
  void enter(Shell&) override { if (set_) { f_[0] = {3, 0, 99, 2}; f_[1] = {0, 0, 59, 2}; entry_.begin(f_, 2, ":"); } }
  void input(Shell& s) override {
    if (set_) {
      Entry e = entry_.update(s.keys);
      if (e == Entry::Cancelled) s.pop();
      if (e == Entry::Done) { total_ = left_ = (f_[0].v * 60 + f_[1].v) * 1000.0f; if (total_ > 0) { set_ = false; run_ = true; } else entry_.begin(f_, 2, ":"); }
      return;
    }
    if (s.keys.ok) run_ = !run_;
    if (s.keys.back) { if (run_) s.pop(); else { set_ = true; entry_.begin(f_, 2, ":"); } }   // keeps running
  }
  void draw(Shell& s) override {
    if (set_) { header(s.c, T("Timer", "タイマー"), T("OK: next", "OKで次へ"), Icon::Alarm); entry_.draw(s.c, s.dt); return; }
    header(s.c, T("Timer", "タイマー"), run_ ? T("Running", "計測中") : T("Paused", "一時停止"), run_ ? Icon::Play : Icon::Pause);
    char t[14]; formatTime((int32_t)((left_ + 999) / 1000), t);
    s.c.textC(65, 20, t, font::numL);
    meter(s.c, 1, 55, 126, 18, left_ / total_);
  }
 public:
  void tick(Shell& s, float dt) {                          // keeps running on other screens
    if (!run_) return;
    left_ -= dt; s.wake();
    if (left_ <= 0) { run_ = false; set_ = true; entry_.begin(f_, 2, ":"); s.alert(T("Time is up", "時間です"), T("Press OK to stop", "OKで止める"), Icon::Alarm); }
  }
};

class Wifi : public Screen {
  enum { SCAN, PICK, PASS, JOIN } at_ = SCAN; float t_ = 0; List list_; TextEntry text_; char pass_[33];
  static const char* ssid(int i) { return i == 0 ? T("Workshop upstairs access point", "2階の作業部屋アクセスポイント") : i == 1 ? "home-2g" : "guest"; }
  void enter(Shell&) override { at_ = SCAN; t_ = 0; list_.reset(); }
  void input(Shell& s) override {
    t_ += s.dt;
    switch (at_) {
      case SCAN: if (t_ > 1800) at_ = PICK; if (s.keys.back) s.pop(); break;
      case PICK:
        if (s.keys.step) list_.move(s.keys.step, 3);
        if (s.keys.back) s.pop();
        else if (s.keys.ok) { if (list_.sel == 2) { at_ = JOIN; t_ = 0; } else { pass_[0] = 0; text_.begin(pass_, sizeof pass_, true); at_ = PASS; } }
        break;
      case PASS: {
        Entry e = text_.update(s.keys);
        if (e == Entry::Cancelled) at_ = PICK;
        if (e == Entry::Done) { if (strlen(pass_) < 8) s.toast(T("8 letters or more", "8文字以上必要です"), Icon::Warn); else { at_ = JOIN; t_ = 0; } }
        break;
      }
      case JOIN:
        if (t_ > 2400) { data.online = true; data.log.add("wifi: connected"); s.toast(T("Connected", "接続しました"), Icon::Wifi); s.pop(); }
        else if (s.keys.back) at_ = PICK;
        break;
    }
  }
  void draw(Shell& s) override {
    Canvas& c = s.c;
    if (at_ == SCAN) { header(c, "Wi-Fi"); busy(c, T("Searching", "探しています"), t_); return; }
    if (at_ == PASS) { header(c, T("Password", "パスワード"), nullptr, Icon::Key); text_.draw(c, s.dt); return; }
    if (at_ == JOIN) { header(c, "Wi-Fi"); busy(c, T("Connecting", "接続しています"), t_, list_.sel ? ssid(list_.sel) : nullptr); return; }
    const Item m[] = {{ssid(0), Icon::Lock, "-48"}, {ssid(1), Icon::Lock, "-60"}, {ssid(2), Icon::Unlock, "-71"}};
    header(c, "Wi-Fi", "dBm"); list_.draw(c, m, 3, s.dt);
  }
};

class Phone : public Screen {
  QR qr_;
  void enter(Shell&) override { char w[54]; wifiText(w, sizeof w, data.name, "pixel-0096"); if (!qr_.make(w)) qr_.make("Tenbyo"); }
  void draw(Shell& s) override {
    qr_.draw(s.c, 64); s.c.icon(1, 3, Icon::Link, Ink::On, 2);
    s.c.text(1, 24, T("Scan with", "スマホで")); s.c.text(1, 36, T("your phone", "読み取る")); s.c.clip(0, 50, 62, 14); s.c.text(1, 51, data.name); s.c.unclip();
  }
};

class Logs : public Screen {
  void input(Shell& s) override { data.log.move(s.keys.step); if (s.keys.back) s.pop(); }
  void draw(Shell& s) override { header(s.c, T("Log", "ログ"), nullptr, Icon::Menu); data.log.draw(s.c); }
};
class Help : public Screen {
  Message m_;
  void enter(Shell&) override { m_.reset(); }
  void input(Shell& s) override { m_.move(s.keys.step); if (s.keys.back) s.pop(); }
  void draw(Shell& s) override {
    header(s.c, T("Help", "使い方"), nullptr, Icon::Info);
    m_.draw(s.c, T("This demo runs on Tenbyo. Pick a page on the home screen. Set the timer and leave the page: it keeps running and calls you back. All values are simulated.",
                   "Tenbyoだけで作った画面の見本です。ホームで機能を選びます。タイマーは別の画面へ移っても動き続け、時間になると知らせます。計測値と通信はすべて模擬です。"), s.dt);
  }
};
// A keypad lock in front of the settings. The code of this demo is 0000 until it is changed.
class Gate : public Screen {
  Field f_[4]; FieldEntry e_; Screen& next_; const bool set_;
  void begin() { for (Field& f : f_) f = {0, 0, 9, 1}; e_.begin(f_, 4, "   ", !set_); }
  void enter(Shell&) override { begin(); }
  void resume(Shell& s) override { (void)s; begin(); }
  void input(Shell& s) override {
    Entry e = e_.update(s.keys);
    if (e == Entry::Cancelled) s.pop();
    if (e != Entry::Done) return;
    int v = 0; for (Field& f : f_) v = v * 10 + f.v;
    if (set_) { data.pin = v; s.toast(T("PIN changed", "暗証番号を変更"), Icon::Lock); s.pop(); }
    else if (v == data.pin) { s.pop(); s.push(next_); }
    else { s.toast(T("Wrong PIN", "番号が違います"), Icon::Cross); begin(); }
  }
  void draw(Shell& s) override { header(s.c, set_ ? T("New PIN", "新しい番号") : T("PIN", "暗証番号"), set_ || data.pin ? nullptr : "0000", Icon::Lock); e_.draw(s.c, s.dt); }
 public:
  Gate(Screen& next, bool set) : next_(next), set_(set) {}
};

inline void factoryReset(Shell& s) {
  strcpy(data.name, "desk-01"); data.volume = 6; data.unit = 0; data.report = 450; data.upload = true; data.online = false; data.pin = 0;
  data.log.add("factory reset"); s.home(); s.toast(T("Reset done", "初期化しました"), Icon::Refresh);
}
inline void saved(Shell& s, const Setting&) { data.log.add("settings saved"); s.toast(T("Saved", "保存しました")); }

// The settings table is rebuilt on entry, so that it follows the language.
class Prefs : public Screen {
  Setting t_[8]; Form form_; Gate newPin_; const char* units_[2];
  void build() {
    units_[0] = "℃"; units_[1] = "℉";
    t_[0] = Setting::text(T("Name", "名前"), Icon::Pin, data.name, sizeof data.name);
    t_[1] = Setting::number(T("Volume", "音量"), Icon::Speaker, &data.volume, 0, 10);
    t_[2] = Setting::choice(T("Unit", "単位"), Icon::Temp, &data.unit, units_, 2);
    t_[3] = Setting::time(T("Report", "通知時刻"), Icon::Bell, &data.report);
    t_[4] = Setting::flag(T("Upload", "自動送信"), Icon::Upload, &data.upload);
    t_[5] = Setting::page(T("Change PIN", "番号変更"), Icon::Lock, newPin_);
    t_[6] = Setting::action(T("Factory reset", "初期化"), Icon::Trash, factoryReset, T("Settings will be lost.", "設定がすべて消えます"));
    t_[7] = Setting::info(T("Version", "バージョン"), Icon::Chip, TENBYO_VERSION);
    form_.title = T("Settings", "設定"); form_.holdText = T("Hold to reset", "長押しで初期化"); form_.changed = saved;
  }
  void enter(Shell& s) override { build(); form_.enter(s); }
  void input(Shell& s) override { form_.input(s); }
  void draw(Shell& s) override { build(); form_.draw(s); }
 public:
  Prefs() : form_("", t_, 8), newPin_(*this, true) { for (Setting& s : t_) s = Setting::info("", Icon::None, ""); }
};

class Home : public Screen {
  Carousel menu_; Measure measure_; Wifi wifi_; Phone phone_; Logs logs_; Help help_; Prefs prefs_; Gate gate_;
  static constexpr int N = 7;
  void input(Shell& s) override {
    if (s.keys.step) menu_.move(s.keys.step, N);
    Screen* to[N] = {&measure_, &timer, &wifi_, &gate_, &phone_, &logs_, &help_};
    if (s.keys.ok) s.push(*to[menu_.sel]);
  }
  void draw(Shell& s) override {
    char t[14]; hhmm(t);
    header(s.c, t, Status(nullptr, 82, data.online ? 4 : 0));
    const Item m[N] = {{T("Measure", "計測"), Icon::Chart}, {T("Timer", "タイマー"), Icon::Alarm}, {"Wi-Fi", Icon::Wifi}, {T("Settings", "設定"), Icon::Gear},
                       {T("Phone", "スマホ連携"), Icon::Link}, {T("Log", "ログ"), Icon::Menu}, {T("Help", "使い方"), Icon::Info}};
    menu_.draw(s.c, m, N, s.dt);
  }
  void guard(Shell& s, float ms) override { char t[14]; hhmm(t); drift(s.c, ms, t, font::numM); }
  static void hhmm(char* t) { char* e = t; int h = data.clock / 3600, m = data.clock / 60 % 60; *e++ = '0' + h / 10; *e++ = '0' + h % 10; *e++ = ':'; *e++ = '0' + m / 10; *e++ = '0' + m % 10; *e = 0; }
 public:
  Timer timer;
  Home() : gate_(prefs_, false) {}
};

class App {
 public:
  Home home; Shell shell;
  App() : shell(home) { data.log.add("boot " TENBYO_VERSION); data.log.add("sensor: ok"); shell.guardMs = 30000; }
  void frame(float dt) { data.tick(dt); home.timer.tick(shell, dt); shell.frame(dt); }
};
}  // namespace station
