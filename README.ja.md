[English](README.md) | 日本語

# Tenbyo

ESP32、Raspberry Pi、Arduinoで使える、128×64の1bit OLED(0.96インチSSD1306、1.3インチSH1106)専用UIキット。

![日本語表示](extras/images/japanese.png)

[![MCP Index](https://boternity.com/mcp-index/badge.svg?name=io.github.koedame%2FTenbyo)](https://boternity.com/mcp-index/server?name=io.github.koedame%2FTenbyo)

**[公式サイト](https://tenbyo.koeda.me/ja/)で、部品50種をブラウザから操作できる。** 実機と同じC++の描画コードで動き、構成を選ぶとスケッチもできる。

名前は「点描」から。光る点だけで画面を作る。

## 使える環境

| 環境 | ヘッダー | 始め方 |
|---|---|---|
| ESP32、ESP8266、Raspberry Pi Pico、Arduinoの各ボード(Arduino IDE) | `TenbyoI2C.h`、`TenbyoSPI.h` | [始め方](#始め方) |
| ESP32(ESP-IDF 5.3以降) | `TenbyoIDF.h` | [ESP-IDF](#esp-idf) |
| Raspberry Pi(Linux) | `TenbyoLinux.h` | [Raspberry Pi](#raspberry-pilinux) |

部品と画面遷移は素のC++17で、どの環境でも同じ。違うのはパネルのドライバーとボタンの読み取りだけ。

## 始め方

[このリポジトリのZIP](https://github.com/koedame/Tenbyo/archive/refs/heads/main.zip)をダウンロードし、Arduino IDEの **スケッチ → ライブラリをインクルード → .ZIP形式のライブラリをインストール...** で選ぶ。次に **ファイル → スケッチ例 → Tenbyo → HelloMenu** を開き、ピン番号を基板に合わせる。SH1106のパネルは、スケッチの `SSD1306_I2C` を `SH1106_I2C` に変える。何も映らないときは配線を確かめ、次に `oled;` を `oled(Wire, 0x3D);` にする。日本語の完成例は `HotPlate`。

## ESP-IDFとRaspberry Pi

どちらのヘッダーにも、I2C接続のパネル(`SSD1306_I2C`、`SH1106_I2C`)とボタンの読み取りが入っている。SPI接続と、割り込みで読む `Encoder` はArduino環境のみ。

### ESP-IDF

プロジェクトの `components` に置く。

```sh
git clone https://github.com/koedame/Tenbyo components/Tenbyo
```

`main/CMakeLists.txt` に `REQUIRES Tenbyo esp_timer` を足し(`esp_timer` は見本がフレームの時間を測るのに使う)、`TenbyoIDF.h` を読み込んで、`SSD1306_I2C oled(21, 22);` のようにSDA、SCLの順でピンを渡す。[`extras/esp-idf`](extras/esp-idf) がそのまま書き込める見本。

### Raspberry Pi(Linux)

パネルを3.3V、GND、GPIO 2(SDA)、GPIO 3(SCL)に、ボタン3個をGNDとGPIO 17(上)、27(下)、22(OK)の間につなぐ。

```sh
sudo raspi-config nonint do_i2c 0
git clone https://github.com/koedame/Tenbyo && cd Tenbyo
g++ -std=c++17 -O2 -Isrc src/*.cpp extras/raspberry-pi/main.cpp -o hello
./hello
```

I2Cは標準で100kHzで、全画面の書き換えに約0.1秒かかる。400kHzにするには `/boot/firmware/config.txt` に `dtparam=i2c_arm_baudrate=400000` を足して再起動する。Raspberry Pi 5でボタンを読めないときは、`buttons.begin({17, 27, 22}, "/dev/gpiochip4")` を試す。

## AIエージェントで使う

スキルは、Tenbyoでの画面の作り方をエージェントに教える。MCPサーバーからは、部品やヘッダーを調べられる。片方だけでも使える。

| エージェント | スキル | MCPサーバー |
|---|---|---|
| Claude Code | `claude plugin marketplace add koedame/Tenbyo`<br>`claude plugin install koedame@Tenbyo` | `claude mcp add --transport http tenbyo https://tenbyo.koeda.me/mcp` |
| Codex | `codex plugin marketplace add koedame/Tenbyo`<br>`codex plugin add koedame@Tenbyo` | `codex mcp add tenbyo --url https://tenbyo.koeda.me/mcp` |
| Gemini CLI | `gemini extensions install https://github.com/koedame/Tenbyo` | 拡張機能に含まれる |
| GitHub Copilot CLI | `copilot plugin marketplace add koedame/Tenbyo`<br>`copilot plugin install koedame@Tenbyo` | `copilot mcp add --transport http tenbyo https://tenbyo.koeda.me/mcp` |
| GitHub Copilot (VS Code) | `npx skills add koedame/Tenbyo -a github-copilot` | `.vscode/mcp.json`に追加: `{"servers": {"tenbyo": {"type": "http", "url": "https://tenbyo.koeda.me/mcp"}}}` |
| Cursor | `npx skills add koedame/Tenbyo -a cursor` | `.cursor/mcp.json`に追加: `{"mcpServers": {"tenbyo": {"url": "https://tenbyo.koeda.me/mcp"}}}` |
| OpenCode | `npx skills add koedame/Tenbyo -a opencode` | `opencode mcp add tenbyo --url https://tenbyo.koeda.me/mcp` |

- **ほかのエージェント:** `npx skills add koedame/Tenbyo` で、スキルを入れるエージェントを選べる。手で入れるなら、[`skills/tenbyo`](skills/tenbyo/SKILL.md) を `~/.agents/skills/` に置く。
- **ChatGPT、Claudeのアプリ、ほかのMCPクライアント:** `https://tenbyo.koeda.me/mcp` をカスタムサーバーとして登録する。読み取り専用で、サインインは要らない。無償で、現状のまま提供し、保証も稼働の約束もしない。リクエストを制限・拒否することがあり、予告なく変更・停止することがある。
- **MCPを使わないとき:** [`llms.txt`](https://tenbyo.koeda.me/llms.txt) にエージェント向けの文書の一覧がある。サイトのページにはMarkdown版もある: 英語は[`/index.md`](https://tenbyo.koeda.me/index.md)、日本語は[`/ja/index.md`](https://tenbyo.koeda.me/ja/index.md)。

| MCPの道具 | 返すもの |
|---|---|
| `list_components` | 50種の部品と、描くためのコード |
| `get_file` | ヘッダー、例、README、スキル |
| `get_starter` | 環境、パネル、入力、テーマに合わせた最初のプログラム |

## 選べるもの

| | 選択肢 |
|---|---|
| パネル | `SSD1306_I2C`、`SH1106_I2C`(`TenbyoI2C.h`、`TenbyoIDF.h`、`TenbyoLinux.h`)、`SSD1306_SPI`、`SH1106_SPI`(`TenbyoSPI.h`) |
| 既存ドライバ | `showU8g2()`、`showAdafruit()`(`TenbyoAdapters.h`) |
| 入力 | `keys.buttons()`(3または4ボタン)、`keys.encoder()`(ロータリーエンコーダ)、`keys.single()`(1ボタン) |
| テーマ | `theme::link`(標準)、`theme::band`(最も目立つ)、`theme::quiet`(点灯が最少) |

![テーマ](extras/images/themes.png)

## 押した瞬間と時刻を取る

`keys.ok` は、長押しと区別するため、決定を離したとき(ボタン1個では長押しが成立したとき)に立つ。`keys.okDown` は、決定(3・4ボタンの決定、エンコーダの押し込み、ボタン1個)が押し込まれたフレームで立つ。

画面の更新の合間にしかボタンを読まないので、押した時刻そのものが要るときは、割り込みで `PressClock` に記録する([`examples/Stopwatch`](examples/Stopwatch/Stopwatch.ino))。

```cpp
PressClock press;
// setup() の中
timePresses(PIN_OK, press);                  // TenbyoInput.h(Arduino環境)
// loop() の中
keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), press.read(pressed(PIN_OK), millis()), dt);
if (keys.okDown) start = press.at();         // 押した時点の millis()
```

- キーには、ピンの状態ではなく `press.read` の戻り値を渡す。読む前に押して離し終えた分も、1回だけ知らせる
- `timePresses` で見られるスイッチは、スケッチに1つ。割り込みが使えるピンにする
- `Remote` からの操作のように割り込みを通らない押下は、`read` した時刻になる
- `Shell` では、焼き付き対策の画面から起こす押下と、警告を消す押下は `okDown` にならない。決定を押した瞬間に画面を重ねる・警告や質問を出すと、その押下の残りは何もしない

ESP-IDFでは、自分のGPIO割り込みから `press.edge(押されているか, ミリ秒)` を呼ぶ。コードは[英語版](README.md#time-a-press)にある。

## ボタンの同時押し

`keys.chordMs` を設定すると、ボタンの同時押しに、1つずつの操作とは別の役割を持たせられる。指で押すなら80が目安。初期値は0で、そのときは押下を待たせない。

```cpp
// setup() の中
shell.keys.chordMs = 80;
// loop() の中(4ボタン)
shell.keys.buttons(up, down, ok, back, dt);
shell.frame(dt);
if (shell.keys.chord == (Keys::Up | Keys::Down | Keys::Ok | Keys::Back)) saveScreen(shell.c);   // 自分で書く処理
```

- `chordMs` を設定すると、ボタンは、その時間ほかのボタンが加わらなかったとき、または離したときに反応する。どの押下もその分だけ遅れる
- それより短い間隔で押し込まれたボタンは、同時押しになる。間隔は直前のボタンから数えるので、4本の指が同じ瞬間に着かなくてよい。`keys.chord` に、押されているボタン(`Keys::Up`・`Down`・`Ok`・`Back`)が1フレームだけ入る。それらのボタン単独の操作は起きず、全部離すまで何も読まない
- あるボタンを押し続けている間に、その時間より後で押し込んだボタンは、単独で反応する
- `buttons()` の3ボタンと4ボタンで使える。`encoder()` と `single()` では使えない
- `Shell` では、画面の `input()` でも `s.keys.chord` を読める。焼き付き対策の画面から起こす同時押しは知らせない。同時押しは警告を閉じないので、警告の画面も保存できる
- `PressClock` を使う場合、`press.at()` はボタンが押し込まれた時刻のまま

## 画面をPCで確かめる

基板への書き込みは時間がかかり、基板が手元に無いこともある。描画のコードは素のC++なので、PCで画面を動かしてPNGファイルに保存できる。`TenbyoPNG.h` の `savePNG` は、画像ライブラリを必要としない。

次を `preview.cpp` として保存する。設定画面を開き、キーを何度か押して、2つの画面を書き出す。

```cpp
#include <TenbyoPNG.h>
#include <TenbyoShell.h>
using namespace tenbyo;

// 自分の画面。Tenbyoだけに依存するヘッダーに置き、スケッチとここの両方で読み込む
bool light = true;
int volume = 6;
const Setting table[] = {
  Setting::flag("Light", Icon::Sun, &light),
  Setting::number("Volume", Icon::Speaker, &volume, 0, 10),
};
Form settings("Settings", table, 2);
Shell shell(settings);

// 上・下・決定・戻るを1回押し、画面の切り替えが終わるまで0.5秒進める
void press(bool up, bool down, bool ok, bool back) {
  shell.keys.buttons(up, down, ok, back, 16);
  shell.frame(16);
  for (int i = 0; i < 30; i++) {
    shell.keys.buttons(false, false, false, false, 16);
    shell.frame(16);
  }
}

int main() {
  press(false, false, false, false);
  bool saved = savePNG(shell.c, "settings.png");
  press(false, true, false, false);   // 下
  press(false, false, true, false);   // 決定: 音量を編集する
  press(true, false, false, false);   // 上: 1つ増やす
  saved = savePNG(shell.c, "volume.png") && saved;
  return saved ? 0 : 1;
}
```

C++17のコンパイラでビルドして実行する。`Tenbyo` はこのライブラリのフォルダー。

```sh
g++ -std=c++17 -ITenbyo/src Tenbyo/src/*.cpp preview.cpp -o preview
./preview
```

- `savePNG(canvas, path, scale)` は、点灯している画素を黒地に白で書く。`scale` は1から16で、省くと4(512×256)。ファイルに書けないときや範囲外のときは `false` を返す
- `Shell` を使うときは `shell.c` を渡す。使わないときは、スケッチと同じように `Canvas` に描いて、それを渡す
- 画面のコードでは、Arduino、ESP-IDF、Linuxの関数を呼ばない。ピンやセンサーはスケッチで読み、値を画面に渡す
- [追加のフォント](#日本語を使う)を使うときは、`mkfont.py` に画面のヘッダーも指定する。ここでも `ExtraFont.h` を読み込んで `useExtraFont()` を呼ぶ

たくさんの画面をまとめて見るには、1枚の画像に並べる。`extras/sheet.py` はPythonだけで動き、追加のパッケージは要らない。

```sh
python3 Tenbyo/extras/sheet.py . sheet.png                   # ここにあるすべてのPNGファイルを、名前の順に
python3 Tenbyo/extras/sheet.py . sheet.png settings volume   # この2つだけを、この順に
```

画面は3列に並び、それぞれ256×128で、上にファイル名が付く。`savePNG` と [`remote.py`](#実機の画面を画像にする) のファイルを、どの `scale` でも読める。フォルダーにそれ以外のPNGファイルがあると止まる。ファイル名は追加のフォントを使わずライブラリの内蔵フォントで書くので、かなと漢字は四角になる。

### 画面に出ているものを調べる

画素を比べなくても、どの画面が出ているかをテストから確かめられる。`Canvas::onText` は、文字列を描くたびに、その文字列(見出し、行、値、`busy` や `empty` の文言)と、左端の `x`、上端の `y` を受け取って呼ばれる。`preview.cpp` の `main` より前に、次を足す。

```cpp
#include <string>

std::string seen;
void hear(const char* text, int, int) { seen += text; seen += '\n'; }
bool shows(const char* s) { return ("\n" + seen).find("\n" + std::string(s) + "\n") != std::string::npos; }
```

`main` では、キーを押したあとに次を書く。

```cpp
shell.c.onText = hear;
seen.clear();            // 1フレーム分だけを残す
shell.frame(16);
bool editingVolume = shows("Volume") && !shows("Light");
```

- 文字列はまとめて渡る。時刻は数字ごとに分かれず、流れる長いラベルは1回だけ渡る。折り返した文章は行ごと、文字入力の文字の輪やカレンダーの曜日のように1文字ずつ描くものは1文字ずつ渡る
- 渡るのは、画面と切り抜き(clip)の中に一部でも入る文字列だけで、画面の外にある一覧の行は渡らない。途中で切れた文字列は全体が渡る。`softkeys`、通知、画面の切り替えのように、あとから描いたもので隠れた文字列も渡る
- アイコンと絵は渡らない。選んでいる行は `list.sel`、ほかの状態は `shell.asking()`、`shell.alerting()`、`shell.depth()` で分かる
- `clear()` しても受け取り先は残る。設定しないときの負担は、文字列ごとに1回の判定だけ

## 実機の画面を画像にする

測った電池の残量、スキャンの結果、スリープから復帰したあとの表示など、基板の上にしか無い画面がある。そうした画面もPCからPNGファイルに保存でき、ボタンを押してたどることもできる。

`RemoteScreen` の例を書き込むか、`TenbyoRemote.h` の `Remote` を自分のスケッチに足す。

```cpp
Remote remote;
void reply(const char* s) { Serial.print(s); }

// loop() の中。setup() では Serial.begin(115200) を呼ぶ
while (Serial.available()) remote.feed(Serial.read(), c, reply);   // Shell を使うときは shell.c
remote.frame(dt);                                                  // ボタンを読む前に呼ぶ
keys.buttons(pressed(PIN_UP) || remote.up, pressed(PIN_DOWN) || remote.down, pressed(PIN_OK) || remote.ok, dt);
```

PCで次を実行する。手順は左から順に行う。

```sh
pip install pyserial
python3 Tenbyo/extras/remote.py /dev/ttyUSB0 settings.png down ok up volume.png
```

- 手順に書けるのは、`.png` で終わるファイル名、ボタン(`up`、`down`、`ok`、`back`)、ロータリーエンコーダーを回す `turn:1`、ミリ秒で待つ `wait:2000`。`ok:700` はボタンを700ミリ秒押し続ける
- 4ボタンなら `remote.back` も足す。ロータリーエンコーダーは `enc.take() + remote.turn` と `pressed(PIN_SW) || remote.ok`、1ボタンは `pressed(PIN) || remote.ok` を渡す。1ボタンでは `ok,ok` がダブルタップになる
- PNGの形式は `savePNG` と同じで、`--scale` も同じように指定できる
- `Remote` はシリアルポートを直接使わない。受け取ったバイトを `feed` に渡すと、返事を自分の関数に渡してくるので、ESP-IDFやLinuxでも同じように使える。`tb ` で始まらない行は、自分のコマンドに使える
- ポートを開くと再起動する基板があるので、手順は1回のコマンドにまとめて渡す。押したあとにスケッチが10秒を超えて止まるときは、その後ろに `wait:` を入れる。焼き付き防止の表示に切り替わったあとの最初の1回は、実物のボタンと同じく画面を起こすだけになる
- そのポートに書ける人は、ボタンを押して、表示されたパスワードを含む画面を読める。それが困るファームには `Remote` を入れない

## 日本語を使う

内蔵フォントは欧文のみ。日本語は、スケッチで使った文字だけを抜き出して追加する。

```sh
pip install pillow fonttools brotli
python3 extras/mkfont.py -o MySketch/ExtraFont.h MySketch/MySketch.ino
```

道具は指定したファイルだけを読む。文字列を自分のヘッダーに書いているときは、`MySketch/Screens.h` のようにスケッチの後ろに並べて指定する。

Raspberry Pi OSのように `pip` が `externally-managed-environment` で止まる環境では、先に `python3 -m venv .venv && . .venv/bin/activate` を実行してから、上の2行を実行する。

スケッチで `#include "ExtraFont.h"` し、`setup()` で `useExtraFont();` を呼ぶ。未収録の文字は四角の枠になるので、文言を変えたら作り直す必要がある。下の方法で、ビルドに作り直させるか、検査で止められる。漢字は8pxでは判読できないため、10pxだけを生成する。

### 実行中に届く文字を表示する

アクセスポイントやBLEの機器の名前は、ソースに書かれていない。`--range` で文字の範囲を丸ごと足す。範囲が2つなら2回指定する。

```sh
python3 extras/mkfont.py -o MySketch/ExtraFont.h --range kana --range jis1 MySketch/MySketch.ino
```

| 範囲 | 入る文字 | フラッシュ | `--small-kanji` を付けた場合 |
| --- | --- | --- | --- |
| `kana` | ひらがな、カタカナ、和文の約物、全角と半角の形（360字） | 約13KB | 同じ |
| `jis1` | JIS X 0208 の第一水準の漢字2,965字 | 約83KB | 約133KB |
| `kana` と `jis1` | 両方 | 約96KB | 約146KB |

ソースの文字は今までどおり入る。範囲にもソースにも無い文字（名前に使う珍しい漢字など）は、四角の枠になる。

- 漢字が入るのは10pxのフォントだけ。8pxにも入れるには `--small-kanji` を付ける
- 1つのフォントに入る字形は65,535バイトまで。両方の範囲を入れた場合、ソースから足せる漢字はあと約400字で、超えると `too many glyphs` で止まる
- ESP8266はフォントをRAMに置く。`kana` は入るが、`jis1` はリンクできない

### フォントを作り直し忘れないようにする

`ExtraFont.h` はリポジトリに入れる。ソースの文字が全部そろっている間は、下の仕組みはPythonだけで動く。3つのパッケージが要るのは作り直すときだけで、入っていない環境で新しい文字が必要になると、ビルドが止まって、使っているPython向けの `pip install` のコマンドが出る。

**PlatformIO**(Arduino・ESP-IDFの両方)。`platformio.ini` に足す。パスはTenbyoを置いた場所に合わせる(下は `components/` に置いた場合。`lib_deps` で入れたライブラリは `.pio/libdeps/<環境名>/Tenbyo` にある)。

```ini
extra_scripts = pre:components/Tenbyo/extras/pio_font.py
custom_tenbyo_font = src/ExtraFont.h
custom_tenbyo_sources = src/*.cpp src/*.h
; custom_tenbyo_small_kanji = yes
; custom_tenbyo_ranges = kana jis1
```

ビルドのたびに、文字が足りなければ先に作り直す。

**ESP-IDF**(`idf.py`)。`main/CMakeLists.txt` の `idf_component_register()` のあとに足す。

```cmake
tenbyo_extra_font(ExtraFont.h main.cpp screens.cpp)   # 漢字を8pxにも入れるなら SMALL_KANJI を足す
```

[実行中に届く文字](#実行中に届く文字を表示する)には、ファイルの後ろに `RANGES` を書く: `tenbyo_extra_font(ExtraFont.h main.cpp RANGES kana jis1)`。

指定したファイルが変わると、ビルドがプロジェクトを構成し直し、文字が足りなければ作り直す。

**Arduino IDE・Make・CI**。Arduino IDEはビルドの前に道具を動かせない。`--check` は何も書かず、足りない文字があれば名前を出して失敗する。

```sh
python3 extras/mkfont.py --check -o MySketch/ExtraFont.h MySketch/MySketch.ino
```

同じ所を `--if-stale` にすると、足りないときだけ作り直す。自分のビルドのスクリプトに使う。どちらにも、ヘッダーを作ったときと同じ `--range` を指定する。違う範囲で作ったヘッダーは、古いと扱う。

## 必要な資源

- RAM: 部品だけなら約2KB。画面遷移の仕組み(`Shell`)を使うと約3.3KBと各画面の分。Arduino Uno R3(2KB)では動かない
- フラッシュ: 全機能と欧文フォント、それに伴う浮動小数点演算などで最大約50KB(Cortex-M0+での実測)。使わない機能は通常リンク時に除かれる

対象外: 128×64以外のパネル、カラーと階調、タッチ操作。

部品は50種。画面遷移、確認、警報、無操作時の減光、表から作る設定画面は `TenbyoShell.h` にあり、`examples/Station` が完成例。`shell.status.battery = 80;` のように入れると、設定画面と確認（`shell.ask`）の見出しの右に電池などが出る。自分の画面では `header(s.c, "Home", s.status)` と渡す。保存処理は `changed` に自分で書く。`Station` の暗証番号は画面の見本で、試行回数を制限しないため、防犯には使えない。

部品の一覧、寸法の規則、ライセンスは [README.md](README.md) と [NOTICE.md](NOTICE.md) を参照。NOTICE.md には、ここに名前を挙げたボードや規格の商標も書いてある。

公式サイトの元は `extras/web` にあり、`python3 extras/web/site.py` で組み立てる（PythonのほかにNode.jsが要る）。
