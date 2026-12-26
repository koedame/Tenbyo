// One small looping demo per component. Used by Gallery.ino and by the web page in extras/web.
#pragma once
#include <Tenbyo.h>
#include <TenbyoEntry.h>
#include <TenbyoQR.h>
#include <math.h>
#include "Moon.h"
using namespace tenbyo;

class Demos {
 public:
  static constexpr int COUNT = 50;
  bool japanese = false;                   // needs an extra font, see extras/mkfont.py

  void draw(Canvas& c, int id, float t, float dt) {   // t: ms since the demo started
    c.clear();
    switch (id) {
      case 0:
        header(c, T("Wiring check", "配線チェック"), "3/8", Icon::Bolt);
        c.textC(64, 34, T("Title - Status - Icon", "題名・状態・アイコン"));
        break;
      case 1: {
        const Item m[] = {{"Wi-Fi", Icon::Bolt, T("On", "接続中")}, {T("Clock", "時刻合わせ"), Icon::Clock}, {T("Alerts", "通知音"), Icon::Bell},
          {T("Display", "表示"), Icon::Sun}, {T("Lock", "ロック"), Icon::Lock}, {T("Reset", "初期化"), Icon::Warn}, {T("About", "情報"), Icon::Info}};
        int s = (int)(t / 700) % 12;
        list_.sel = s < 7 ? s : 12 - s;
        header(c, T("List", "リスト"));
        list_.draw(c, m, 7, dt);
        break;
      }
      case 2: {
        a_ = (int)(t / 1200) & 1; b_ = !((int)(t / 1800) & 1);
        const Item m[] = {{T("Alerts", "通知音"), Icon::Bell, &a_}, {T("Auto off", "自動オフ"), Icon::Clock, &b_}, {T("Key lock", "キーロック"), Icon::Lock, &a_}};
        sw_.sel = (int)(t / 2400) % 3;
        header(c, T("Switches", "スイッチ"));
        sw_.draw(c, m, 3, dt);
        break;
      }
      case 3: {
        static const int g[] = {180, 185, 190, 195, 200, 260, 280, 275, 240, 200};
        ruler_ = approach(ruler_, g[(int)(t / 900) % 10], dt, 90);
        header(c, T("Ruler", "ルーラー"));
        ruler(c, ruler_, 60, 280, 5, "℃");
        break;
      }
      case 4: {
        uint8_t v[32];
        for (int i = 0; i < 32; i++) { float x = t / 900 + i * .28f; v[i] = (uint8_t)(128 + 70 * sinf(x) + 45 * sinf(x * 2.3f)); }
        header(c, T("Readout", "数値"), "CO2");
        readout(c, 1, 18, 420 + v[31] * 2, "ppm");
        spark(c, 1, 49, 125, 14, v, 32, 170);
        break;
      }
      case 5: {
        const Knot k[] = {{0, 25, ""}, {60, 150, T("Preheat", "予熱")}, {150, 180, T("Soak", "均熱")}, {200, 240, T("Reflow", "リフロー")},
                          {225, 240, T("Peak", "ピーク")}, {300, 60, T("Cool", "冷却")}};
        header(c, T("Profile", "曲線プログレス"));
        profile(c, k, 6, fmodf(t / 1000 * 25 + 170, 300), "℃");
        break;
      }
      case 6:
        header(c, T("Hold", "長押し確定"), nullptr, Icon::Warn);
        hold_.update(fmodf(t + 500, 2600) < 1000, dt);
        hold_.draw(c, T("Erase the log?", "記録を消去します"), T("This can't be undone.", "元に戻せません"), T("Hold to erase", "長押しで消去"));
        break;
      case 7: {
        int n = (int)((t + 1500) / 3000);
        if (n != toastN_) {
          toastN_ = n;
          if (n & 1) toast_.show(T("Saved", "保存しました"), Icon::Check, 1800); else toast_.show(T("Disconnected", "接続が切れました"), Icon::Warn, 1800);
        }
        header(c, T("Toast", "トースト"));
        c.text(1, 20, T("Slides in, then leaves.", "本文は隠れてよい"));
        c.text(1, 34, T("Uses the bottom 16px.", "下から16pxだけ使う"));
        toast_.draw(c, dt);
        break;
      }
      case 8:
        header(c, T("Meter", "メーター"));
        c.text(1, 18, T("Battery", "電池")); meter(c, 1, 30, 126, 6, tri(t, 6000));
        c.text(1, 41, T("Volume", "音量")); meter(c, 1, 54, 126, 14, tri(t + 1300, 4400));
        break;
      case 9: drift(c, t * 6, 264, "℃", 1); break;       // six times faster than real use
      case 10:
        for (int i = 0; i < 44; i++) {                     // three pages of icons
          int k = 1 + i + (int)(t / 2500) % 3 * 44;
          if (k < (int)Icon::Count) c.icon(5 + i % 11 * 11, 6 + i / 11 * 15, (Icon)k);
        }
        break;
      case 11:
        c.text(1, 0, "123", font::numL); c.text(66, 0, "45:67", font::numM);
        c.text(1, 32, T("Body 10px Abg 0123", "本文10px 温度Abg"));
        c.text(1, 48, "Small 8px Abc -5.0%", font::small);
        break;
      case 12: {
        const Item m[] = {{T("Climate", "温湿度"), Icon::Temp}, {T("Timer", "タイマー"), Icon::Alarm}, {T("Music", "音楽"), Icon::Music},
                          {T("Lights", "照明"), Icon::Bulb}, {T("Settings", "設定"), Icon::Gear}};
        header(c, "12:34", Status(nullptr, 80, 3));
        home_.sel = (int)(t / 1100) % 5;
        home_.draw(c, m, 5, dt);
        break;
      }
      case 13:
        header(c, T("Status", "状態"), Status("12:34", 15 + (int)(t / 90) % 85, (int)(t / 700) % 5, (int)(t / 3000) & 1));
        row(c, 0, T("Uptime", "稼働時間"), T("3d 4h", "3日4時間")); row(c, 1, T("Voltage", "電圧"), "3.31V");
        row(c, 2, T("Signal", "電波"), "-62dBm"); row(c, 3, "IP", "192.168.0.12");
        break;
      case 14: {
        const Item m[] = {{T("Workshop upstairs access point", "2階の作業部屋アクセスポイント"), Icon::Wifi, "-48"}, {"guest-5G", Icon::Wifi, "-71"},
                          {T("Add a network", "手動で追加"), Icon::Plus}};
        header(c, T("Long labels", "長い項目名"));
        long_.draw(c, m, 3, dt);
        break;
      }
      case 15: {
        Status s; s.busy = t;
        header(c, T("Busy", "処理中"), s);
        busy(c, T("Connecting", "接続しています"), t);
        break;
      }
      case 16:
        header(c, T("Message", "メッセージ"));
        if ((int)(t / 1100) != msgStep_) { msgStep_ = (int)(t / 1100); if (msgStep_ % 6 == 0) msg_.reset(); else msg_.move(1); }
        msg_.draw(c, T("The filter has been in use for 90 days. Turn the power off, open the rear cover and rinse the filter with water. Let it dry fully before you put it back.",
                       "フィルターの使用が90日を超えました。電源を切り、背面のカバーを開けて、フィルターを水で洗ってください。完全に乾いてから戻します。"), dt);
        break;
      case 17: {
        const char* a[] = {T("Eco", "節電"), T("Auto", "自動"), T("Max", "強")};
        const char* b[] = {T("Cancel", "やめる"), T("Start", "開始")};
        header(c, T("Choice", "選択"));
        choice(c, 21, a, 3, (int)(t / 900) % 3); choice(c, 44, b, 2, (int)(t / 1500) % 2);
        break;
      }
      case 18: alarm(c, Icon::Warn, T("Overheat", "過熱"), T("Heater is off", "ヒーターを止めました"), t); break;
      case 19: header(c, T("Records", "記録")); empty(c, Icon::Folder, T("No records yet", "記録はまだありません")); break;
      case 20:
        header(c, T("Hints", "操作ヒント")); c.textC(64, 22, T("Page content", "ページの内容"));
        pager(c, 42, (int)(t / 900) % 4, 4); softkeys(c, T("Back", "戻る"), nullptr, T("Next", "次へ"));
        break;
      case 21: {
        uint8_t v[12]; for (int i = 0; i < 12; i++) v[i] = (uint8_t)(140 + 100 * sinf(i * .9f) * cosf(i * .35f));
        int k = (int)(t / 600) % 12; char s[14]; append(format(v[k] / 10, 1, s), "kWh");
        header(c, T("Bars", "棒グラフ"), s); bars(c, 1, 20, 126, 43, v, 12, k);
        break;
      }
      case 22:
        header(c, T("Gauges", "ゲージ"));
        c.text(1, 17, T("In range", "適正範囲")); gauge(c, 1, 27, 126, tri(t, 5200), .35f, .65f);
        c.text(1, 42, T("Balance", "左右の偏り")); balance(c, 1, 54, 126, sinf(t / 1100));
        break;
      case 23: {
        static const char* const L[] = {"boot v0.4.0", "i2c: 0x3C ok", "wifi: join home-2g", "wifi: 192.168.0.12", "ntp: synced", "mqtt: connected", "pub temp=23.5", "pub co2=640"};
        int k = (int)(t / 500); if (k != logStep_) { logStep_ = k; log_.add(L[k % 8]); }
        header(c, T("Log", "ログ")); log_.draw(c);
        break;
      }
      case 24: case 25: case 26: {
        if (kind_ != id) {
          kind_ = id;
          if (id == 24) { f_[0] = {7, 0, 23, 2}; f_[1] = {28, 0, 59, 2}; fields_.begin(f_, 2, ":"); }
          if (id == 25) { f_[0] = {192, 0, 255, 3}; f_[1] = {168, 0, 255, 3}; f_[2] = {0, 0, 255, 3}; f_[3] = {10, 0, 255, 3}; fields_.begin(f_, 4, "..."); }
          if (id == 26) { for (int i = 0; i < 4; i++) f_[i] = {(int16_t)(i * 3 % 7), 0, 9, 1}; fields_.begin(f_, 4, "   ", true); }
          tick_ = 0;
        }
        Keys k; tick_ += dt;
        if (tick_ > 260) { tick_ = 0; n_++; if (n_ % 6 == 5) k.ok = true; else k.value = 1; }
        if (fields_.update(k) == Entry::Done) kind_ = -1;
        header(c, id == 24 ? T("Alarm time", "起床時刻") : id == 25 ? T("IP address", "IPアドレス") : T("PIN", "暗証番号"));
        fields_.draw(c, dt);
        break;
      }
      case 27: {
        static const int8_t go[] = {7, 7, -2, -8, -5, -2};   // h o m e, next set, finish
        if (textStep_ < 0) { textStep_ = 0; buf_[0] = 0; text_.begin(buf_, sizeof buf_); left_ = go[0]; }
        Keys k; tick2_ += dt;
        if (tick2_ > 110) {
          tick2_ = 0;
          if (left_) { k.step = left_ > 0 ? 1 : -1; left_ -= k.step; }
          else { k.ok = true; textStep_++; if (textStep_ > 5) textStep_ = -1; else left_ = go[textStep_]; }
        }
        text_.update(k);
        header(c, T("Text", "文字入力")); text_.draw(c, dt);
        break;
      }
      case 28:
        if (!qr_.size()) { char w[54]; wifiText(w, sizeof w, "Tenbyo", "pixel-0096"); qr_.make(w); }
        qr_.draw(c, 64);
        c.icon(1, 4, Icon::Wifi, Ink::On, 2); c.text(1, 26, T("Scan to", "読み取って")); c.text(1, 38, T("connect", "接続"));
        break;
      case 29: c.image(76, 8, MOON_W, MOON_H, MOON); c.text(1, 20, T("Moon age", "月齢")); readout(c, 1, 34, 156, nullptr, font::numM, 1); break;
      case 30: {
        const int k = (int)(t / 1500) % 4;
        char age[14]; formatAge(720 + (int)(t / 1000), age);
        const Reading r[] = {
          {Icon::Temp, T("Temp", "温度"), k == 1 ? 312 : 236, "℃", 1, k == 1 ? Reading::State::Alert : k == 2 ? Reading::State::Stale : Reading::State::Ok},
          {Icon::Drop, T("Humidity", "湿度"), k == 3 ? NoValue : 48, "%", 0, k == 2 ? Reading::State::Stale : Reading::State::Ok},
          {Icon::Cloud, T("Pressure", "気圧"), 1013, "hPa", 0, k == 2 ? Reading::State::Stale : Reading::State::Ok}};
        header(c, T("Tiles", "タイル"), k == 2 ? age : nullptr);
        tiles(c, r, 2 + (int)(t / 6000) % 2);
        break;
      }
      case 31: {
        int32_t v[48]; bool gap = false;
        for (int i = 0; i < 48; i++) {
          const float x = t / 1400 + i * .16f;
          const bool unplugged = (int)(x * 6.25f) % 240 >= 232;
          v[i] = unplugged ? NoValue : (int32_t)(214 + 42 * sinf(x) + 16 * sinf(x * 2.7f));
          gap |= unplugged;
        }
        char s[14]; append(format(v[47], 1, s), "℃");
        header(c, gap ? T("Gap: sensor off", "途切れ: 未接続") : T("Trend 24h", "24時間の推移"), s);
        trend(c, 0, 18, 128, 45, v, 48, 1, 240);
        break;
      }
      case 32:
        header(c, T("Progress", "進み具合"));
        progress(c, T("Updating", "更新しています"), fmodf(t, 5000) / 4500, T("Keep the power on", "電源を切らないでください"));
        break;
      case 33: {
        const char* s[] = {T("Join Wi-Fi", "Wi-Fiに接続"), T("Set the clock", "時刻合わせ"), T("Find sensors", "センサーを探す"), T("Sign in", "サインイン"), T("Send a test", "送信テスト")};
        const int k = (int)(t / 900) % 8;
        header(c, T("Checklist", "手順"), k == 6 ? T("Failed", "失敗") : nullptr);
        checklist(c, s, 5, k < 5 ? k : k == 5 ? 5 : 3, t, k == 6);
        break;
      }
      case 34: {
        static const Icon stops[] = {Icon::Chip, Icon::Wifi, Icon::Cloud};
        const int cut = (int)(t / 2000) % 3 - 1;
        header(c, T("Route", "接続の経路"));
        route(c, 22, stops, 3, t, cut);
        c.textC(64, 47, cut < 0 ? T("All connected", "すべて接続中") : cut ? T("No internet", "インターネット未接続") : T("No Wi-Fi", "Wi-Fi未接続"));
        break;
      }
      case 35:
        header(c, T("Code", "コード表示"));
        code(c, "A7K2 M9PX", T("Enter this in the app", "アプリに入力してください"), 600 - (int)(t / 1000) % 600);
        break;
      case 36: {
        const Item m[] = {Item(T("Temperature", "温度"), Icon::Temp).check(true), Item(T("Humidity", "湿度"), Icon::Drop).check((int)(t / 1400) & 1),
                          Item(T("Pressure", "気圧"), Icon::Cloud).check(false), Item(T("Battery", "電池"), Icon::Bolt).check(true)};
        checks_.sel = 1;
        header(c, T("Record", "記録する項目"));
        checks_.draw(c, m, 4, dt);
        break;
      }
      case 37: {
        const char* a[] = {T("Cancel", "やめる"), T("Turn off", "切る")};
        header(c, T("Dialog", "確認"));
        dialog(c, T("Turn off Wi-Fi? Readings stay on this device until it is back on.", "Wi-Fiを切りますか？\n記録は本体に残ります。"), a, 2, (int)(t / 1500) % 2);
        break;
      }
      case 38: {
        const int s = (int)(t / 1000) % 16; const bool paused = s >= 9 && s < 12;
        header(c, T("Countdown", "残り時間"));
        countdown(c, 312 - (s < 9 ? s : s < 12 ? 9 : s - 3), 480, paused);
        break;
      }
      case 39: {
        static const int8_t v[] = {4, 5, 6, 7, 8, 7, 6, 5};
        const int n = (int)(t / 300) % 14;
        header(c, T("Level", "調整中の値"), "12:34");
        readout(c, 1, 19, 236, "℃", font::numL, 1);
        if (n != levelN_ && n < 8) toast_.level(Icon::Speaker, v[n], 0, 10);
        levelN_ = n;
        toast_.draw(c, dt);
        break;
      }
      case 40: {
        const bool ring = (int)(t / 3000) & 1;
        const Amount a[] = {{T("Heat", "暖房"), 52}, {T("Water", "給湯"), 27}, {T("Light", "照明"), 13}, {T("Other", "他"), 8}};
        header(c, T("Use by type", "電力の内訳"), ring ? nullptr : "8.4kWh");
        pie(c, a, 4, ring ? "8.4" : nullptr);
        break;
      }
      case 41: {
        static const int8_t shift[] = {0, 12, -8, 20, 34, 9, -14};
        int32_t v[24];
        for (int d = 0; d < 7 && !spread_[6].label; d++) {
          for (int i = 0; i < 24; i++) v[i] = 214 + shift[d] + (int32_t)((18 + 3 * d) * sinf(i * .26f + d) + 9 * sinf(i * 2.1f + d * d));
          spread_[d] = Quartiles::of(day(d), v, 24);
        }
        for (int d = 0; d < 7; d++) spread_[d].label = day(d);
        header(c, T("Spread by day", "日ごとのばらつき"), "℃");
        boxes(c, 0, 17, 128, 47, spread_, 7, 1);
        break;
      }
      case 42: {
        const int k = (int)(t / 1600) % 3;
        const Amount a[] = {{T("Living", "居間"), 412 + 9 * k}, {T("Kitchen", "台所"), 286 - 12 * k}, {T("Office", "書斎"), 143 + 21 * k}, {T("Hall", "廊下"), 18}};
        header(c, T("Power by room", "部屋別の電力"), "W");
        hbars(c, a, 4);
        break;
      }
      case 43: {
        static const int16_t lo[] = {31, 44, 52, 28, -12, -25, 8}, hi[] = {112, 138, 151, 97, 64, 48, 89};
        Range r[7]; const int sel = (int)(t / 1100) % 7;
        for (int d = 0; d < 7; d++) r[d] = {day(d), lo[d], hi[d]};
        char s[30]; append(format(hi[sel], 1, append(format(lo[sel], 1, s), "/")), "℃");
        header(c, T("Low/high", "最低/最高"), s);
        ranges(c, 0, 17, 128, 47, r, 7, 1, sel);
        break;
      }
      case 44: {
        int32_t in[48], out[48];
        for (int i = 0; i < 48; i++) {
          const float x = t / 1800 + i * .13f;
          in[i] = (int32_t)(221 + 12 * sinf(x) + 4 * sinf(x * 3.1f)); out[i] = (int32_t)(134 + 58 * sinf(x - .7f));
        }
        header(c, T("Temperature", "気温"), "℃");
        compare(c, 0, 17, 128, 47, in, out, 48, 1, T("Indoor", "室内"), T("Outdoor", "室外"));
        break;
      }
      case 45: {
        int32_t x[40], y[40]; const int n = 1 + (int)(t / 120) % 60;
        for (int i = 0; i < 40; i++) { x[i] = 180 + (i * 37) % 140; y[i] = 72 - (x[i] - 180) / 4 + (int32_t)(7 * sinf(i * 2.4f)); }
        header(c, T("℃ and %", "温度と湿度"), T("40 points", "40点"));
        scatter(c, 0, 17, 128, 47, x, y, n < 40 ? n : 40, 1);
        break;
      }
      case 46: {
        uint8_t v[7 * 24];
        for (int d = 0; d < 7; d++) for (int h = 0; h < 24; h++) {
          const float morning = expf(-(h - 7.5f) * (h - 7.5f) / 5), evening = expf(-(h - 19.f) * (h - 19.f) / 9), noon = d > 4 ? expf(-(h - 13.f) * (h - 13.f) / 12) : 0;
          const float sum = .75f * morning * (d > 4 ? .3f : 1) + evening + .7f * noon;
          v[d * 24 + h] = (uint8_t)(255 * (sum > 1 ? 1 : sum));
        }
        header(c, T("Use by hour", "時間帯別の利用"), "0-24");
        for (int d = 0; d < 7; d += 2) c.text(0, 16 + d * 6 + (d == 6), day(d));
        heatmap(c, 17, 18, 111, 45, v, 24, 7);
        break;
      }
      case 47: {
        const float v = .5f + .42f * sinf(t / 1500);
        header(c, T("Load", "負荷"));
        dial(c, 44, 62, 43, v, .8f, 1);
        readout(c, 92, 40, (int32_t)(v * 100), "%", font::numM);
        break;
      }
      case 48: {
        static const char* const en[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
        const Date today = {2026, 12, 24}, sel = addDays(today, (int)(t / 700) % 18);
        const bool dec = sel.month == 12;
        char title[24]; char* e = title;
        if (japanese) { e = append(format(sel.year, 0, e), "年"); append(format(sel.month, 0, e), "月"); }
        else format(sel.year, 0, append(append(e, en[sel.month - 1]), " "));
        header(c, title);
        const auto on = [](int day) { return (uint32_t)1 << (day - 1); };
        calendar(c, sel, today, dec ? on(25) | on(28) | on(31) : on(1) | on(4) | on(9));
        break;
      }
      case 49: {
        const Row r[] = {{T("Version", "バージョン"), "1.4.0"}, {T("Built", "ビルド日"), "2026-12-27"}, {"MAC", "A4:CF:12:9B:00:7E"},
                         {T("Last boot", "前回の起動"), T("Power on", "電源投入")}, {T("Free heap", "空きメモリ"), "182KB"},
                         {T("Flash", "フラッシュ"), "4MB"}, {T("Uptime", "稼働時間"), "3d 4h"}};
        const int s = (int)(t / 900) % 8;
        info_.top = s < 4 ? s : 7 - s;
        header(c, T("About", "本体情報"));
        info_.draw(c, r, 7, dt);
        break;
      }
    }
  }

 private:
  const char* T(const char* en, const char* ja) const { return japanese ? ja : en; }
  const char* day(int d) const {
    static const char* const en[] = {"M", "T", "W", "T", "F", "S", "S"};
    static const char* const ja[] = {"月", "火", "水", "木", "金", "土", "日"};
    return japanese ? ja[d] : en[d];
  }
  static float tri(float t, float p) { float a = fmodf(t, p) / p; return a < .5f ? a * 2 : 2 - a * 2; }
  List list_, sw_, checks_; Hold hold_; Toast toast_; Quartiles spread_[7] = {};
  Carousel home_; List long_; InfoList info_; Message msg_; Log log_; FieldEntry fields_; Field f_[4]; TextEntry text_; QR qr_; char buf_[17];
  int msgStep_ = 0, logStep_ = -1, kind_ = -1, n_ = 0, textStep_ = -1, left_ = 0; float tick_ = 0, tick2_ = 0;
  float ruler_ = 180; int toastN_ = -1, levelN_ = -1; bool a_ = false, b_ = false;
};
