// SPDX-License-Identifier: MIT
#pragma once
#include <driver/gpio.h>
#include <driver/i2c_master.h>
#include <initializer_list>
#include "TenbyoPanel.h"

namespace tenbyo {
class IdfI2C {
 public:
  IdfI2C(int sda, int scl, uint8_t address = 0x3C, uint32_t hz = 400000) : sda_(sda), scl_(scl), hz_(hz), address_(address) {}
  bool probe() {
    if (!bus_) {
      i2c_master_bus_config_t b = {};
      b.i2c_port = -1;
      b.sda_io_num = (gpio_num_t)sda_;
      b.scl_io_num = (gpio_num_t)scl_;
      b.clk_source = I2C_CLK_SRC_DEFAULT;
      b.glitch_ignore_cnt = 7;
      b.flags.enable_internal_pullup = true;
      if (i2c_new_master_bus(&b, &bus_) != ESP_OK) { bus_ = nullptr; return false; }
    }
    if (!device_) {
      i2c_device_config_t d = {};
      d.dev_addr_length = I2C_ADDR_BIT_LEN_7;
      d.device_address = address_;
      d.scl_speed_hz = hz_;
      if (i2c_master_bus_add_device(bus_, &d, &device_) != ESP_OK) { device_ = nullptr; return false; }
    }
    return i2c_master_probe(bus_, address_, 100) == ESP_OK;
  }
  bool command(const uint8_t* c, int n) { return send(0x00, c, n); }
  bool data(const uint8_t* d, int n) { return send(0x40, d, n); }

 private:
  bool send(uint8_t kind, const uint8_t* d, int n) {
    uint8_t frame[1 + Width];
    if (!device_ || n < 0 || n > Width) return false;
    frame[0] = kind;
    memcpy(frame + 1, d, (size_t)n);
    return i2c_master_transmit(device_, frame, (size_t)n + 1, 100) == ESP_OK;
  }
  int sda_, scl_;
  uint32_t hz_;
  uint8_t address_;
  i2c_master_bus_handle_t bus_ = nullptr;
  i2c_master_dev_handle_t device_ = nullptr;
};
using SSD1306_I2C = Panel<IdfI2C, Chip::SSD1306>;
using SH1106_I2C = Panel<IdfI2C, Chip::SH1106>;

inline bool buttonPin(int pin) {
  gpio_config_t g = {};
  g.pin_bit_mask = 1ull << pin;
  g.mode = GPIO_MODE_INPUT;
  g.pull_up_en = GPIO_PULLUP_ENABLE;
  return gpio_config(&g) == ESP_OK;
}
inline bool pressed(int pin) { return gpio_get_level((gpio_num_t)pin) == 0; }
}  // namespace tenbyo
