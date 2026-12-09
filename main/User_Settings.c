#include "User_Settings.h"

#include <inttypes.h>
#include <string.h>

#include "bacnet/bacenum.h"
#include "bacnet/basic/object/device.h"
#include "esp_log.h"

#if __has_include("User_Private_Settings.h")
#include "User_Private_Settings.h"
#else
#include "User_Private_Settings.example.h"
#endif

const bool USER_ENABLE_BACNET_IP = true;
const bool USER_ENABLE_BACNET_MSTP = true;
const bool USER_ENABLE_BBMD = false;
const bool USER_WIFI_USE_STATIC_IP = true;
const char USER_WIFI_STATIC_IP_ADDR[] = "10.120.245.96";
const char USER_WIFI_STATIC_IP_GATEWAY[] = "10.120.245.254";
const char USER_WIFI_STATIC_IP_NETMASK[] = "255.255.255.0";
const char USER_WIFI_STATIC_DNS[] = "8.8.8.8";;

const char USER_BACNET_DEVICE_NAME[] = "Modbus BACnet Gateway";
const uint32_t USER_BACNET_DEVICE_INSTANCE = 55534;
const int USER_OVERRIDE_NVS_ON_FLASH = 0;
const char USER_BACNET_DEVICE_DESCRIPTION[] = "ESP32 Modbus RTU to BACnet gateway";
const char USER_BACNET_MODEL_NAME[] = "ESP32-S3 Gateway";
const char USER_BACNET_VENDOR_NAME[] = "ESCAP FMS";
const uint16_t USER_BACNET_VENDOR_ID = 0;
const char USER_BACNET_LOCATION[] = "NMEC gate";
const char USER_BACNET_FIRMWARE_REVISION[] = "1.0.0";
const char *USER_BACNET_APPLICATION_SOFTWARE_VERSION =
    USER_BACNET_FIRMWARE_REVISION;
const char USER_BACNET_SERIAL_NUMBER[] = "ESP32-Gateway-001";

const uint8_t USER_MSTP_MAC_ADDRESS = 34;
const uint8_t USER_MSTP_MAX_INFO_FRAMES = 4;
const uint8_t USER_MSTP_MAX_MASTER = 126;
const uint32_t USER_MSTP_BAUD_RATE = 38400U;

const uint8_t USER_BBMD_IP_OCTET_1 = 0;
const uint8_t USER_BBMD_IP_OCTET_2 = 0;
const uint8_t USER_BBMD_IP_OCTET_3 = 0;
const uint8_t USER_BBMD_IP_OCTET_4 = 0;
const uint16_t USER_BBMD_PORT = 0xBAC0;
const uint16_t USER_BBMD_TTL_SECONDS = 600;

const gateway_point_mapping_t USER_POINT_MAPPINGS[] = {
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 1,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 0.01f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 1,
        .name = "Temperature",
        .description = "HD200 temperature (register 40002)",
        .units = UNITS_DEGREES_CELSIUS,
        .cov_increment = 0.1f,
    },
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 4,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 1.0f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 2,
        .name = "Humidity",
        .description = "HD200 humidity (register 40005)",
        .units = UNITS_PERCENT_RELATIVE_HUMIDITY,
        .cov_increment = 0.1f,
    },
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 5,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 1.0f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 3,
        .name = "TVOC",
        .description = "HD200 TVOC (register 40006)",
        .units = UNITS_MICROGRAMS_PER_CUBIC_METER,
        .cov_increment = 0.1f,
    },
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 6,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 1.0f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 4,
        .name = "CO2",
        .description = "HD200 CO2 (register 40007)",
        .units = UNITS_PARTS_PER_MILLION,
        .cov_increment = 0.1f,
    },
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 7,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 1.0f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 5,
        .name = "PM2.5",
        .description = "HD200 PM2.5 (register 40008)",
        .units = UNITS_MICROGRAMS_PER_CUBIC_METER,
        .cov_increment = 0.1f,
    },
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 8,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 1.0f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 6,
        .name = "PM10",
        .description = "HD200 PM10 (register 40009)",
        .units = UNITS_MICROGRAMS_PER_CUBIC_METER,
        .cov_increment = 0.1f,
    },
    {
        .slave_address = 1,
        .register_type = GATEWAY_HOLDING_REGISTER,
        .address = 9,
        .data_type = GATEWAY_INT16,
        .byte_order = GATEWAY_BYTES_BIG_ENDIAN,
        .word_order = GATEWAY_HIGH_WORD_FIRST,
        .bit_index = GATEWAY_NO_BIT,
        .scale = 1.0f,
        .offset = 0.0f,
        .access = GATEWAY_READ_ONLY,
        .poll_interval_ms = 5000,
        .stale_timeout_ms = 15000,
        .object_type = GATEWAY_OBJECT_AI,
        .instance = 7,
        .name = "AQI",
        .description = "HD200 AQI (register 40010)",
        .units = UNITS_NO_UNITS,
        .cov_increment = 0.1f,
    },
    {0}
};

const size_t USER_POINT_MAPPING_COUNT =
    sizeof(USER_POINT_MAPPINGS) / sizeof(USER_POINT_MAPPINGS[0]) - 1U;

void User_Settings_InitDeviceIdentity(void)
{
    Device_Object_Name_ANSI_Init(USER_BACNET_DEVICE_NAME);
    Device_Set_Description(USER_BACNET_DEVICE_DESCRIPTION,
        strlen(USER_BACNET_DEVICE_DESCRIPTION));
    Device_Set_Model_Name(USER_BACNET_MODEL_NAME, strlen(USER_BACNET_MODEL_NAME));
    Device_Set_Vendor_Identifier(USER_BACNET_VENDOR_ID);
    Device_Set_Location(USER_BACNET_LOCATION, strlen(USER_BACNET_LOCATION));
    Device_Set_Firmware_Revision(USER_BACNET_FIRMWARE_REVISION,
        strlen(USER_BACNET_FIRMWARE_REVISION));
    Device_Set_Application_Software_Version(
        USER_BACNET_APPLICATION_SOFTWARE_VERSION,
        strlen(USER_BACNET_APPLICATION_SOFTWARE_VERSION));
    Device_Serial_Number_Set(USER_BACNET_SERIAL_NUMBER,
        strlen(USER_BACNET_SERIAL_NUMBER));
}

void User_Settings_Print(void)
{
    const char *tag = "User_Settings";
    ESP_LOGI(tag, "Firmware: %s", USER_BACNET_FIRMWARE_REVISION);
    ESP_LOGI(tag, "Device: %s instance=%" PRIu32,
        USER_BACNET_DEVICE_NAME, USER_BACNET_DEVICE_INSTANCE);
    ESP_LOGI(tag, "BACnet/IP: %s, MS/TP: %s, BBMD: %s",
        USER_ENABLE_BACNET_IP ? "enabled" : "disabled",
        USER_ENABLE_BACNET_MSTP ? "enabled" : "disabled",
        USER_ENABLE_BBMD ? "enabled" : "disabled");
    ESP_LOGI(tag, "MS/TP MAC=%u baud=%" PRIu32 " Max Master=%u Max Info Frames=%u",
        USER_MSTP_MAC_ADDRESS, USER_MSTP_BAUD_RATE,
        USER_MSTP_MAX_MASTER, USER_MSTP_MAX_INFO_FRAMES);
    ESP_LOGI(tag, "Point mappings: %u", (unsigned)USER_POINT_MAPPING_COUNT);
}
