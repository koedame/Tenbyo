---
name: tenbyo
description: Build user interfaces for 128x64 monochrome OLED panels (SSD1306, SH1106) in Arduino sketches with the Tenbyo library. Use when a sketch needs menus, settings pages, number or text entry, charts, gauges, alerts or QR codes on such a panel, or when a sketch already includes Tenbyo.h.
---

# Tenbyo

Tenbyo draws finished UI parts into a 1024-byte frame buffer (`Canvas`) and sends the changed columns to the panel.
The headers in `src/` are the API reference. Read the one you need before calling something that is not shown here;
do not guess names. If the library is not on this machine, get it from https://github.com/koedame/Tenbyo.

## Check first

- The panel is 128x64 and monochrome. Other sizes, colour, grey and touch are not supported.
- The board has more than 2 KB of RAM. An Arduino Uno R3 cannot run it. `Shell` needs about 3.3 KB plus the screens.
- Version 0.4.0 has not been tried on real hardware. Tell the user this.

## Choose the headers

| Need | Header |
|---|---|
| I2C panel: `SSD1306_I2C`, `SH1106_I2C` | `TenbyoI2C.h` |
| SPI panel: `SSD1306_SPI`, `SH1106_SPI` | `TenbyoSPI.h` |
| Draw through U8g2 or Adafruit_SSD1306 | `TenbyoAdapters.h` |
| `pressed(pin)` and `Encoder` | `TenbyoInput.h` |
| Time, IP, PIN and text editors | `TenbyoEntry.h` |
| Screen stack, alerts, idle stages, settings from a table | `TenbyoShell.h` |
| QR codes, up to 53 bytes | `TenbyoQR.h` |

Start from the closest sketch in `examples/`: `HelloMenu` for one screen, `Station` for a whole product with `Shell`,
`RotaryEncoder` and `OneButton` for other inputs.

## Frame loop

1. Call exactly one of `keys.buttons()`, `keys.encoder()` or `keys.single()` per frame, about every 16 ms.
2. Update the state from `keys.step`, `keys.value`, `keys.ok` and `keys.back`.
3. `c.clear()`, draw everything again, then `oled.show(c)`.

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

Compile the sketch for the user's board, for example `arduino-cli compile --fqbn <board> <sketch>`. Say that it was
compiled, not that it works on the panel, unless someone has seen it on the panel.
