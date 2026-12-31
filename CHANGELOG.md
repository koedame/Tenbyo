# Changelog

## Unreleased
- A test can ask what is on the screen: set `c.onText`, and it is called with each string as it is drawn, with its place. A time and each field of a time editor come whole, a scrolling label comes once, and strings outside the panel or the clip are left out. Pixels are drawn as before.
- READMEs and website: with every feature and the Latin fonts, the library takes up to about 50 KB of flash on a Cortex-M0+, not the 32 KB they said.
- Website: the third-party code that the compiler puts into `kit.js` is listed with its licenses in `THIRD-PARTY.txt`, linked from the footer.

## 0.10.0
- Fixed: a device left alone for about 3 days (at 16 ms a frame, sooner with shorter frames) stopped moving its burn-in guard, so the same pixels stayed lit. The blinking of alerts, the scrolling of long labels, the cursor of text entry and `shell.ms` stopped the same way, and with frames of 1 ms an off time of 6 hours was never reached. Elapsed times are now counted in whole milliseconds.
- `shell.ms` is now written by every `frame()`, so setting it no longer restarts it: use an `Elapsed` of your own for that. After about 49 days it goes back by about 9 hours.
- The time given to `Screen::guard` is still the idle time, but after 9 hours it goes back and forth between 4.7 and 9 hours, so that the picture moves on without a jump.
- `Elapsed` counts a time added up frame by frame without stopping, for screens of your own. The `HotPlate` example uses it; if you copied its `idle_`, do the same.
- If a sketch has `using namespace tenbyo;` and its own global named `Elapsed`, rename it or write `::` in front of it.
- Buttons pressed together can be read apart from single presses: set `keys.chordMs`, and `keys.chord` names the buttons that went down together, for one frame, while none of them does what it does alone. It is 0 by default, and then buttons act as before, without waiting. It works with `buttons()`. With `Shell`, a chord does not close an alert.
- `shell.toast` takes a third argument, `onTop`. With `true`, the toast is drawn over an alert, so the result of something that works on any screen is seen at once. Without it, a toast raised during an alert still waits until the alert is closed.
- `extras/sheet.py` puts saved screens side by side in one picture, three to a row, each under its file name: `python3 extras/sheet.py shots sheet.png`. It takes the files of `savePNG` and `extras/remote.py` and needs no Python packages.
- `InfoList` can head a group of rows: `Row("Sensors").heading()` shows its label alone, between two rules, so it is not taken for a row whose value is missing. It counts as a row, in arrays and in functions. Lists without headings draw as before.
- For text that arrives at run time, such as the name of a device, `extras/mkfont.py` takes `--range kana` and `--range jis1` and puts those characters in the extra font besides the ones of your sources: `custom_tenbyo_ranges` in PlatformIO, `RANGES` in `tenbyo_extra_font()`. A header records its ranges, and `--check` and `--if-stale` count one made with other ranges as out of date. The README lists the flash each takes.
- `keys.okDown` is true in the frame in which OK goes down, with three or four buttons, a knob or one button. `ok` comes later, as before. With `Shell`, the press that wakes a guarded panel or closes an alert gives no `okDown`, and when a screen pushes a screen or raises an alert or a question as OK goes down, the rest of that press does nothing.
- `PressClock` holds the time a press began, noted by a pin-change interrupt, and reports a press that was over before the frame looked. On the Arduino core `timePresses(pin, clock)` in `TenbyoInput.h` attaches the interrupt; elsewhere call `edge()` from your own. See the `Stopwatch` example.
- Fixed: with four buttons, letting go of OK after holding it to confirm a settings action closed the alert the action raised, or asked for the confirmation again. The same release no longer closes an alert or answers a question that a screen raised while OK was held.
- If a sketch has `using namespace tenbyo;` and its own global named `PressClock` or `timePresses`, rename it or write `::` in front of it.
- Website: the wiring step of Get started now says how to connect an SPI panel. It named only the I2C pins.
- Website: the advice for a panel that stays dark now says it is for I2C panels and works with the SH1106 too. It showed an `SSD1306_I2C` line whatever panel was chosen.
- Website and `list_components`: the code for the read-only list now calls it `info` and says that it is an `InfoList`. It called it `list`, which in a sketch is usually a `List` and does not take rows.

## 0.9.0
- `bars` takes `peak` as a last argument, the largest value of each bar. A line as wide as the bar marks it, so readings that come and go can be compared. Calls without it draw as before.
- `InfoList` can show long values whole: set `info.wrap = true`, and a value that does not fit beside its name goes on the lines below it, right-aligned. It breaks as `wrapLine` does, and at `\n`. One line then moves at a time and `top` counts lines. Without it, lists draw as before.
- `Icon::Bluetooth` is now a device sending a signal. It no longer draws the Bluetooth logo, which is a trademark of Bluetooth SIG. The name of the icon is the same.
- `Shell` has a `status` that the headers of `Form` and of `ask` show, so a battery stays in sight on settings pages and questions: `shell.status.battery = 80;`. In an editor the icon of the setting stands left of it. Until `status` is set, these screens draw as before.
- `header(c, title, status)` takes an icon as a fourth argument.
- `Setting::page` takes a fourth argument, the value shown on the row that opens your screen, such as the time until power off or the battery level. The string is read on every draw, so write into your own buffer and the row follows. Calls without it draw as before.
- A `List` row with both a value and a mark, such as `Item("Battery", Icon::Battery, "80%").sub()`, now shows both, the value left of the mark. Before, the mark was left out.
- `InfoList` reads out names and values that do not fit on one screen, such as device information. Give it an array of `Row{label, value}`, or a function that is asked only for the rows on screen. One row moves at a time with any of the three inputs, it wraps around like `List`, and a rail at the right stands clear of the values. Four rows or fewer look as they do with `row`.
- If a sketch has `using namespace tenbyo;` and its own global named `Row` or `InfoList`, rename it or write `::` in front of it.

## 0.8.0
- `calendar` draws a month under the header: a row of weekdays, then four to six weeks. The selected day is filled, today stands between brackets, and a bit of `marks` puts a dot on a day that has something on it. The week starts on Sunday, or on Monday with `mondayFirst`. A month of six weeks sets its rows 7 px apart instead of 8.
- `Date` holds a year, a month and a day, and `addDays` moves one by any number of days across months and years, so a knob or two buttons can walk through the calendar.
- If a sketch has `using namespace tenbyo;` and its own global named `calendar`, `addDays` or `Date`, rename it or write `::` in front of it.
- 57 more icons, 128 in all: actions such as `Search`, `Edit`, `Undo` and `Help`, media keys, `Battery`, `Usb`, `SdCard`, measuring (`Gauge`, `Stopwatch`, `Wave`, `Pulse`), weather and everyday things. They come after `CheckOff`, so the numbers of the earlier icons stay the same.
- `countdown` can share the screen with `softkeys`: a new argument `h` is the number of rows it may use under the header, so `BodyH - RowH` leaves the bottom row free. Another, `decimals`, counts tenths or hundredths of a second for a stopwatch. Calls without them draw as before.
- `shell.alert` takes a fourth argument, `anyKey`. With `true`, any button or a turn of the knob closes the alert, and the screen below sees nothing of that press. Buttons that were already down when the alert came up do not close it. Without it, only OK and Back close it, as before.
- `Item::signal(0-4)` puts the signal strength at the right edge of a `List` row, so a list of access points or devices needs nothing else. A switch, value or mark on the same row moves left.
- A PC can save the screen of a running board as a PNG file and press its buttons over serial: `Remote` in `TenbyoRemote.h` on the board, `extras/remote.py` on the PC, and the `RemoteScreen` example. The picture has the same form as the one from `savePNG`.
- `savePNG` in `TenbyoPNG.h` writes a `Canvas` to a PNG file on a PC, so you can look at your own screens without a board. The README shows how to feed key presses and save each screen.
- The extra font no longer goes stale unnoticed. `extras/mkfont.py --check` fails when the header lacks a character of your sources, and `--if-stale` rebuilds it only then. Neither needs pillow, fonttools or brotli while the header is up to date.
- The build can do it: `extras/pio_font.py` for PlatformIO (Arduino and ESP-IDF) and the CMake function `tenbyo_extra_font()` for ESP-IDF. See "Keep the font up to date" in the README.
- A header now notes the characters that are in no font, so that they do not count as missing. A header made by 0.7.0 or earlier from such characters is reported as out of date until it has been rebuilt once.

## 0.7.0
- Eight charts: `pie` (also a ring with a value in the middle), `hbars` (a ranking), `boxes` (box plots), `ranges` (lowest and highest), `compare` (two lines on one scale), `scatter`, `heatmap` and `dial` (a half-circle meter). They tell parts from each other by pattern, since there is no colour.
- `Quartiles::of` works out the five values of a box plot from measurements in any order, without allocating memory. It compares every pair, so call it when the data changes, not on every frame.
- Fixed: `trend` in a box too narrow for its numbers draws nothing. It used to cut their digits off, so the number read as another one. In a box lower than 16 px only the highest value is written.
- If a sketch has `using namespace tenbyo;` and its own global named `pie`, `hbars`, `boxes`, `ranges`, `compare`, `scatter`, `heatmap`, `dial`, `Amount`, `Range` or `Quartiles`, rename it or write `::` in front of it.
- Website and `list_components`: the charts have their own group, `Chart`. `Bars` and `Trend` moved there from `Show`.

## 0.6.0
- `dialog` draws a question above its answers, and `shell.ask` shows one over any screen. It starts on the answer that changes nothing, and Back means that answer too. Until now `Shell` had only an alert with one way out.
- `Item::check` marks a row as on or off when any number of rows can be on. Two new icons, `CheckOn` and `CheckOff`.
- `countdown` shows the time left with a bar, or a stopwatch without one. The digits keep their places as the seconds pass.
- `toast.level` and `shell.level` show the value a knob is changing, with its icon and a bar, over any screen.
- If a sketch has `using namespace tenbyo;` and its own global named `dialog` or `countdown`, rename it or write `::` in front of it.
- Fixed: `spinner` keeps its shape while it turns. Its dots were unevenly spaced, so they ran together on one side and came apart on the other. It is now an open ring, the same from every side.
- `Status` has a new field `busy`: set it to the milliseconds since the work began and `header` shows the spinner at the right. A spinner drawn over the header by hand cannot be seen in the `band` theme and has leader dots inside it in `link`.
- Fixed: a time that is negative, infinite or not a number can be given to `spinner`, `busy`, `marquee`, `alarm` and `route`. It counts as zero.

## 0.5.0
- Six new components for devices that measure and connect: `tiles` (two or three readings at once), `trend` (a graph with its own scale, gaps and a limit), `progress`, `checklist` (steps that run by themselves), `route` (where a connection is cut) and `code` (letters and digits to type elsewhere, at twice the size).
- `NoValue` stands for a value that could not be measured. `format`, `readout`, `drift`, `tiles` and `trend` show it as `--` or a gap. It is the lowest `int32_t`, which `format` used to write as a number.
- `formatAge` writes how old a value is: `45s`, `12m`, `3h`, `2d`.
- If a sketch has `using namespace tenbyo;` and its own global named `tiles`, `trend`, `progress`, `checklist`, `route`, `code`, `Reading`, `NoValue` or `formatAge`, rename it or write `::` in front of it.
- Fixed: the ESP-IDF instructions in the README and in `get_starter` of the MCP server now say `REQUIRES Tenbyo esp_timer`. With `REQUIRES Tenbyo` alone, the starter program did not build.
- READMEs: how to install the packages of the font tool where `pip` refuses to install system-wide, as on Raspberry Pi OS.
- READMEs and CONTRIBUTING: building the website and its tests need Node.js as well as Python.
- Fixed: `extras/web/site.py` runs on Python 3.11 too. It stopped with a syntax error on versions before 3.12.
- MCP server: the list of files is now in the description of the `path` argument of `get_file`, so the description of the tool itself stays short.

## 0.4.0
- First public version.
- Renamed from KomaUI to Tenbyo. Headers are now `Tenbyo*.h` and the namespace is `tenbyo`.
- Fixed: the MCP server now takes a JSON-RPC batch (an array of requests) from clients of version 2025-03-26, which that version requires, and answers with an array. A batch holds 1 to 10 messages and cannot include `initialize`; the other versions still refuse a batch with 400.
- Fixed: with a single button, a number in a settings page can now be lowered. A tap at the top goes to the bottom (`Keys::upOnly` tells editors that values can only go up); the other inputs still stop at the ends.
- Fixed: a choice in a settings page is no longer cut at 20 options. Only the rows on screen are asked for (new `List::draw` overload that takes a function). A page still holds up to 20 rows.
- Fixed: with four buttons, Back closes the "hold to confirm" question of an action. With three buttons or an encoder, the Back that a long press makes while OK is held is still ignored, so a hold can finish.
- Fixed: a send that fails once no longer leaves the panel showing an old picture until that area changes. The panel remembers a part as shown only after it arrived, so the next `show` sends it again. `Shell::show` does the same for brightness and power, so a failed wake-up from off is repeated.
- Changed: `show`, `begin`, `contrast` and `power` of the panels, and `Shell::show`, now return `bool` (`false` when a send failed; `begin` also when the panel did not answer). If you wrote your own bus class, `command` and `data` must return `bool` too, `true` only when every byte was delivered. Code that ignores the results keeps working.
- Fixed: the ESP-IDF and Linux buses no longer drop more than 128 bytes silently; they report a failure. Calling `show` before `begin`, or after a failed `begin`, now sends the whole picture instead of comparing with memory that was never set.
- Fixed: `header`, `List`, `Message` and `TextEntry` now draw inside the clip the caller set and put that clip back afterwards, instead of clearing it. `setClip` is cut to the panel, so a clip reaching past it can no longer write outside the buffer.
- Fixed: `wifiText` refuses a buffer of 0 bytes or less, `frame` draws nothing when its width or height is 0, and `profile` and the settings list no longer write past their text buffer when the unit is long. New `append(end, s, limit)` stops at `limit`.
- Fixed: small kana (ぁぃぅぇぉ ァィゥェォ) no longer start a wrapped line.
- ESP-IDF 5.3 and later: `TenbyoIDF.h`, and the library works as a component.
- Raspberry Pi with Linux: `TenbyoLinux.h` for `/dev/i2c-1` and buttons on GPIO.
- MCP server at `https://tenbyo.koeda.me/mcp`, a Gemini CLI extension, and setup for Codex, GitHub Copilot, Cursor and OpenCode.
- `server.json` and a workflow that lists the MCP server in the MCP Registry as `io.github.koedame/Tenbyo` when a release tag is pushed. `get_file` and `get_starter` describe their results with an `outputSchema` and return `structuredContent`.

## 0.3.0
- 18 more component demos: launcher, status bar, rows, scrolling labels, busy, message, choice, alarm, empty state, key hints, bars, gauges, log, field and text entry, QR codes, images.
- `TenbyoShell.h`: screen stack, alerts, idle stages and settings pages generated from a table.
- 53 more icons, custom icons, scaled icons, `extras/mkimage.py`.
- Four-key input with a separate Back key.
- `Station` example.

## 0.2.0
- Renamed from Oled96 to KomaUI.
- Themes: `link`, `band`, `quiet`.
- Input: three buttons, rotary encoder, single button.
- Panels: SSD1306 and SH1106 over I2C or SPI, plus U8g2 and Adafruit_SSD1306 adapters.
- Built-in Latin-1 font, with a tool that adds only the characters a sketch uses.
- Implied decimals for `readout`, `ruler` and `drift`.

## 0.1.0
- First sample.
