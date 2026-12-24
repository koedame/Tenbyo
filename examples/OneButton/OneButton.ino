// Everything with a single button: tap = next, hold = select, double tap = back.
#include <TenbyoI2C.h>
#include <TenbyoInput.h>
using namespace tenbyo;

const int PIN_BTN = 0;                               // BOOT button on many ESP32 boards

SSD1306_I2C oled;
Canvas c;
Keys keys;
List list;
Hold hold;
Toast toast;
bool asking = false;
uint32_t last;

void setup() {
  pinMode(PIN_BTN, INPUT_PULLUP);
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last; last = now;
  keys.single(pressed(PIN_BTN), dt);

  c.clear();
  if (asking) {
    if (keys.step || keys.back) asking = false;
    if (hold.update(keys.okHeld, dt)) { asking = false; toast.show("Log erased"); }
    header(c, "Erase log", "Tap: back", Icon::Warn);
    hold.draw(c, "Erase everything?", "This can't be undone.", "Hold to erase");
  } else {
    const Item items[] = {{"Erase log", Icon::Cross}, {"About", Icon::Info}};
    if (keys.step) list.move(keys.step, 2);
    if (keys.ok && list.sel == 0) { asking = true; hold.reset(); }
    if (keys.ok && list.sel == 1) toast.show("Tenbyo " TENBYO_VERSION, Icon::Info);
    header(c, "Menu", "Hold: select");
    list.draw(c, items, 2, dt);
  }
  toast.draw(c, dt);
  oled.show(c);
}
