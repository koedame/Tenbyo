// SPDX-License-Identifier: MIT
#include <TenbyoLinux.h>
#include <stdio.h>
#include <chrono>
#include <thread>
using namespace tenbyo;

int main() {
  SSD1306_I2C oled;
  Buttons buttons;
  if (!oled.begin()) { fprintf(stderr, "No answer from 0x3C on /dev/i2c-1\n"); return 1; }
  if (!buttons.begin({17, 27, 22})) { fprintf(stderr, "Cannot read the buttons through /dev/gpiochip0\n"); return 1; }

  Canvas c;
  Keys keys;
  List list;
  bool light = true, sound = false;
  auto last = std::chrono::steady_clock::now();
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(16));
    auto now = std::chrono::steady_clock::now();
    float dt = std::chrono::duration<float, std::milli>(now - last).count();
    last = now;

    keys.buttons(buttons.pressed(0), buttons.pressed(1), buttons.pressed(2), dt);
    if (keys.step) list.move(keys.step, 2);
    if (keys.ok) (list.sel == 0 ? light : sound) ^= true;

    const Item items[] = {{"Light", Icon::Sun, &light}, {"Sound", Icon::Bell, &sound}};
    c.clear();
    header(c, "Settings");
    list.draw(c, items, 2, dt);
    oled.show(c);
  }
}
