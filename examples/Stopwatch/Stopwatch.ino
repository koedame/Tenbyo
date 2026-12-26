#include <TenbyoI2C.h>
#include <TenbyoInput.h>
using namespace tenbyo;

const int PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27;

SSD1306_I2C oled;
Canvas c;
Keys keys;
PressClock press;
uint32_t last, since, kept;
bool running;

void setup() {
  pinMode(PIN_UP, INPUT_PULLUP);
  pinMode(PIN_DOWN, INPUT_PULLUP);
  timePresses(PIN_OK, press);
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last; last = now;

  keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), press.read(pressed(PIN_OK), now), dt);
  if (keys.okDown) {
    if (running) kept += press.at() - since;
    else since = press.at();
    running = !running;
  }
  if (keys.step > 0 && !running) kept = 0;
  uint32_t elapsed = kept + (running ? millis() - since : 0);

  c.clear();
  header(c, "Stopwatch");
  countdown(c, elapsed / 10, 0, false, BodyH - RowH, 2);
  softkeys(c, running ? "OK: stop" : "OK: start", nullptr, running ? nullptr : "Down: reset");
  oled.show(c);
}
