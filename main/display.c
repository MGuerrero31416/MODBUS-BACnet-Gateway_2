#include "display.h"
#include "User_Settings.h"

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "u8g2.h"

#include <inttypes.h>
#include <stdio.h>

#define TAG "display"
#define OLED_ADDRESS 0x3C
#define OLED_I2C_FREQUENCY_HZ 400000
#define OLED_I2C_TIMEOUT_MS 100
#define OLED_SDA_GPIO 17
#define OLED_SCL_GPIO 18
#define OLED_RESET_GPIO 21
#define OLED_VEXT_GPIO 36

static i2c_master_bus_handle_t display_bus;
static i2c_master_dev_handle_t display_device;
static u8g2_t display;
static bool display_ready;
static esp_err_t display_transfer_error;

static uint8_t u8g2_i2c_callback(u8x8_t *u8x8, uint8_t message, uint8_t argument, void *data)
{
    static uint8_t buffer[132];
    static size_t buffer_length;
    (void)u8x8;

    switch (message) {
    case U8X8_MSG_BYTE_INIT: {
        if (display_device != NULL) {
            return 1;
        }
        const i2c_device_config_t device_config = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = OLED_ADDRESS,
            .scl_speed_hz = OLED_I2C_FREQUENCY_HZ,
        };
        display_transfer_error = i2c_master_bus_add_device(display_bus, &device_config, &display_device);
        return display_transfer_error == ESP_OK;
    }
    case U8X8_MSG_BYTE_START_TRANSFER:
        buffer_length = 0;
        break;
    case U8X8_MSG_BYTE_SEND:
        if (buffer_length + argument > sizeof(buffer)) {
            display_transfer_error = ESP_ERR_INVALID_SIZE;
            return 0;
        }
        for (size_t index = 0; index < argument; index++) {
            buffer[buffer_length++] = ((const uint8_t *)data)[index];
        }
        break;
    case U8X8_MSG_BYTE_END_TRANSFER:
        if (display_transfer_error == ESP_OK) {
            display_transfer_error = i2c_master_transmit(
                display_device, buffer, buffer_length, OLED_I2C_TIMEOUT_MS);
        }
        return display_transfer_error == ESP_OK;
    default:
        break;
    }
    return 1;
}

static uint8_t u8g2_gpio_delay_callback(u8x8_t *u8x8, uint8_t message, uint8_t argument, void *data)
{
    (void)u8x8;
    (void)data;

    switch (message) {
    case U8X8_MSG_DELAY_MILLI:
        vTaskDelay(pdMS_TO_TICKS(argument));
        break;
    case U8X8_MSG_DELAY_10MICRO:
        esp_rom_delay_us(argument * 10);
        break;
    case U8X8_MSG_DELAY_100NANO:
        __asm__ __volatile__("nop");
        break;
    case U8X8_MSG_DELAY_I2C:
        esp_rom_delay_us(argument);
        break;
    case U8X8_MSG_GPIO_RESET:
        gpio_set_level(OLED_RESET_GPIO, argument);
        break;
    case U8X8_MSG_GPIO_AND_DELAY_INIT:
        break;
    default:
        break;
    }
    return 1;
}

static esp_err_t display_send_buffer(void)
{
    display_transfer_error = ESP_OK;
    u8g2_SendBuffer(&display);
    return display_transfer_error;
}

esp_err_t display_init(void)
{
    display_ready = false;
    const gpio_config_t output = {
        .pin_bit_mask = (1ULL << OLED_RESET_GPIO) | (1ULL << OLED_VEXT_GPIO),
        .mode = GPIO_MODE_OUTPUT,
    };
    const i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = OLED_SDA_GPIO,
        .scl_io_num = OLED_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    ESP_RETURN_ON_ERROR(gpio_config(&output), TAG, "OLED GPIO setup failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(OLED_VEXT_GPIO, 0), TAG, "OLED VEXT enable failed");
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(OLED_RESET_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    if (display_bus == NULL) {
        ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &display_bus), TAG, "I2C bus setup failed");
    }

    u8g2_Setup_ssd1306_i2c_128x64_noname_f(&display, U8G2_R0, u8g2_i2c_callback, u8g2_gpio_delay_callback); // U8G2_R0 = rotation
    u8g2_SetI2CAddress(&display, OLED_ADDRESS * 2);
    display_transfer_error = ESP_OK;
    u8g2_InitDisplay(&display);
    ESP_RETURN_ON_ERROR(display_transfer_error, TAG, "OLED display setup failed");
    const uint8_t scan_clock_command[] = {0x00, 0xD5, 0xF0};
    ESP_RETURN_ON_ERROR(i2c_master_transmit(display_device, scan_clock_command,
                                            sizeof(scan_clock_command), OLED_I2C_TIMEOUT_MS),
                        TAG, "OLED scan clock setup failed");
    u8g2_ClearBuffer(&display);
    ESP_RETURN_ON_ERROR(display_send_buffer(), TAG, "OLED initialization transfer failed");
    u8g2_SetContrast(&display, 140);
    u8g2_SetPowerSave(&display, 0);
    ESP_RETURN_ON_ERROR(display_transfer_error, TAG, "OLED configuration transfer failed");
    display_ready = true;
    return ESP_OK;
}

esp_err_t display_show_modbus_values(
    const display_modbus_value_t values[DISPLAY_MODBUS_VALUE_COUNT])
{
    ESP_RETURN_ON_FALSE(values != NULL, ESP_ERR_INVALID_ARG, TAG,
        "NULL Modbus display values");
    if (!display_ready) {
        return ESP_ERR_INVALID_STATE;
    }

    char line[24];
    bool any_available = false;
    for (size_t i = 0; i < DISPLAY_MODBUS_VALUE_COUNT; ++i) {
        ESP_RETURN_ON_FALSE(values[i].label != NULL, ESP_ERR_INVALID_ARG, TAG,
            "NULL Modbus display label");
        any_available |= values[i].available;
    }
    u8g2_ClearBuffer(&display);

    u8g2_SetFont(&display, u8g2_font_6x13B_tr);
    snprintf(line, sizeof(line), "ID: %" PRIu32, USER_BACNET_DEVICE_INSTANCE);
    u8g2_DrawStr(&display, 0, 13,
        any_available ? line : "Modbus offline");
    u8g2_DrawLine(&display, 0, 15, 127, 15);

    u8g2_SetFont(&display, u8g2_font_6x10_tr);
    for (size_t i = 0; i < DISPLAY_MODBUS_VALUE_COUNT; ++i) {
        if (values[i].available) {
            snprintf(line, sizeof(line), "%s %.6g",
                values[i].label, values[i].value);
        } else {
            snprintf(line, sizeof(line), "%s --", values[i].label);
        }
        u8g2_DrawStr(&display, 0, 26 + i * 12, line);
    }

    return display_send_buffer();
}
