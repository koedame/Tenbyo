// SPDX-License-Identifier: MIT
#include "Arduino.h"
#include <TenbyoLinux.h>
#include <stdarg.h>
#include <stdio.h>
using namespace tenbyo;

enum { I2C_FD = 1001, CHIP_FD, LINE_FD };
static FakePanel ram;
static bool answers = true, readFails = false;   // readFails: the button lines answer the read with an error but leave the bits set
static int passes = 0, failures = 0;     // let `passes` writes through, then fail the next `failures`
static int address = 0, closed = 0;
static size_t longest = 0;
static uint64_t down = 0, flags = 0;
static uint32_t offsets[3];

extern "C" {
int __wrap_open(const char* path, int, ...) {
  return !strcmp(path, "/dev/i2c-1") ? I2C_FD : !strcmp(path, "/dev/gpiochip0") ? CHIP_FD : -1;
}
int __wrap_close(int) { closed++; return 0; }
int __wrap_ioctl(int fd, unsigned long request, ...) {
  va_list a; va_start(a, request); unsigned long arg = va_arg(a, unsigned long); va_end(a);
  if (fd == I2C_FD && request == I2C_SLAVE) { address = (int)arg; return 0; }
  if (fd == CHIP_FD && request == GPIO_V2_GET_LINE_IOCTL) {
    auto* r = (gpio_v2_line_request*)arg;
    for (uint32_t i = 0; i < r->num_lines && i < 3; i++) offsets[i] = r->offsets[i];
    flags = r->config.flags; r->fd = LINE_FD; return 0;
  }
  if (fd == LINE_FD && request == GPIO_V2_LINE_GET_VALUES_IOCTL) {
    auto* v = (gpio_v2_line_values*)arg; v->bits = down & v->mask; return readFails ? -1 : 0;
  }
  return -1;
}
ssize_t __wrap_write(int fd, const void* data, size_t n) {
  if (fd != I2C_FD || !answers) return -1;
  if (passes > 0) passes--;
  else if (failures > 0) { failures--; return -1; }
  auto* b = (const uint8_t*)data;
  if (n > longest) longest = n;
  if (b[0] == 0x40) for (size_t i = 1; i < n; i++) ram.data(b[i]);
  else ram.cmd(b + 1, (int)n - 1);
  return (ssize_t)n;
}
}

#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); return 1; } } while (0)

template <class P> static int draws(bool sh) {
  ram = FakePanel(); ram.sh = sh;
  P oled; CHECK(oled.begin()); CHECK(address == 0x3C);
  Canvas c; List list; bool on = true;
  const Item items[] = {{"Light", Icon::Sun, &on}, {"Volume", Icon::Bell, "4/5"}};
  for (int i = 0; i < 40; i++) {
    if (i % 10 == 0) list.move(1, 2);
    c.clear(); header(c, "Settings"); list.draw(c, items, 2, 16); oled.show(c);
    CHECK(ram.equals(c.buf));
  }
  return 0;
}

template <class P> static int recovers(bool sh) {
  Canvas a, b; header(a, "Before"); a.rect(10, 30, 40, 20); header(b, "After"); b.rect(60, 12, 50, 40);
  for (int k = 0; k < 24; k++) {
    ram = FakePanel(); ram.sh = sh; passes = failures = 0;
    P oled; CHECK(oled.begin()); CHECK(oled.show(a)); CHECK(ram.equals(a.buf));
    passes = k; failures = 1; oled.show(b); passes = failures = 0;
    CHECK(oled.show(b)); CHECK(ram.equals(b.buf));
  }
  return 0;
}

static int sendFails() {
  Canvas c; header(c, "Hi"); c.rect(10, 30, 40, 20);
  ram = FakePanel(); passes = failures = 0;
  { SSD1306_I2C oled; CHECK(oled.begin()); failures = 1; CHECK(!oled.show(c)); failures = 0; CHECK(oled.show(c)); CHECK(ram.equals(c.buf)); }
  { SSD1306_I2C oled; failures = 1; CHECK(!oled.begin()); failures = 0; CHECK(oled.begin()); }
  { LinuxI2C bus; uint8_t one[1] = {0xAF}; CHECK(bus.probe()); failures = 1; CHECK(!bus.command(one, 1)); failures = 1; CHECK(!bus.data(one, 1)); failures = 0; CHECK(bus.command(one, 1)); }
  return 0;
}

int main() {
  if (draws<SSD1306_I2C>(false) || draws<SH1106_I2C>(true)) return 1;
  CHECK(closed == 2); CHECK(longest == 1 + 128);
  if (recovers<SSD1306_I2C>(false) || recovers<SH1106_I2C>(true)) return 1;
  { LinuxI2C bus; uint8_t big[Width + 1] = {}; CHECK(bus.probe()); CHECK(bus.data(big, Width)); CHECK(!bus.data(big, Width + 1)); CHECK(!bus.command(big, Width + 1)); }
  answers = false; { SSD1306_I2C oled; CHECK(!oled.begin()); } answers = true;
  { SSD1306_I2C oled("/dev/none"); CHECK(!oled.begin()); }
  { SSD1306_I2C oled("/dev/i2c-1", 0x3D); CHECK(oled.begin()); CHECK(address == 0x3D); }
  if (sendFails()) return 1;
  Buttons b;
  CHECK(!b.pressed(0)); CHECK(!b.begin({})); CHECK(!b.begin({17}, "/dev/none"));
  CHECK(b.begin({17, 27, 22})); CHECK(!b.begin({5}));
  CHECK(offsets[0] == 17 && offsets[1] == 27 && offsets[2] == 22);
  CHECK(flags == (GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_BIAS_PULL_UP | GPIO_V2_LINE_FLAG_ACTIVE_LOW));
  down = 2; CHECK(!b.pressed(0) && b.pressed(1) && !b.pressed(2));
  readFails = true; CHECK(!b.pressed(0) && !b.pressed(1) && !b.pressed(2)); readFails = false; CHECK(b.pressed(1));
  puts("ok: Linux I2C and buttons");
}
