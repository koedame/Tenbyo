#pragma once
#include <stdint.h>
enum { U8G2_R0, U8X8_PIN_NONE = 255 };
struct U8G2_SSD1306_128X64_NONAME_F_HW_I2C {
  U8G2_SSD1306_128X64_NONAME_F_HW_I2C(int rotation, uint8_t reset = U8X8_PIN_NONE);
  bool begin();
  uint8_t* getBufferPtr();
  void sendBuffer();
};
