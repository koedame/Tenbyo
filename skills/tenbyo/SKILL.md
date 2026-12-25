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
- Real hardware: only a plain ESP32 (ESP32-D0WD-V3) with a 128×64 SSD1306 on I2C, Arduino core, has been tried. SH1106, SPI panels, three- and four-button input, the rotary encoder, ESP-IDF, Raspberry Pi and other boards have not. Tell the user this when their setup is not that one.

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
| `pressed(pin)` and `Encoder`, Arduino core only | `TenbyoInput.h` |
| Time, IP, PIN and text editors | `TenbyoEntry.h` |
| Screen stack, alerts, idle stages, settings from a table | `TenbyoShell.h` |
| QR codes, up to 53 bytes | `TenbyoQR.h` |

Start from the closest sketch in `examples/`: `HelloMenu` for one screen, `Station` for a whole product with `Shell`,
`RotaryEncoder` and `OneButton` for other inputs. For ESP-IDF start from `extras/esp-idf`, for a Raspberry Pi with Linux
from `extras/raspberry-pi/main.cpp`. The drawing code from the sketches works there unchanged.

## Frame loop

1. Call exactly one of `keys.buttons()`, `keys.encoder()` or `keys.single()` per frame, about every 16 ms.
2. Update the state from `keys.step`, `keys.value`, `keys.ok` and `keys.back`.
3. `c.clear()`, draw everything again, then `oled.show(c)`. It returns `false` when a send failed; keep calling it every frame and what did not arrive is sent again.

With `Shell`, do not clear or show the canvas yourself. Call one of `shell.keys.buttons()`, `shell.keys.encoder()` or
`shell.keys.single()`, then `shell.frame(dt)`, then `shell.show(oled)`. `Station` shows how to build the screens and the
settings table.

| Input | OK | Back |
|---|---|---|
| `keys.buttons()`, `keys.encoder()` | press | hold 500 ms |
| `keys.single()` | hold 500 ms | double tap |

`dt` is in milliseconds. Do not block inside the loop: input and animation stop while it waits.

## Rules

- Keep the top 16 px for `header()`. The other 48 px are four rows of 12 px. A QR code is the exception:
  it is 64x64 and uses the full height.
- Decimals are implied: pass `235` with `decimals = 1` to show `23.5`.
- Strings given to `toast()` and `alert()` must stay valid while they are shown.
- The built-in font covers Latin-1. For other scripts run
  `python3 extras/mkfont.py -o MySketch/ExtraFont.h MySketch/MySketch.ino`, include `ExtraFont.h`, and call
  `useExtraFont()` in `setup()`. Run it again whenever the text changes. An empty box on the panel means a missing
  character. The tool needs the Python packages pillow, fonttools and brotli.
- Use `theme::quiet` for a panel that is always on.
- `Form` does not save anything. Write to flash in its `changed` callback.
- The PIN screen in `Station` is a sample, not a security feature.

## Check the result

Compile for the user's board, for example `arduino-cli compile --fqbn <board> <sketch>`, `idf.py build`, or
`g++ -std=c++17 -Isrc src/*.cpp main.cpp` from the library folder on a Raspberry Pi. Say that it was
compiled, not that it works on the panel, unless someone has seen it on the panel.
