#include <stdbool.h>
#include <inttypes.h>
#include <string.h>

#include "User_Settings.h"
#include "app_storage.h"
#include "bacnet_app.h"
#include "display.h"
#include "esp_err.h"
#include "esp_log.h"
#include "gateway_hardware.h"
#include "modbus_service.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DISPLAY_UPDATE_PERIOD_MS 1000

static const char *TAG = "modbus_gateway";
static TaskHandle_t bip_rx_task_handle;
static TaskHandle_t mstp_rx_task_handle;
static TaskHandle_t bacnet_core_task_handle;

static void update_display(esp_err_t *display_error)
{
    static const struct {
        const char *label;
        uint32_t instance;
    } display_points[DISPLAY_MODBUS_VALUE_COUNT] = {
        {"VOC:", 3},
        {"CO2:", 4},
        {"PM2.5:", 5},
        {"AQI:", 7},
    };
    static bool missing_reported[DISPLAY_MODBUS_VALUE_COUNT];

    if (*display_error != ESP_OK) {
        *display_error = display_init();
    }
    if (*display_error != ESP_OK) {
        return;
    }

    display_modbus_value_t values[DISPLAY_MODBUS_VALUE_COUNT] = {0};
    for (size_t i = 0; i < DISPLAY_MODBUS_VALUE_COUNT; ++i) {
        values[i].label = display_points[i].label;
        const gateway_point_mapping_t *point = gateway_mapping_find(
            USER_POINT_MAPPINGS, USER_POINT_MAPPING_COUNT,
            GATEWAY_OBJECT_AI, display_points[i].instance);
        if (!point) {
            if (!missing_reported[i]) {
                ESP_LOGW(TAG, "OLED mapping AI%" PRIu32 " not found",
                    display_points[i].instance);
                missing_reported[i] = true;
            }
            continue;
        }
        modbus_point_state_t state = {0};
        bool write_pending = false;
        if (modbus_service_get_point((size_t)(point - USER_POINT_MAPPINGS),
                &state, &write_pending) == ESP_OK) {
            values[i].value = state.value;
            values[i].available =
                state.acquired && state.quality == MODBUS_POINT_GOOD;
        }
    }
    *display_error = display_show_modbus_values(values);
    if (*display_error != ESP_OK) {
        ESP_LOGE(TAG, "OLED update failed: %s", esp_err_to_name(*display_error));
    }
}

void app_main(void)
{
    gateway_mapping_error_t mapping_error;
    if (!gateway_mapping_validate(
            USER_POINT_MAPPINGS, USER_POINT_MAPPING_COUNT, &mapping_error)) {
        ESP_LOGE(TAG, "Invalid point mapping %u: %s",
            (unsigned)mapping_error.index, mapping_error.reason);
        ESP_ERROR_CHECK(ESP_ERR_INVALID_ARG);
    }
    for (size_t i = 0; i < USER_POINT_MAPPING_COUNT; ++i) {
        if (strcmp(USER_POINT_MAPPINGS[i].name, USER_BACNET_DEVICE_NAME) == 0) {
            ESP_LOGE(TAG, "Point mapping %u duplicates the Device object name",
                (unsigned)i);
            ESP_ERROR_CHECK(ESP_ERR_INVALID_ARG);
        }
    }

    ESP_ERROR_CHECK(gateway_hardware_validate());
    ESP_ERROR_CHECK(app_storage_init());
    User_Settings_Print();

    esp_err_t display_error = display_init();
    if (display_error != ESP_OK) {
        ESP_LOGE(TAG, "OLED unavailable: %s; continuing without display",
            esp_err_to_name(display_error));
    }

    ESP_ERROR_CHECK(modbus_service_start());
    ESP_ERROR_CHECK(bacnet_app_init(NULL));

    const bacnet_app_task_handle_refs_t task_handles = {
        .bip_rx = &bip_rx_task_handle,
        .mstp_rx = &mstp_rx_task_handle,
        .core = &bacnet_core_task_handle,
        .cov = NULL,
    };
    ESP_ERROR_CHECK(bacnet_app_start(&task_handles));

    ESP_LOGI(TAG, "Modbus to BACnet/IP and MS/TP gateway is running");
    TickType_t next_update = xTaskGetTickCount();
    while (true) {
        bacnet_app_maintenance_1s();
        update_display(&display_error);
        vTaskDelayUntil(&next_update, pdMS_TO_TICKS(DISPLAY_UPDATE_PERIOD_MS));
    }
}
