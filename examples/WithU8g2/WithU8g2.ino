// Draw with Tenbyo, send with U8g2. Useful when U8g2 already drives your panel.
#include <U8g2lib.h>
#include <Wire.h>
#include <TenbyoAdapters.h>
using namespace tenbyo;

U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);   // _F_ = full buffer
Canvas c;

void setup() { u8g2.begin(); }

void loop() {
  c.clear();
  header(c, "U8g2", "OK", Icon::Check);
  meter(c, 1, 32, 126, 10, millis() % 3000 / 3000.0f);
  showU8g2(u8g2, c);
}
