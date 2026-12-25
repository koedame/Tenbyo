#pragma once
#include <stdint.h>
#include "Wire.h"
#define SSD1306_SWITCHCAPVCC 0x02
struct Adafruit_SSD1306 {
  Adafruit_SSD1306(uint8_t width, uint8_t height, TwoWire* wire, int8_t reset);
  bool begin(uint8_t vcc = SSD1306_SWITCHCAPVCC, uint8_t address = 0);
  void clearDisplay();
  uint8_t* getBuffer();
  void display();
};
