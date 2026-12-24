// A complete small product built from Shell, Form and the entry editors. Three buttons.
// ExtraFont.h: python3 extras/mkfont.py -o examples/Station/ExtraFont.h examples/Station/App.h
#include <TenbyoI2C.h>
#include <TenbyoInput.h>
#include "App.h"
#include "ExtraFont.h"

const int PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27;   // change to match your board

bool station::japanese = true;                       // false for English
station::Data station::data;
SSD1306_I2C oled;
station::App app;
uint32_t last;

void setup() {
  pinMode(PIN_UP, INPUT_PULLUP);
  pinMode(PIN_DOWN, INPUT_PULLUP);
  pinMode(PIN_OK, INPUT_PULLUP);
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);
  useExtraFont();
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last; last = now;
  app.shell.keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), pressed(PIN_OK), dt);
  app.frame(dt > 100 ? 100 : dt);
  app.shell.show(oled);
}
