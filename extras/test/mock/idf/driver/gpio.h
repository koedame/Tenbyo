#pragma once
#include <stdint.h>
typedef int esp_err_t;
enum { ESP_OK = 0 };
typedef enum { GPIO_NUM_0 } gpio_num_t;
typedef enum { GPIO_MODE_INPUT } gpio_mode_t;
typedef enum { GPIO_PULLUP_ENABLE } gpio_pullup_t;
typedef struct { uint64_t pin_bit_mask; gpio_mode_t mode; gpio_pullup_t pull_up_en; } gpio_config_t;
esp_err_t gpio_config(const gpio_config_t* config);
int gpio_get_level(gpio_num_t pin);
