// The smallest useful sketch: a settings list driven by three buttons.
#include <TenbyoI2C.h>
#include <TenbyoInput.h>
using namespace tenbyo;

const int PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27;   // change to match your board

SSD1306_I2C oled;      // I2C address 0x3C. For 0x3D: SSD1306_I2C oled(Wire, 0x3D);
Canvas c;
Keys keys;
List list;
Toast toast;
bool light = true, sound = false;
uint32_t last;

void setup() {
  pinMode(PIN_UP, INPUT_PULLUP);
  pinMode(PIN_DOWN, INPUT_PULLUP);
  pinMode(PIN_OK, INPUT_PULLUP);
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);                  // no answer: check wiring and address
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;                       // this pace also debounces the buttons
  float dt = now - last; last = now;

  keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), pressed(PIN_OK), dt);
  const Item items[] = {{"Light", Icon::Sun, &light}, {"Sound", Icon::Bell, &sound}, {"Version", Icon::Info, TENBYO_VERSION}};

  if (keys.step) list.move(keys.step, 3);
  if (keys.ok && list.sel == 0) light = !light;
  if (keys.ok && list.sel == 1) sound = !sound;
  if (keys.ok && list.sel == 2) toast.show("Up to date");

  c.clear();
  header(c, "Settings");
  list.draw(c, items, 3, dt);
  toast.draw(c, dt);
  oled.show(c);
}
