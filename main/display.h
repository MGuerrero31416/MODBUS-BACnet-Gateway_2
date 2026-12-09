#pragma once

#include "esp_err.h"
#include <stdbool.h>

#define OLED_ADDRESS 0x3C
#define OLED_I2C_FREQUENCY_HZ 400000
#define DISPLAY_MODBUS_VALUE_COUNT 4U

typedef struct {
    const char *label;
    double value;
    bool available;
} display_modbus_value_t;

esp_err_t display_init(void);
esp_err_t display_show_modbus_values(
    const display_modbus_value_t values[DISPLAY_MODBUS_VALUE_COUNT]);
