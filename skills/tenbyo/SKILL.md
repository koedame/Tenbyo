---
name: tenbyo
description: Build user interfaces for 128x64 monochrome OLED panels (SSD1306, SH1106) on ESP32, Raspberry Pi and Arduino boards with the Tenbyo C++ library. Use when a sketch, an ESP-IDF project or a Raspberry Pi program needs menus, settings pages, number or text entry, charts, gauges, alerts or QR codes on such a panel, or when the code already includes Tenbyo.h.
---

# Tenbyo

Tenbyo draws finished UI parts into a 1024-byte frame buffer (`Canvas`) and sends the changed columns to the panel.
The headers in `src/` are the API reference. Read the one you need before calling something that is not shown here;
do not guess names. If the library is not on this machine, get it from https://github.com/koedame/Tenbyo, or read the
headers and examples with `get_file` when the `tenbyo` MCP server is connected (`https://tenbyo.koeda.me/mcp`).

## Check first

- The panel is 128x64 and monochrome. Other sizes, colour, grey and touch are not supported.
- The board has more than 2 KB of RAM. An Arduino Uno R3 cannot run it. `Shell` needs about 3.3 KB plus the screens.
- Find out which platform the project uses before choosing headers: the Arduino core, ESP-IDF 5.3 or later, or Linux on
  a Raspberry Pi. A Raspberry Pi Pico is not a Linux board; it uses the Arduino core.

## Choose the headers

| Need | Header |
|---|---|
| I2C panel on the Arduino core: `SSD1306_I2C`, `SH1106_I2C` | `TenbyoI2C.h` |
| The same I2C panels on ESP-IDF, plus `buttonPin(pin)` and `pressed(pin)` | `TenbyoIDF.h` |
| The same I2C panels on Linux, plus `Buttons` | `TenbyoLinux.h` |
| SPI panel, Arduino core only: `SSD1306_SPI`, `SH1106_SPI` | `TenbyoSPI.h` |
| Draw through U8g2 or Adafruit_SSD1306 | `TenbyoAdapters.h` |
| `pressed(pin)`, `timePresses()` and `Encoder`, Arduino core only | `TenbyoInput.h` |
| Time, IP, PIN and text editors | `TenbyoEntry.h` |
| Screen stack, alerts, idle stages, settings from a table | `TenbyoShell.h` |
| QR codes, up to 53 bytes | `TenbyoQR.h` |
| Save a screen as a PNG file on a PC: `savePNG` | `TenbyoPNG.h` |
| Take screenshots of a running board over serial: `Remote`, then `extras/remote.py` | `TenbyoRemote.h` |

Start from the closest sketch in `examples/`: `HelloMenu` for one screen, `Station` for a whole product with `Shell`,
`RotaryEncoder` and `OneButton` for other inputs. For ESP-IDF start from `extras/esp-idf`, for a Raspberry Pi with Linux
from `extras/raspberry-pi/main.cpp`. The drawing code from the sketches works there unchanged.

## Frame loop

1. Call exactly one of `keys.buttons()`, `keys.encoder()` or `keys.single()` per frame, about every 16 ms.
2. Update the state from `keys.step`, `keys.value`, `keys.ok` and `keys.back`. To act the moment OK goes down, as a stopwatch does, use `keys.okDown`; for the time of that press, see the `Stopwatch` example (`PressClock`). For buttons pressed together, set `keys.chordMs = 80` and read `keys.chord` (`Keys::Up | Keys::Down`); every press then comes that much later, so leave it at 0 when there is no chord to read.
3. `c.clear()`, draw everything again, then `oled.show(c)`. It returns `false` when a send failed; keep calling it every frame and what did not arrive is sent again.

With `Shell`, do not clear or show the canvas yourself. Call one of `shell.keys.buttons()`, `shell.keys.encoder()` or
`shell.keys.single()`, then `shell.frame(dt)`, then `shell.show(oled)`. `Station` shows how to build the screens and the
settings table. To keep a battery or signal in every header, set `shell.status` (`Form` and `ask()` show it) and pass it
to `header()` on your own screens.

| Input | OK | Back |
|---|---|---|
| `keys.buttons()`, `keys.encoder()` | press | hold 500 ms |
| `keys.single()` | hold 500 ms | double tap |

`dt` is in milliseconds. Do not block inside the loop: input and animation stop while it waits.

## Rules

- Keep the top 16 px for `header()`. The other 48 px are four rows of 12 px. A QR code is the exception:
  it is 64x64 and uses the full height.
- Names and values that do not fit in four rows, only to be read, go in `InfoList`: `info.move(keys.step, n); info.draw(c, rows, n, dt)` with `Row{label, value}`. Set `info.wrap = true` when a value can be too long for one line, such as a company name. Where rows of different kinds share one list, put `Row("Sensors").heading()` before each group; an empty value is not a heading. Do not use `List` for this; it is for choosing.
- Decimals are implied: pass `235` with `decimals = 1` to show `23.5`.
- Strings given to `toast()`, `alert()` and `ask()` must stay valid while they are shown.
- `shell.toast()` waits while an alert is up. Pass `true` as the third argument to draw it over the alert.
- OK or Back closes an `alert()`. Pass `true` as the fourth argument to let any button close it; do not call `dismiss()` from your own key handling for that.
- The built-in font covers Latin-1. For other scripts run
  `python3 extras/mkfont.py -o MySketch/ExtraFont.h MySketch/MySketch.ino`, naming your own headers with text after
  the sketch, include `ExtraFont.h`, and call `useExtraFont()` in `setup()`. An empty box on the panel means a
  missing character. After changing text, run the same command with `--check` (fails if a character is missing) or
  `--if-stale` (rebuilds only then). In a PlatformIO or ESP-IDF project, let the build do it: see "Keep the font up to
  date" in the library's README. Only rebuilding needs the Python packages pillow, fonttools and brotli.
  Text that arrives at run time, such as the name of a device, is not in the sources: add `--range kana` and, for
  kanji, `--range jis1` (about 13 KB and 83 KB of flash; `jis1` does not fit an ESP8266).
- Use `theme::quiet` for a panel that is always on.
- `Form` does not save anything. Write to flash in its `changed` callback.
- `Setting::page(label, icon, screen, value)` shows `value` on the row. It is read on every draw, so keep it in a buffer that stays valid and write into it.
- The PIN screen in `Station` is a sample, not a security feature.

## Check the result

Look at the screens before writing to the board. Build the screen code on the PC, call `savePNG(shell.c, "home.png")`
(or pass your `Canvas`) and open the file. "See your screens on a PC" in the README has a program that presses keys and
saves each screen. To compare many at once, `python3 extras/sheet.py <folder> sheet.png` from the library folder puts them in one
picture under their names (no packages needed).

To test which screen is up, set `shell.c.onText` (or `onText` of your `Canvas`): it is called with each string as it is
drawn. Do not compare pixels for this. See "Ask what is on the screen" in the README.

For screens that only exist on a running board, add `Remote` (`TenbyoRemote.h`, example `RemoteScreen`) and run
`python3 extras/remote.py <port> home.png down ok next.png` from the library folder. It needs `pyserial`.

Compile for the user's board, for example `arduino-cli compile --fqbn <board> <sketch>`, `idf.py build`, or
`g++ -std=c++17 -Isrc src/*.cpp main.cpp` from the library folder on a Raspberry Pi. Say that it was
compiled, not that it works on the panel, unless someone has seen it on the panel.
