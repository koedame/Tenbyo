// Demo application: control panel of a small hot plate.
// The temperature is simulated and no heater is driven. Buzzer and key lock only toggle on screen.
#pragma once
#include <Tenbyo.h>
using namespace tenbyo;

class App {
 public:
  Canvas c;
  int bright = 4;                 // 1-5, passed to the panel contrast by the sketch
  bool japanese = false;          // needs ExtraFont.h
  enum Input { BUTTONS, ENCODER, SINGLE } input = BUTTONS;

  App() { for (auto& h : hist_) h = 20; }

  Keys keys;                      // call keys.buttons / encoder / single before frame()

  void frame(float dt) {
    if (keys.any || keys.step) {
      if (idle_.ms > IDLE && protect_) swallow_ = true;      // the press that wakes the screen does nothing else
      idle_.reset();
    } else idle_.add(dt);
    if (swallow_) {
      if (keys.any || keys.step) quiet_ = 0;
      else if ((quiet_ += dt) > 300) swallow_ = false;
      keys.swallow();
    }
    simulate(dt);
    int was = s_;
    handle(dt);
    if (s_ != was) wipe_.begin(c, rank(s_) < rank(was));
    c.clear();
    if (idle_.ms > IDLE && protect_) { drift(c, idle_.pingPong(), (int)temp_, "℃"); return; }
    draw(dt);
    toast_.draw(c, dt);
    wipe_.apply(c, dt);
  }

 private:
  const char* T(const char* en, const char* ja) const { return japanese ? ja : en; }
  const char* back() const { return input == SINGLE ? T("2 taps: back", "2回押しで戻る") : T("Hold: back", "長押しで戻る"); }
  const char* cancel() const {
    return input == BUTTONS ? T("Up: back", "▲▼で戻る") : input == ENCODER ? T("Turn: back", "回して戻る") : T("Tap: back", "短押しで戻る");
  }
  enum Screen { HOME, CURVE, MENU, TARGET, CONFIRM, SETTINGS, INFO };
  static constexpr uint32_t IDLE = 20000;    // ms until the burn-in guard starts
  static int rank(int s) { return s <= CURVE ? s : s == MENU ? 2 : 3; }

  int s_ = HOME, target_ = 240, edit_ = 240;
  float editV_ = 240, temp_ = 27, sec_ = 0, acc_ = 0, quiet_ = 0;
  Elapsed idle_;
  bool heating_ = false, swallow_ = false, buzzer_ = true, protect_ = true, lock_ = false;
  uint8_t hist_[43];
  List menu_, set_; Hold hold_; Toast toast_; Wipe wipe_;

  void go(Screen s) { s_ = s; hold_.reset(); }

  void simulate(float dt) {
    temp_ = temp_ + ((heating_ ? target_ : 27) - temp_) * dt / 9000;
    if (heating_) { sec_ += dt / 1000 * 6; if (sec_ > 300) { sec_ = 0; heating_ = false; toast_.show(T("Finished", "加熱が完了しました")); } }
    acc_ += dt;
    if (acc_ > 400) {
      acc_ = 0;
      for (int i = 0; i < 42; i++) hist_[i] = hist_[i + 1];
      hist_[42] = (uint8_t)(temp_ * 255 / 300);
    }
  }

  void handle(float dt) {
    const Keys& k_ = keys;
    const int d = k_.step;
    switch (s_) {
      case HOME: case CURVE:
        if (d) go(s_ == HOME ? CURVE : HOME);
        if (k_.ok) { menu_.reset(); go(MENU); }
        break;
      case MENU:
        if (d) menu_.move(d, 5);
        if (k_.back) go(HOME);
        else if (k_.ok) switch (menu_.sel) {
          case 0: go(CONFIRM); break;
          case 1: edit_ = target_; editV_ = target_; go(TARGET); break;
          case 2: go(CURVE); break;
          case 3: set_.reset(); go(SETTINGS); break;
          case 4: go(INFO); break;
        }
        break;
      case TARGET:
        edit_ += k_.value * 5;
        if (edit_ < 60) edit_ = 60;
        if (edit_ > 280) edit_ = input == SINGLE ? 60 : 280;   // one button can only go up
        if (k_.ok) { target_ = edit_; toast_.show(T("Target saved", "目標温度を変更")); go(MENU); }
        if (k_.back) go(MENU);
        break;
      case CONFIRM:
        if (d) go(MENU);
        if (hold_.update(k_.okHeld, dt)) {
          heating_ = !heating_; sec_ = 0;
          toast_.show(heating_ ? T("Start heating", "加熱を開始") : T("Stop heating", "加熱を停止"), heating_ ? Icon::Flame : Icon::Stop);
          go(HOME);
        }
        break;
      case SETTINGS:
        if (d) set_.move(d, 5);
        if (k_.back) go(MENU);
        if (k_.ok) switch (set_.sel) {
          case 0: buzzer_ = !buzzer_; break;
          case 1: bright = bright % 5 + 1; break;
          case 2: protect_ = !protect_; break;
          case 3: lock_ = !lock_; break;
          case 4: go(MENU); break;
        }
        break;
      case INFO:
        if (k_.ok || k_.back || d) go(MENU);
        break;
    }
  }

  void draw(float dt) {
    char t[16];
    switch (s_) {
      case HOME: {
        header(c, T("Hot plate", "ホットプレート"), heating_ ? T("Heating", "加熱中") : T("Idle", "待機"), heating_ ? Icon::Flame : Icon::Clock);
        readout(c, 1, 18, (int)(temp_ + 0.5f), "℃");
        c.text(76, 17, T("Target", "目標"));
        format(target_, 0, t);
        c.textR(127, 28, t, font::numM);
        spark(c, 1, 48, 125, 15, hist_, 43, target_ * 255 / 300);
        break;
      }
      case CURVE: {
        const Knot K[] = {{0, 25, ""}, {60, 150, T("Preheat", "予熱")}, {150, 180, T("Soak", "均熱")}, {200, 240, T("Reflow", "リフロー")}, {225, 240, T("Peak", "ピーク")}, {300, 60, T("Cool", "冷却")}};
        header(c, T("Profile", "プロファイル"), heating_ ? T("Heating", "加熱中") : T("Idle", "待機"), heating_ ? Icon::Flame : Icon::Clock);
        profile(c, K, 6, sec_, "℃");
        break;
      }
      case MENU: {
        header(c, T("Menu", "メニュー"), back());
        append(format(target_, 0, t), "℃");
        const Item m[] = {{heating_ ? T("Stop heating", "加熱を停止") : T("Start heating", "加熱を開始"), heating_ ? Icon::Stop : Icon::Play}, {T("Target", "目標温度"), Icon::Target, t},
                    {T("Profile", "プロファイル"), Icon::Curve}, {T("Settings", "設定"), Icon::Gear}, {T("About", "情報"), Icon::Info}};
        menu_.draw(c, m, 5, dt);
        break;
      }
      case TARGET:
        editV_ = approach(editV_, edit_, dt, 60);
        header(c, T("Target", "目標温度"), input == SINGLE ? T("Hold: save", "長押しで決定") : T("OK: save", "OKで決定"));
        ruler(c, editV_, 60, 280, 5, "℃");
        break;
      case CONFIRM:
        header(c, heating_ ? T("Stop heating", "加熱を停止") : T("Start heating", "加熱を開始"), cancel(), Icon::Warn);
        if (heating_) hold_.draw(c, T("Heating will stop.", "加熱を中断します"), T("Plate stays hot.", "余熱に注意してください"), T("Hold to stop", "長押しで停止"));
        else hold_.draw(c, T("Plate gets very hot.", "天板が高温になります"), T("Clear the area first.", "周囲に物がないか確認"), T("Hold to start", "長押しで開始"));
        break;
      case SETTINGS: {
        header(c, T("Settings", "設定"), back());
        t[0] = '0' + bright; t[1] = '/'; t[2] = '5'; t[3] = 0;
        const Item m[] = {{T("Buzzer", "ブザー"), Icon::Bell, &buzzer_}, {T("Brightness", "明るさ"), Icon::Sun, t}, {T("Burn-in guard", "焼き付き防止"), Icon::Drift, &protect_},
                    {T("Key lock", "キーロック"), Icon::Lock, &lock_}, {T("Back", "戻る")}};
        set_.draw(c, m, 5, dt);
        break;
      }
      case INFO:
        header(c, T("About", "情報"));
        c.text(1, 18, T("Tenbyo demo", "Tenbyo サンプル"));
        c.text(1, 32, T("Simulated values.", "温度は模擬値です"));
        c.text(1, 46, T("No heater is driven.", "ヒーターは制御しません"));
        break;
    }
  }
};
