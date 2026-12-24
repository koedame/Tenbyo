// A complete application with Japanese text and three buttons.
// ExtraFont.h was made with:
//   python3 extras/mkfont.py -o examples/HotPlate/ExtraFont.h examples/HotPlate/App.h
#include <TenbyoI2C.h>
#include <TenbyoInput.h>
#include "App.h"
#include "ExtraFont.h"

const int PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27;   // change to match your board

SSD1306_I2C oled;
App app;
uint32_t last;
int bright = 0;

void setup() {
  pinMode(PIN_UP, INPUT_PULLUP);
  pinMode(PIN_DOWN, INPUT_PULLUP);
  pinMode(PIN_OK, INPUT_PULLUP);
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);
  useExtraFont();
  app.japanese = true;                               // false for English
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last; last = now;
  app.keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), pressed(PIN_OK), dt);
  app.frame(dt > 100 ? 100 : dt);
  if (app.bright != bright) {
    static const uint8_t LEVEL[] = {1, 40, 90, 143, 255};
    bright = app.bright;
    oled.contrast(LEVEL[bright - 1]);
  }
  oled.show(app.c);
}
