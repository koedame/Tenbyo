// 4-wire SPI panel. For the 1.3" SH1106 use SH1106_SPI; for I2C SH1106 use SH1106_I2C from TenbyoI2C.h.
#include <TenbyoSPI.h>
using namespace tenbyo;

const int PIN_CS = 5, PIN_DC = 16, PIN_RST = 17;     // SCK and MOSI are the board's SPI pins

SSD1306_SPI oled(PIN_CS, PIN_DC, PIN_RST);
Canvas c;

void setup() {
  SPI.begin();
  oled.begin();
}

void loop() {
  c.clear();
  header(c, "SPI", "8MHz", Icon::Bolt);
  readout(c, 1, 22, millis() / 100, "s", font::numL, 1);
  oled.show(c);
  delay(16);
}
