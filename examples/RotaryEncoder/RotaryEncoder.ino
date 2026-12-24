// Edits a value with one decimal place using a rotary encoder (KY-040 and similar).
#include <TenbyoI2C.h>
#include <TenbyoInput.h>
using namespace tenbyo;

const int PIN_A = 25, PIN_B = 26, PIN_SW = 27;       // change to match your board

SSD1306_I2C oled;
Canvas c;
Keys keys;
Encoder encoder;
Toast toast;
int target = 235;                                    // 23.5: one implied decimal
float shown = 235;
uint32_t last;

void setup() {
  pinMode(PIN_SW, INPUT_PULLUP);
  encoder.begin(PIN_A, PIN_B);                       // swap the pins if it turns the wrong way
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last; last = now;

  keys.encoder(encoder.take(), pressed(PIN_SW), dt);
  target = constrain(target + keys.value * 5, 150, 300);
  if (keys.ok) toast.show("Saved");
  if (keys.back) target = 235;                       // hold the knob to restore the default
  shown = approach(shown, target, dt, 60);

  c.clear();
  header(c, "Room target", "Hold: reset");
  ruler(c, shown, 150, 300, 5, "℃", 1);
  toast.draw(c, dt);
  oled.show(c);
}
