// Shows every component, 5 seconds each, in all three themes. No buttons needed.
#include <TenbyoI2C.h>
#include "Demos.h"

SSD1306_I2C oled;
Canvas c;
Demos demos;
uint32_t last;

void setup() {
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last; last = now;
  const uint32_t n = now / 5000;
  const Theme* themes[] = {&theme::link, &theme::band, &theme::quiet};
  setTheme(*themes[n / Demos::COUNT % 3]);
  demos.draw(c, n % Demos::COUNT, now % 5000, dt);
  oled.show(c);
}
