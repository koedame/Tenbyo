// SPDX-License-Identifier: MIT
#pragma once
#include <fcntl.h>
#include <linux/gpio.h>
#include <linux/i2c-dev.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <initializer_list>
#include "TenbyoPanel.h"

namespace tenbyo {
class LinuxI2C {
 public:
  explicit LinuxI2C(const char* device = "/dev/i2c-1", uint8_t address = 0x3C) : device_(device), address_(address) {}
  LinuxI2C(const LinuxI2C&) = delete;
  LinuxI2C& operator=(const LinuxI2C&) = delete;
  ~LinuxI2C() { if (fd_ >= 0) close(fd_); }
  bool probe() {
    if (fd_ < 0) fd_ = open(device_, O_RDWR | O_CLOEXEC);
    if (fd_ < 0 || ioctl(fd_, I2C_SLAVE, (unsigned long)address_) < 0) return false;
    const uint8_t nop = 0xE3;
    return send(0x00, &nop, 1);
  }
  bool command(const uint8_t* c, int n) { return send(0x00, c, n); }
  bool data(const uint8_t* d, int n) { return send(0x40, d, n); }

 private:
  bool send(uint8_t kind, const uint8_t* d, int n) {
    uint8_t frame[1 + Width];
    if (n < 0 || n > Width) return false;
    frame[0] = kind;
    memcpy(frame + 1, d, (size_t)n);
    return write(fd_, frame, (size_t)n + 1) == n + 1;
  }
  const char* device_;
  uint8_t address_;
  int fd_ = -1;
};
using SSD1306_I2C = Panel<LinuxI2C, Chip::SSD1306>;
using SH1106_I2C = Panel<LinuxI2C, Chip::SH1106>;

class Buttons {
 public:
  Buttons() = default;
  Buttons(const Buttons&) = delete;
  Buttons& operator=(const Buttons&) = delete;
  ~Buttons() { if (fd_ >= 0) close(fd_); }
  bool begin(std::initializer_list<int> gpios, const char* chip = "/dev/gpiochip0") {
    if (fd_ >= 0 || gpios.size() == 0 || gpios.size() > GPIO_V2_LINES_MAX) return false;
    int c = open(chip, O_RDWR | O_CLOEXEC);
    if (c < 0) return false;
    gpio_v2_line_request r;
    memset(&r, 0, sizeof r);
    for (int g : gpios) r.offsets[r.num_lines++] = (uint32_t)g;
    memcpy(r.consumer, "tenbyo", 7);
    r.config.flags = GPIO_V2_LINE_FLAG_INPUT | GPIO_V2_LINE_FLAG_BIAS_PULL_UP | GPIO_V2_LINE_FLAG_ACTIVE_LOW;
    if (ioctl(c, GPIO_V2_GET_LINE_IOCTL, &r) == 0) fd_ = r.fd;
    close(c);
    return fd_ >= 0;
  }
  bool pressed(int index) const {
    gpio_v2_line_values v;
    v.bits = 0;
    v.mask = 1ull << index;
    return fd_ >= 0 && ioctl(fd_, GPIO_V2_LINE_GET_VALUES_IOCTL, &v) == 0 && (v.bits & v.mask);
  }

 private:
  int fd_ = -1;
};
}  // namespace tenbyo
