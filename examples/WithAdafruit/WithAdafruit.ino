// Draw with Tenbyo, send with Adafruit_SSD1306.
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include <TenbyoAdapters.h>

Adafruit_SSD1306 display(128, 64, &Wire, -1);
tenbyo::Canvas c;

void setup() {
  while (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) delay(500);
}

void loop() {
  c.clear();
  tenbyo::header(c, "Adafruit", "OK", tenbyo::Icon::Check);
  tenbyo::meter(c, 1, 32, 126, 10, millis() % 3000 / 3000.0f);
  tenbyo::showAdafruit(display, c);
}
