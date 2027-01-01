<div align="center">

English | [日本語](README.ja.md)

# Tenbyo

**A UI kit for 128×64 monochrome OLED panels, for ESP32, Raspberry Pi and Arduino.**

![Forty-nine small OLED screens drawn with Tenbyo: lists, switches, gauges, line, pie and box charts, a QR code, text entry, a calendar and more](extras/images/components.png)

[![CI](https://github.com/koedame/Tenbyo/actions/workflows/ci.yml/badge.svg)](https://github.com/koedame/Tenbyo/actions/workflows/ci.yml)
![Panels: SSD1306, SH1106](https://img.shields.io/badge/panels-SSD1306%20%7C%20SH1106-1f6feb)
![License: MIT and OFL-1.1](https://img.shields.io/badge/license-MIT%20%2B%20OFL--1.1-1f6feb)
[![MCP Index](https://boternity.com/mcp-index/badge.svg?name=io.github.koedame%2FTenbyo)](https://boternity.com/mcp-index/server?name=io.github.koedame%2FTenbyo)

[Website](https://tenbyo.koeda.me/) · [Quick start](#quick-start) · [ESP-IDF and Raspberry Pi](#esp-idf-and-raspberry-pi) · [For AI agents](#for-ai-agents) · [Components](#components) · [Whole products](#whole-products) · [Requirements](#requirements)

</div>

**[Try all 50 components in your browser](https://tenbyo.koeda.me/)**, drawn by the same C++ code that runs on a board. The site also writes a starter sketch for your panel and input.

Tenbyo gives you finished screen parts for 0.96" SSD1306 and 1.3" SH1106 panels, drawn for displays with no grey and tiny pixels (about 0.17 mm on a 0.96" panel). It is not another graphics library: you can keep U8g2 or Adafruit_SSD1306 as the driver. *Tenbyo* (点描, "ten-byo") is Japanese for pointillism: pictures made of dots.

## Where it runs

| Platform | Header | Start here |
|---|---|---|
| ESP32, ESP8266, Raspberry Pi Pico and Arduino boards, in the Arduino IDE | `TenbyoI2C.h`, `TenbyoSPI.h` | [Quick start](#quick-start) |
| ESP32 with ESP-IDF 5.3 or later | `TenbyoIDF.h` | [ESP-IDF](#esp-idf) |
| Raspberry Pi with Linux | `TenbyoLinux.h` | [Raspberry Pi](#raspberry-pi-with-linux) |

The components and `Shell` are plain C++17 and are the same everywhere. Only the panel driver and the button reading differ.

## Highlights

- **50 components.** Lists, a launcher, a calendar, number and text entry, ten kinds of charts, gauges, sensor tiles, countdowns, setup steps, dialogs, alerts, QR codes and more.
- **3 themes.** `link`, `band` and `quiet` light about 25%, 45% and 10% of the pixels on the sample screens.
- **3 kinds of input.** Buttons, a rotary encoder, or a single button.
- **About 2 KB of RAM.** That is the canvas and the panel driver together. Only the columns that changed are sent.
- **Japanese and other scripts.** A font tool adds just the characters your sketch uses.

## Quick start

These steps use the Arduino IDE. You need a board with more than 2 KB of RAM (see [Requirements](#requirements)).

1. Download the [ZIP of this repository](https://github.com/koedame/Tenbyo/archive/refs/heads/main.zip).
2. In the Arduino IDE, choose **Sketch → Include Library → Add .ZIP Library...** and select it.
3. Connect the panel to the board's I2C pins (SDA, SCL), 3.3 V and GND. Connect three buttons between a pin and GND; no resistors are needed.
4. Open **File → Examples → Tenbyo → HelloMenu** and set `PIN_UP`, `PIN_DOWN` and `PIN_OK` to the button pins.
5. For an SH1106 panel, change `SSD1306_I2C` to `SH1106_I2C`. If the panel stays dark, check the wiring, then try the other address: change `oled;` to `oled(Wire, 0x3D);`.

The smallest sketch, without buttons:

```cpp
#include <TenbyoI2C.h>
using namespace tenbyo;

SSD1306_I2C oled;
Canvas c;
List list;
bool light = true;

void setup() {
  Wire.begin();
  Wire.setClock(400000);
  oled.begin();
}

void loop() {
  const Item items[] = {{"Light", Icon::Sun, &light}, {"Volume", Icon::Bell, "4/5"}};
  c.clear();
  header(c, "Settings");
  list.draw(c, items, 2, 16);
  oled.show(c);
  delay(16);
}
```

Everything is redrawn each frame. `show()` sends only the columns that changed.

## ESP-IDF and Raspberry Pi

Both headers have the same `SSD1306_I2C` and `SH1106_I2C` panels as the Arduino one, plus button reading. SPI panels and the interrupt-driven `Encoder` are for the Arduino core only; elsewhere, count the steps yourself and pass them to `keys.encoder()`.

### ESP-IDF

Add the library as a component of your project:

```sh
git clone https://github.com/koedame/Tenbyo components/Tenbyo
```

Add `REQUIRES Tenbyo esp_timer` to `main/CMakeLists.txt` (the examples time their frames with `esp_timer`), include `TenbyoIDF.h`, and give the panel its pins: `SSD1306_I2C oled(21, 22);` (SDA, SCL). [`extras/esp-idf`](extras/esp-idf) is a complete project:

```sh
cd components/Tenbyo/extras/esp-idf
idf.py set-target esp32
idf.py flash
```

### Raspberry Pi with Linux

Connect the panel to 3.3 V, GND, GPIO 2 (SDA) and GPIO 3 (SCL), and three buttons between GND and GPIO 17 (up), 27 (down) and 22 (OK). Then:

```sh
sudo raspi-config nonint do_i2c 0
git clone https://github.com/koedame/Tenbyo && cd Tenbyo
g++ -std=c++17 -O2 -Isrc src/*.cpp extras/raspberry-pi/main.cpp -o hello
./hello
```

- I2C runs at 100 kHz by default, where a full redraw takes about 0.1 s. For 400 kHz, add `dtparam=i2c_arm_baudrate=400000` to `/boot/firmware/config.txt` and restart.
- If the buttons cannot be read on a Raspberry Pi 5, its pins may be on another chip: `buttons.begin({17, 27, 22}, "/dev/gpiochip4")`.

## For AI agents

Give your coding agent the skill, which teaches it how to build screens with Tenbyo, and the MCP server, where it can look things up. Either works without the other.

| Agent | Skill | MCP server |
|---|---|---|
| Claude Code | `claude plugin marketplace add koedame/Tenbyo`<br>`claude plugin install koedame@Tenbyo` | `claude mcp add --transport http tenbyo https://tenbyo.koeda.me/mcp` |
| Codex | `codex plugin marketplace add koedame/Tenbyo`<br>`codex plugin add koedame@Tenbyo` | `codex mcp add tenbyo --url https://tenbyo.koeda.me/mcp` |
| Gemini CLI | `gemini extensions install https://github.com/koedame/Tenbyo` | Included in the extension |
| GitHub Copilot CLI | `copilot plugin marketplace add koedame/Tenbyo`<br>`copilot plugin install koedame@Tenbyo` | `copilot mcp add --transport http tenbyo https://tenbyo.koeda.me/mcp` |
| GitHub Copilot (VS Code) | `npx skills add koedame/Tenbyo -a github-copilot` | In `.vscode/mcp.json`: `{"servers": {"tenbyo": {"type": "http", "url": "https://tenbyo.koeda.me/mcp"}}}` |
| Cursor | `npx skills add koedame/Tenbyo -a cursor` | In `.cursor/mcp.json`: `{"mcpServers": {"tenbyo": {"url": "https://tenbyo.koeda.me/mcp"}}}` |
| OpenCode | `npx skills add koedame/Tenbyo -a opencode` | `opencode mcp add tenbyo --url https://tenbyo.koeda.me/mcp` |

- **Other agents:** `npx skills add koedame/Tenbyo` asks which agents to install the skill for. By hand, copy [`skills/tenbyo`](skills/tenbyo/SKILL.md) to `~/.agents/skills/`, which many agents read.
- **ChatGPT, the Claude apps and other MCP clients:** add `https://tenbyo.koeda.me/mcp` as a custom server. It is read-only (Streamable HTTP) and needs no sign-in. The server is free and provided as is, without warranty or any promise of uptime. Requests may be limited or refused, and the server may change or stop without notice.
- **Without MCP:** [`llms.txt`](https://tenbyo.koeda.me/llms.txt) lists the docs for agents, and the website has Markdown versions of its pages: [`/index.md`](https://tenbyo.koeda.me/index.md) in English and [`/ja/index.md`](https://tenbyo.koeda.me/ja/index.md) in Japanese.

| MCP tool | What it returns |
|---|---|
| `list_components` | The 50 components, with the code that draws each |
| `get_file` | A header, an example, this README or the skill |
| `get_starter` | A first program for your platform, panel, input and theme |

## Pick your variant

| | Options |
|---|---|
| Panel | `SSD1306_I2C`, `SH1106_I2C` (`TenbyoI2C.h`, `TenbyoIDF.h`, `TenbyoLinux.h`), `SSD1306_SPI`, `SH1106_SPI` (`TenbyoSPI.h`) |
| Existing driver | `showU8g2()`, `showAdafruit()` (`TenbyoAdapters.h`) |
| Input | `keys.buttons()` (3 or 4 keys), `keys.encoder()`, `keys.single()` |
| Theme | `theme::link`, `theme::band`, `theme::quiet` |

![The list, switches and toast screens in the three themes](extras/images/themes.png)

From top to bottom: `link` (default), `band`, `quiet`. On the three screens above they light about 25%, 45% and 10% of the pixels. Choose `quiet` for a panel that is always on.

## Components

| Choose | |
|---|---|
| List | `list.move(keys.step, n); list.draw(c, items, n, dt)`. Items take a switch, a value, `.radio(on)` (one of many), `.check(on)` (any number of many), `.sub()` or `.locked()`. `.signal(0-4)` adds the signal strength at the right edge, beside any of those. Long labels scroll when selected |
| Launcher | `carousel.draw(c, items, n, dt)` |
| Side by side | `choice(c, y, labels, n, sel)` |
| Calendar | `calendar(c, sel, today, marks, mondayFirst)` under a header: one month of `Date{year, month, day}`. `sel.day` is filled (0: none), `today` stands between brackets, and bit 0 of `marks` puts a dot on the 1st. `sel = addDays(sel, keys.step)` moves the day across months and years, and `addDays(sel, 7)` a week on |

| Enter | |
|---|---|
| Number | `ruler(c, value, lo, hi, step, "℃", decimals)` |
| Time, date, IP, PIN | `FieldEntry` in `TenbyoEntry.h` |
| Text | `TextEntry` in `TenbyoEntry.h`, with replaceable character sets |
| Question | `dialog(c, text, labels, n, sel)`: up to three lines above two or three answers. Put the answer that changes nothing first. With `Shell`, use `shell.ask(...)` |
| Hold to confirm | `if (hold.update(keys.okHeld, dt)) erase();` then `hold.draw(...)` |

| Show | |
|---|---|
| Header | `header(c, "Title", "3/8", Icon::Bolt)` or `header(c, "Title", Status("12:34", battery, signal))` |
| Label and value | `row(c, 0-3, "Voltage", "3.31V")` |
| Read-only list | `info.move(keys.step, n); info.draw(c, rows, n, dt)` with `InfoList info;` and `Row{label, value}`. For more than four rows: one row moves at a time, it wraps around, and a rail at the right says where you are. `info.top` is the first row on screen. To read values only when they are drawn, pass a function instead of an array, as with a long `List`: only the rows on screen are asked for, and each is drawn before the next is asked for, so one buffer can hold every value. With `info.wrap = true`, a value that does not fit beside its name goes on the lines below it, as many as it takes. One line then moves at a time, `info.top` counts lines, and every row is read on each draw. To head a group of rows, put `Row("Sensors").heading()` before them: its label stands alone between two rules, and it counts as a row |
| Readout, sparkline | `readout(c, x, y, value, "ppm", font::numL, decimals)`, `spark(c, x, y, w, h, data, n, reference)` |
| Several readings | `tiles(c, readings, n)`: one to three `Reading{icon, label, value, unit, decimals, state}`. Two stand side by side while both numbers fit. `Stale` turns the icon into a clock, `Alert` makes the tile stand out |
| Missing value, age | `NoValue` is written as `--` and leaves a gap in a trend. `formatAge(seconds, text)` writes `45s`, `12m`, `3h` or `2d` |
| Gauge, balance | `gauge(c, x, y, w, v, lo, hi)`, `balance(c, x, y, w, -1.0-1.0)` |
| Meter, profile curve | `meter(c, x, y, w, cells, v)`, `profile(c, knots, n, seconds, "℃")` |
| Icons, pictures | 128 icons at any whole scale, `setExtraIcons()`, `c.image()` with `extras/mkimage.py` |

| Chart | |
|---|---|
| Trend | `trend(c, x, y, w, h, data, n, decimals, limit)`: real values with the highest and lowest at the side. The limit is drawn while it lies between them |
| Two lines | `compare(c, x, y, w, h, a, b, n, decimals, "Indoor", "Outdoor")`: one scale for both. The second line is dashed. Names are optional |
| Bars | `bars(c, x, y, w, h, data, n, sel, peak)`: with `peak`, an array like `data` that holds the largest value of each bar, a short line stays above the bar at that height. Keeping the largest values is up to you |
| Ranking | `hbars(c, amounts, n, decimals)`: up to four `Amount{label, value}`, in the order given |
| Pie, ring | `pie(c, amounts, n, center)`: up to four slices, clockwise from the top. With five or more amounts, the fourth and all after it become one slice such as `+3`. A `center` text of up to four characters makes it a ring |
| Box plot | `boxes(c, x, y, w, h, quartiles, n, decimals)`. `Quartiles::of(label, data, n)` works them out; call it when the data changes, not on every frame. The whiskers reach the lowest and highest values |
| Lowest and highest | `ranges(c, x, y, w, h, ranges, n, decimals, sel)`: `Range{label, lo, hi}` |
| Scatter | `scatter(c, x, y, w, h, dataX, dataY, n, decimalsX, decimalsY)` |
| Heatmap | `heatmap(c, x, y, w, h, cells, cols, rows)`: 0 to 255 per cell, shown in five steps. Leave at least 4 px per cell |
| Half-circle meter | `dial(c, cx, cy, r, v, lo, hi)`: `v` from 0 to 1, `r` from 8. The arc is thick between `lo` and `hi` |

| Tell | |
|---|---|
| Busy | `busy(c, "Connecting", ms)`, `spinner(c, x, y, ms)`. In a header: `Status s; s.busy = ms; header(c, "Sync", s)` |
| Progress | `progress(c, "Updating", v, "Keep the power on")`, `v` from 0 to 1 |
| Countdown, stopwatch | `countdown(c, seconds, total, paused)`: goes on below zero as `-00:05`. Without a `total` there is no bar. To put `softkeys` under it, pass the rows it may use: `countdown(c, seconds, total, paused, BodyH - RowH)`. Under 20 rows the bar is left out. A sixth argument of 1 or 2 makes both `seconds` and `total` count tenths or hundredths: `countdown(c, 754, 0, false, BodyH, 1)` is `01:15.4` |
| Checklist | `checklist(c, labels, n, current, ms, failed)`: steps that run by themselves, one after another |
| Message | `message.move(keys.step); message.draw(c, text, dt)`: wrapped and scrollable |
| Toast, alarm, empty state | `toast.show("Saved")`, `alarm(c, icon, title, line, ms)`, `empty(c, icon, line)` |
| Value being changed | `toast.level(Icon::Speaker, v, lo, hi, "%", decimals)` on every turn of a knob. It takes the place of a toast |
| Key hints, page dots | `softkeys(c, "Back", nullptr, "Next")`, `pager(c, y, page, pages)` |
| Connection | `route(c, y, icons, n, ms, brokenAfter)`: two to five stops. Shows after which stop the connection is cut, `-1` for none |
| Code to type elsewhere | `code(c, "A7K2 M9PX", "Enter this in the app", secondsLeft)`: letters and digits at twice the size |
| QR code | `QR` in `TenbyoQR.h`: up to 53 bytes; `wifiText()` builds the Wi-Fi string |
| Log, burn-in guard | `log.add("...")`, `drift(c, idleMs, value, "℃")` |

Decimals are implied: `235` with `decimals = 1` shows `23.5`. No `float` formatting is needed.

## Whole products

`TenbyoShell.h` holds the parts around the screens. `examples/Station` is a complete product built with it.

- **Screens**: subclass `Screen`, then `shell.push(s)` and `shell.pop()`. Transitions are automatic.
- **Alerts and toasts** from anywhere: `shell.alert("Overheat")`, `shell.toast("Saved")`, `shell.level(Icon::Speaker, volume, 0, 10)`. A toast raised during an alert waits until the alert is closed. For one that must be seen at once, such as the result of something that works on any screen, use `shell.toast("Saved", Icon::Check, true)`. OK or Back closes an alert. For one that any button closes, like a finished timer, use `shell.alert("Timer", "Time is up", Icon::Bell, true)`.
- **Questions** over any screen: `shell.ask("Wi-Fi", "Turn it off?", "Cancel", "Turn off", wifiOff)`. It starts on the first answer, and Back means the first answer too. For something that cannot be undone, use the hold to confirm instead.
- **Status in every header**: set `shell.status.battery = 80;` and settings pages and questions show it at the right of their header. It is hidden until set. On your own screens pass it on: `header(s.c, "Home", s.status)`. Alerts use the whole screen and have no header.
- **Idle**: dims, then shows the burn-in guard, then switches the panel off. Set `dimMs`, `guardMs`, `offMs`. The time given to `guard` is the idle time; after 9 hours it goes back and forth between 4.7 and 9 hours, so that what moves with it keeps moving smoothly.
- **Time of your own**: a `float` that you add `dt` to stops growing after about 3 days. `Elapsed` keeps counting: `t.add(dt)`, `t.ms`, and `t.pingPong()` or `t.wrapped(period)` for things that move.
- **Sound or vibration**: set `shell.cue` to a function.
- **Settings pages** come from a table. Each type opens its own editor:

```cpp
const Setting table[] = {
  Setting::text("Name", Icon::Pin, name, sizeof name),
  Setting::number("Volume", Icon::Speaker, &volume, 0, 10),
  Setting::choice("Unit", Icon::Temp, &unit, units, 2),
  Setting::time("Report at", Icon::Bell, &minutes),
  Setting::action("Reset", Icon::Trash, wipe, "Settings will be lost."),
};
Form settings("Settings", table, 5);   // settings.changed = save;
```

A row that opens your own screen can show what is set there: `Setting::page("Battery", Icon::Battery, battery, level)`. The string `level` is read on every draw, so write into it and the row follows.

Saving to flash is up to you, in `changed`. The PIN screen in `Station` is a user interface sample, not a security feature: it does not limit attempts.

## Time a press

`keys.ok` comes when OK is let go, or for one button once it has been held, so that a long press can mean something else. `keys.okDown` is true in the frame in which OK goes down: the OK button, the push switch of a knob, or the one button.

A frame looks at the button only now and then, and less often while a screen is being sent. To have the time of the press itself, let an interrupt note it in a `PressClock` ([`examples/Stopwatch`](examples/Stopwatch/Stopwatch.ino)):

```cpp
PressClock press;
// in setup()
timePresses(PIN_OK, press);                  // TenbyoInput.h, Arduino core
// in loop()
keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), press.read(pressed(PIN_OK), millis()), dt);
if (keys.okDown) start = press.at();         // millis() when the button went down
```

- Give the keys what `press.read` returns, not the pin. It also reports, once, a press that was over before the frame looked.
- `timePresses` watches one switch per sketch, on a pin that supports interrupts.
- A press that no interrupt saw, such as one from `Remote`, gets the time of the `read`.
- With `Shell`, the press that wakes a guarded panel or closes an alert gives no `okDown`. When a screen pushes a screen or raises an alert or a question as OK goes down, the rest of that press does nothing.

On ESP-IDF, call `press.edge` from your own GPIO interrupt, with the same clock as in `read`:

```cpp
static PressClock press;
static uint32_t now_ms() { return esp_timer_get_time() / 1000; }
static void on_edge(void*) { press.edge(pressed(PIN_OK), now_ms()); }
// after buttonPin(PIN_OK)
gpio_install_isr_service(0);
gpio_set_intr_type((gpio_num_t)PIN_OK, GPIO_INTR_ANYEDGE);
gpio_isr_handler_add((gpio_num_t)PIN_OK, on_edge, nullptr);
// in the loop
keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), press.read(pressed(PIN_OK), now_ms()), dt);
```

## Buttons pressed together

Set `keys.chordMs` to give buttons that are pressed together a job of their own, without each of them doing what it does alone. 80 suits fingers. It is 0 by default, and then no press waits.

```cpp
// in setup()
shell.keys.chordMs = 80;
// in loop(), with four buttons
shell.keys.buttons(up, down, ok, back, dt);
shell.frame(dt);
if (shell.keys.chord == (Keys::Up | Keys::Down | Keys::Ok | Keys::Back)) saveScreen(shell.c);   // your own code
```

- With `chordMs` set, a button acts once no other has joined it for that long, or as it is let go. Every press comes that much later.
- Buttons that go down closer together than that are a chord. Each counts from the one before it, so four fingers need not land in the same instant. `keys.chord` names the buttons that are down (`Keys::Up`, `Down`, `Ok`, `Back`), for one frame. None of them does anything else, and nothing more is read until every button has been let go.
- A button that goes down later than that, while another is held, acts on its own.
- It works with `buttons()`, with three keys or four, not with `encoder()` or `single()`.
- With `Shell`, a screen can read `s.keys.chord` in `input()`. The chord that wakes a guarded panel is not reported. A chord does not close an alert, so a picture of one can be taken.
- With a `PressClock`, `press.at()` is still the time the button went down.

## See your screens on a PC

Writing to a board takes a while, and you may not have it at hand. The drawing code is plain C++, so a PC can run your screens and save them as PNG files. `savePNG` in `TenbyoPNG.h` needs no image library.

Save this as `preview.cpp`. It opens a settings page, presses a few keys and saves two screens:

```cpp
#include <TenbyoPNG.h>
#include <TenbyoShell.h>
using namespace tenbyo;

// Your screens. Put them in a header that needs only Tenbyo, and include it in the sketch and here.
bool light = true;
int volume = 6;
const Setting table[] = {
  Setting::flag("Light", Icon::Sun, &light),
  Setting::number("Volume", Icon::Speaker, &volume, 0, 10),
};
Form settings("Settings", table, 2);
Shell shell(settings);

// One press of Up, Down, OK or Back, then half a second for transitions to finish.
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
  press(false, true, false, false);   // Down
  press(false, false, true, false);   // OK: edit the volume
  press(true, false, false, false);   // Up: one more
  saved = savePNG(shell.c, "volume.png") && saved;
  return saved ? 0 : 1;
}
```

Build and run it with a C++17 compiler. `Tenbyo` is the folder of this library:

```sh
g++ -std=c++17 -ITenbyo/src Tenbyo/src/*.cpp preview.cpp -o preview
./preview
```

- `savePNG(canvas, path, scale)` writes lit pixels in white on black. `scale` is 1 to 16 and 4 when left out, which gives 512×256. It returns `false` when the file cannot be written or the scale is out of range.
- With `Shell`, pass `shell.c`. Without it, draw on your `Canvas` as in the sketch and pass that.
- The screen code must not call Arduino, ESP-IDF or Linux functions. Read pins and sensors in the sketch and hand the values to the screens.
- With an [extra font](#japanese-and-other-scripts), give `mkfont.py` the header with your screens as well, then include `ExtraFont.h` and call `useExtraFont()` here too.

To look at many screens at once, put them in one picture. `extras/sheet.py` needs only Python, no packages:

```sh
python3 Tenbyo/extras/sheet.py . sheet.png                   # every PNG file here, by name
python3 Tenbyo/extras/sheet.py . sheet.png settings volume   # only these, in this order
```

The screens stand three to a row, each under its file name and at 256×128. It takes the files of `savePNG` and of [`remote.py`](#take-screenshots-of-a-running-board), at any scale, and stops at any other PNG file in the folder. Names are written in the font of the library without the extra font, so kana and kanji show as boxes.

### Ask what is on the screen

A test can tell which screen is up without comparing pixels. `Canvas::onText` is called with each string as it is drawn (titles, rows, values, the words of `busy` and `empty`), with its left edge `x` and its top `y`. Add this to `preview.cpp`, above `main`:

```cpp
#include <string>

std::string seen;
void hear(const char* text, int, int) { seen += text; seen += '\n'; }
bool shows(const char* s) { return ("\n" + seen).find("\n" + std::string(s) + "\n") != std::string::npos; }
```

Then, in `main`, after the presses:

```cpp
shell.c.onText = hear;
seen.clear();            // keep one frame
shell.frame(16);
bool editingVolume = shows("Volume") && !shows("Light");
```

- A string comes whole: a time is not split into digits, and a scrolling label comes once. Wrapped text comes line by line, and what is drawn letter by letter, such as the character wheel and the weekdays of a calendar, comes letter by letter.
- Only strings that are at least partly inside the panel and the clip are told, so the rows of a list that are off the screen are not. A string cut short is told whole. A string that something drawn later covers, such as `softkeys`, a toast or a transition, is told all the same.
- Icons and pictures are not told. The selected row is in `list.sel`, and `shell.asking()`, `shell.alerting()` and `shell.depth()` tell the rest.
- `clear()` keeps the listener. Without one, the cost is one check for each string.

## Take screenshots of a running board

Some screens only exist on the board: a measured battery, the result of a scan, what you see after waking up. A PC can save those as PNG files too, and press the buttons to get to them.

Upload the `RemoteScreen` example, or add `Remote` from `TenbyoRemote.h` to your sketch:

```cpp
Remote remote;
void reply(const char* s) { Serial.print(s); }

// in loop(), after Serial.begin(115200) in setup()
while (Serial.available()) remote.feed(Serial.read(), c, reply);   // with Shell: shell.c
remote.frame(dt);                                                  // before reading the buttons
keys.buttons(pressed(PIN_UP) || remote.up, pressed(PIN_DOWN) || remote.down, pressed(PIN_OK) || remote.ok, dt);
```

Then run on the PC. The steps are done from left to right:

```sh
pip install pyserial
python3 Tenbyo/extras/remote.py /dev/ttyUSB0 settings.png down ok up volume.png
```

- A step is a name ending in `.png`, a button (`up`, `down`, `ok`, `back`), `turn:1` for a rotary encoder, or `wait:2000` in milliseconds. `ok:700` holds the button for 700 ms.
- With four buttons add `remote.back`, with a rotary encoder pass `enc.take() + remote.turn` and `pressed(PIN_SW) || remote.ok`, with one button pass `pressed(PIN) || remote.ok`. With one button, `ok,ok` is a double tap.
- The PNG has the same form as the one from `savePNG`, and `--scale` works the same way.
- `Remote` does not touch a serial port: give `feed` each byte you receive and it gives your function the reply. It works the same on ESP-IDF or Linux. Lines that do not start with `tb ` are left for your own commands.
- Opening the port restarts some boards, so give all the steps in one command. If the sketch stops for more than 10 seconds after a press, put a `wait:` step after it. If a screen has dimmed to its burn-in guard, the first press only wakes it, as with a real button.
- Anyone who can write to that port can press the buttons and read the screen, including passwords shown on it. Leave `Remote` out of firmware where that matters.

## Japanese and other scripts

![Screens with Japanese text](extras/images/japanese.png)

The built-in font covers Latin-1. For anything else, collect only the characters your sketch uses:

```sh
pip install pillow fonttools brotli
python3 extras/mkfont.py -o MySketch/ExtraFont.h MySketch/MySketch.ino
```

The tool reads only the files you name. If some text is in your own headers, name them after the sketch, such as `MySketch/Screens.h`.

If `pip` stops with `externally-managed-environment`, as it does on Raspberry Pi OS, run `python3 -m venv .venv && . .venv/bin/activate` first and then the two commands above.

Then `#include "ExtraFont.h"` and call `useExtraFont();` in `setup()`. A missing character is drawn as an empty box, so the header has to be rebuilt after changing text: by the build, or by a check that stops it. Right-to-left and combining scripts are not supported.

### Text that arrives at run time

The name of an access point or of a BLE device is not in your sources. Add a whole range of characters for it with `--range`, once for each range:

```sh
python3 extras/mkfont.py -o MySketch/ExtraFont.h --range kana --range jis1 MySketch/MySketch.ino
```

| Ranges | What is in them | Flash | With `--small-kanji` |
| --- | --- | --- | --- |
| `kana` | Hiragana, katakana, Japanese punctuation, full-width and half-width forms (360 characters) | about 13 KB | the same |
| `jis1` | The 2,965 kanji of JIS X 0208 level 1 | about 83 KB | about 133 KB |
| `kana` and `jis1` | Both | about 96 KB | about 146 KB |

The characters of your sources are added as before. A character outside the ranges and your sources, such as a rarer kanji in a name, is still an empty box.

- Kanji are in the 10px font only, unless you pass `--small-kanji`.
- One font holds 65,535 bytes of bitmaps. With both ranges there is room for about 400 more kanji from your sources; beyond that the tool stops with `too many glyphs`.
- On an ESP8266 the font is kept in RAM: `kana` fits, `jis1` does not link.

### Keep the font up to date

Commit `ExtraFont.h`. While it holds every character of your sources, everything below needs Python only. The three packages are needed to rebuild it; without them a build that needs a new character stops and prints the `pip install` command for the Python it uses.

**PlatformIO** (Arduino or ESP-IDF). Add to `platformio.ini`, with the path to wherever Tenbyo is (here a copy in `components/`; a library installed with `lib_deps` is in `.pio/libdeps/<environment>/Tenbyo`):

```ini
extra_scripts = pre:components/Tenbyo/extras/pio_font.py
custom_tenbyo_font = src/ExtraFont.h
custom_tenbyo_sources = src/*.cpp src/*.h
; custom_tenbyo_small_kanji = yes
; custom_tenbyo_ranges = kana jis1
```

Each build first rebuilds the header if it lacks a character.

**ESP-IDF** (`idf.py`). Add to `main/CMakeLists.txt`, after `idf_component_register()`:

```cmake
tenbyo_extra_font(ExtraFont.h main.cpp screens.cpp)   # add SMALL_KANJI for 8px kanji
```

For [text that arrives at run time](#text-that-arrives-at-run-time), put `RANGES` after the files: `tenbyo_extra_font(ExtraFont.h main.cpp RANGES kana jis1)`.

When one of these files changes, the build configures the project again and rebuilds the header if it lacks a character.

**Arduino IDE, Make, CI.** The IDE cannot run a tool before it builds. `--check` writes nothing and fails, naming the characters, when the header lacks one:

```sh
python3 extras/mkfont.py --check -o MySketch/ExtraFont.h MySketch/MySketch.ino
```

`--if-stale` in the same place rebuilds the header only then, for use in your own build scripts. Give both the same `--range` options that made the header: one made with other ranges is out of date.

## Requirements

- RAM: about 2 KB for the canvas and the panel driver. `Shell` brings it to about 3.3 KB, plus your screens. An Arduino Uno R3 (2 KB) cannot run it.
- Boards: CI compiles the examples with the Arduino core for ESP32, ESP8266 (NodeMCU), Raspberry Pi Pico (two cores), Arduino MKR Zero and Arduino Uno R4 WiFi, with ESP-IDF for ESP32 (5.3) and ESP32-S3 (6.1), and for 64-bit Arm Linux.
- Flash: up to about 50 KB for everything, including the Latin fonts and the floating-point routines they pull in (measured for Cortex-M0+). The linker normally drops what you do not call.
- Speed: a full redraw takes about 26 ms at 400 kHz I2C (calculated).

Not covered: panels other than 128×64, colour or grey, touch.

## Layout rules

- The top 16 px belong to the header. That is where yellow/blue panels change colour.
- The other 48 px are four rows of 12 px.
- Kanji need the 10 px font.

## Development

`sh extras/test/run.sh` runs the host tests. After an intended change in appearance, update the reference with `sh extras/test/run.sh golden > extras/test/golden.txt`.

The [website](https://tenbyo.koeda.me/) is in `extras/web`. `python3 extras/web/site.py` builds it into `extras/web/dist` and needs Node.js as well as Python; the words are in `extras/web/text`. After changing the drawing code, run `sh extras/web/build.sh` first.

## Contributing

Issues and pull requests are welcome, above all reports from real hardware. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

Code: [MIT](LICENSE). The 8px and 10px glyphs come from Fusion Pixel Font, Copyright (c) 2022 TakWolf, under the [SIL Open Font License 1.1](extras/fonts/OFL.txt). See [NOTICE.md](NOTICE.md), which also lists the trademarks of the boards and standards named here.
