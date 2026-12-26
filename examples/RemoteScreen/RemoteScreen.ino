// Lets a PC save pictures of the screen of this board and press its buttons over serial.
// Upload this sketch, then run on the PC:
//
//   pip install pyserial
//   python3 extras/remote.py /dev/ttyUSB0 settings.png down ok up volume.png
#include <TenbyoI2C.h>
#include <TenbyoInput.h>
#include <TenbyoRemote.h>
#include <TenbyoShell.h>
using namespace tenbyo;

const int PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27, PIN_BACK = 14;   // change to match your board

SSD1306_I2C oled;      // I2C address 0x3C. For 0x3D: SSD1306_I2C oled(Wire, 0x3D);
bool light = true;
int volume = 6;
const Setting table[] = {
  Setting::flag("Light", Icon::Sun, &light),
  Setting::number("Volume", Icon::Speaker, &volume, 0, 10),
};
Form settings("Settings", table, 2);
Shell shell(settings);
Remote remote;
uint32_t last;

void reply(const char* s) { Serial.print(s); }

void setup() {
  Serial.begin(115200);                              // the speed extras/remote.py expects
  pinMode(PIN_UP, INPUT_PULLUP);
  pinMode(PIN_DOWN, INPUT_PULLUP);
  pinMode(PIN_OK, INPUT_PULLUP);
  pinMode(PIN_BACK, INPUT_PULLUP);
  Wire.begin();
  Wire.setClock(400000);
  while (!oled.begin()) delay(500);                  // no answer: check wiring and address
  last = millis();
}

void loop() {
  while (Serial.available()) remote.feed(Serial.read(), shell.c, reply);

  uint32_t now = millis();
  if (now - last < 16) return;                       // this pace also debounces the buttons
  float dt = now - last; last = now;

  remote.frame(dt);
  // A button counts as pressed when the pin says so or the PC does.
  shell.keys.buttons(pressed(PIN_UP) || remote.up, pressed(PIN_DOWN) || remote.down,
                     pressed(PIN_OK) || remote.ok, pressed(PIN_BACK) || remote.back, dt);
  shell.frame(dt);
  shell.show(oled);
}
