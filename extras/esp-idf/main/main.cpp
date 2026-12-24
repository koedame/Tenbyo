// SPDX-License-Identifier: MIT
#include <TenbyoIDF.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
using namespace tenbyo;

constexpr int PIN_SDA = 21, PIN_SCL = 22, PIN_UP = 25, PIN_DOWN = 26, PIN_OK = 27;

static SSD1306_I2C oled(PIN_SDA, PIN_SCL);
static Canvas c;
static Keys keys;
static List list;
static bool light = true, sound = false;

extern "C" void app_main() {
  for (int pin : {PIN_UP, PIN_DOWN, PIN_OK}) buttonPin(pin);
  while (!oled.begin()) vTaskDelay(pdMS_TO_TICKS(500));

  int64_t last = esp_timer_get_time();
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(20));
    int64_t now = esp_timer_get_time();
    float dt = (now - last) / 1000.0f;
    last = now;

    keys.buttons(pressed(PIN_UP), pressed(PIN_DOWN), pressed(PIN_OK), dt);
    if (keys.step) list.move(keys.step, 2);
    if (keys.ok) (list.sel == 0 ? light : sound) ^= true;

    const Item items[] = {{"Light", Icon::Sun, &light}, {"Sound", Icon::Bell, &sound}};
    c.clear();
    header(c, "Settings");
    list.draw(c, items, 2, dt);
    oled.show(c);
  }
}
