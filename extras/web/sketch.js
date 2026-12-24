// The sketches offered on the page. test.mjs prints them all so that CI can compile them.
export const PANELS = [
  { id: 'ssd1306_i2c', include: '#include <TenbyoI2C.h>', object: 'SSD1306_I2C oled;', kind: 'i2c' },
  { id: 'ssd1306_spi', include: '#include <TenbyoSPI.h>', object: 'SSD1306_SPI oled(5, 16, 17);  // CS, DC, RST', kind: 'spi' },
  { id: 'sh1106_i2c', include: '#include <TenbyoI2C.h>', object: 'SH1106_I2C oled;', kind: 'i2c' },
  { id: 'sh1106_spi', include: '#include <TenbyoSPI.h>', object: 'SH1106_SPI oled(5, 16, 17);  // CS, DC, RST', kind: 'spi' },
  { id: 'u8g2', include: '#include <U8g2lib.h>\n#include <Wire.h>\n#include <TenbyoAdapters.h>', object: 'U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);', kind: 'u8g2' },
  { id: 'adafruit', include: '#include <Wire.h>\n#include <Adafruit_SSD1306.h>\n#include <TenbyoAdapters.h>', object: 'Adafruit_SSD1306 oled(128, 64, &Wire, -1);', kind: 'adafruit' },
];
// In the order of the input modes in web.cpp.
export const INPUTS = [
  { pins: 'const int PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27;', object: '',
    setup: '  pinMode(PIN_UP, INPUT_PULLUP);\n  pinMode(PIN_DOWN, INPUT_PULLUP);\n  pinMode(PIN_OK, INPUT_PULLUP);',
    read: 'keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), pressed(PIN_OK), dt);' },
  { pins: 'const int PIN_A = 25, PIN_B = 26, PIN_SW = 27;', object: 'Encoder encoder;\n',
    setup: '  pinMode(PIN_SW, INPUT_PULLUP);\n  encoder.begin(PIN_A, PIN_B);',
    read: 'keys.encoder(encoder.take(), pressed(PIN_SW), dt);' },
  { pins: 'const int PIN_BTN = 0;', object: '', setup: '  pinMode(PIN_BTN, INPUT_PULLUP);', read: 'keys.single(pressed(PIN_BTN), dt);' },
];
export const THEMES = ['link', 'band', 'quiet'];
const BEGIN = {
  i2c: '  Wire.begin();\n  Wire.setClock(400000);\n  while (!oled.begin()) delay(500);',
  spi: '  SPI.begin();\n  oled.begin();',
  u8g2: '  oled.begin();',
  adafruit: '  while (!oled.begin(SSD1306_SWITCHCAPVCC, 0x3C)) delay(500);',
};
const SHOW = { i2c: 'oled.show(c);', spi: 'oled.show(c);', u8g2: 'showU8g2(oled, c);', adafruit: 'showAdafruit(oled, c);' };

export const sketch = (panel, input, theme) => `${panel.include}
#include <TenbyoInput.h>
using namespace tenbyo;

${input.pins}

${panel.object}
Canvas c;
Keys keys;
List list;
${input.object}bool light = true, sound = false;
uint32_t last;

void setup() {
${input.setup}
${BEGIN[panel.kind]}
  setTheme(theme::${theme});
  last = millis();
}

void loop() {
  uint32_t now = millis();
  if (now - last < 16) return;
  float dt = now - last;
  last = now;

  ${input.read}
  if (keys.step) list.move(keys.step, 2);
  if (keys.ok) (list.sel == 0 ? light : sound) ^= true;

  const Item items[] = {{"Light", Icon::Sun, &light}, {"Sound", Icon::Bell, &sound}};
  c.clear();
  header(c, "Settings");
  list.draw(c, items, 2, dt);
  ${SHOW[panel.kind]}
}
`;
