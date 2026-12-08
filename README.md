# ESP32-S3 Modbus RTU to BACnet Gateway

An ESP32-S3 based gateway that reads data from Modbus RTU devices and exposes the configured points as BACnet objects over:

- **BACnet/IP** over Wi-Fi
- **BACnet MS/TP** over a dedicated RS-485 interface

Both BACnet transports can operate concurrently. The gateway acts as a Modbus RTU master and a BACnet server.

## Features

- Modbus RTU polling with configurable point mappings.
- BACnet Analog Input, Binary Input, Analog Value and Binary Value objects.
- BACnet/IP and MS/TP operation.
- Change of Value (COV) notifications, including confirmed notifications.
- Persistent COV subscriptions across gateway restarts.
- Object reliability and fault reporting.
- Support for writable BACnet objects and Out_Of_Service operation.
- OLED display showing the status and values of the first four configured points.

## Hardware

The reference configuration uses an ESP32-S3 board and two separate RS-485 transceivers:

| Function | UART | TX | RX | DE / RE |
|---|---:|---:|---:|---:|
| Modbus RTU | 1 | GPIO4 | GPIO6 | GPIO5 |
| BACnet MS/TP | 2 | GPIO47 | GPIO48 | GPIO1 |

Use a separate RS-485 transceiver for each bus. Connect DE and active-low /RE together to the corresponding direction-control GPIO.

Ensure that the transceiver output connected to the ESP32 RX pin is compatible with its 3.3 V logic. Connect a common reference ground and observe the correct RS-485 A/B polarity.

UART ports and GPIO assignments are configured in `idf.py menuconfig` under
`Modbus BACnet Gateway`. The relevant symbols are
`CONFIG_USER_MODBUS_UART_PORT`, `CONFIG_USER_MODBUS_UART_TX_GPIO`,
`CONFIG_USER_MODBUS_UART_RX_GPIO`, `CONFIG_USER_MODBUS_UART_DE_GPIO`, and
`CONFIG_USER_MSTP_UART_PORT`, `CONFIG_USER_MSTP_UART_TX_GPIO`,
`CONFIG_USER_MSTP_UART_RX_GPIO`, `CONFIG_USER_MSTP_UART_DE_GPIO`. Modbus baud,
parity, and stop bits use `CONFIG_USER_MODBUS_BAUD_RATE`,
`CONFIG_USER_MODBUS_PARITY_NONE` / `CONFIG_USER_MODBUS_PARITY_EVEN` /
`CONFIG_USER_MODBUS_PARITY_ODD`, and `CONFIG_USER_MODBUS_STOP_BITS`.

The OLED uses I2C with the following reference pin assignment:

- SDA: GPIO17
- SCL: GPIO18
- Reset: GPIO21
- Power control: GPIO36

Check pin availability and compatibility with your specific ESP32-S3 board before using this configuration.

## Default Modbus configuration

The starter configuration uses:

| Parameter | Default |
|---|---|
| Mode | Modbus RTU master |
| Unit ID | 1 |
| Baud rate | 9600 |
| Format | 8N1 |
| Function code | 04 – Read Input Registers |
| Register addresses | 0–3 |
| Polling interval | 5 seconds |

The four input registers are exposed as BACnet Analog Input objects, instances 1–4.

Modbus addresses in the mapping configuration are zero-based protocol addresses.

## Configuring point mappings

Point mappings are defined in:

`main/User_Settings.c`

Edit `USER_POINT_MAPPINGS` to add, modify or remove points.

Each mapping defines the relevant BACnet object and its Modbus source, including:

- BACnet object type and instance.
- Modbus unit ID.
- Modbus function code and register address.
- Data format and scaling.
- BACnet engineering units.
- COV increment, where applicable.

Ensure that BACnet object instances are unique and that the configured Modbus addresses and data formats match the slave device.

## Network and BACnet configuration

Before building the firmware:

1. Copy `main/User_Private_Settings.example.h` to `main/User_Private_Settings.h`.
2. Enter your Wi-Fi SSID and password.
3. Configure the network and BACnet settings in `main/User_Settings.c`.

Important settings include:

- BACnet device instance: `USER_BACNET_DEVICE_INSTANCE`.
- BACnet/IP and MS/TP enable/disable: `USER_ENABLE_BACNET_IP` and
  `USER_ENABLE_BACNET_MSTP`.
- MS/TP MAC address: `USER_MSTP_MAC_ADDRESS`.
- Static IP or DHCP: `USER_WIFI_USE_STATIC_IP`; static address, gateway,
  netmask, and DNS use `USER_WIFI_STATIC_IP_ADDR`,
  `USER_WIFI_STATIC_IP_GATEWAY`, `USER_WIFI_STATIC_IP_NETMASK`, and
  `USER_WIFI_STATIC_DNS`.
- BBMD configuration, if required: `USER_ENABLE_BBMD`,
  `USER_BBMD_IP_OCTET_1` through `USER_BBMD_IP_OCTET_4`,
  `USER_BBMD_PORT`, and `USER_BBMD_TTL_SECONDS`.

The current `main/User_Settings.c` defaults enable BACnet/IP and MS/TP, use
static IPv4, and leave BBMD disabled. Update these values for your network.

Use a unique BACnet device instance and MS/TP MAC address on the installation network.

BACnet/IP and MS/TP expose the same configured BACnet objects, but the gateway does not route BACnet messages between the two networks.

## BACnet MS/TP defaults

| Parameter | Default |
|---|---|
| Baud rate | 38400 |
| MAC address | 34 |
| Max Master | 126 |
| Max Info Frames | 4 |

The MS/TP network settings must match the connected BACnet controller or supervisory device.

The BACnet stack uses a maximum APDU size of 480 bytes. Segmentation is not supported.

## COV and object behaviour

The gateway supports BACnet COV subscriptions and saves subscription information in non-volatile storage so that valid subscriptions can be restored after a restart.

COV notifications are sent over the transport on which the subscription was received. Failed confirmed notifications are retried while the subscription remains active.

Property-specific COV increments are not supported.

Modbus communication failures are reflected in the corresponding BACnet object's reliability status. The last acquired value is retained rather than replaced with an invalid reading.

For writable BACnet objects, a write is acknowledged when accepted into the Modbus write queue, not when the Modbus slave confirms completion. Setting an object Out_Of_Service cancels queued writes that have not started; an already executing transaction may complete.

## OLED display

The OLED displays the first four configured points and their latest acquired values. Each point is displayed independently, so a failed or unavailable point does not hide the other readings.

## Build and flash

The project requires:

- ESP32-S3 development board.
- ESP-IDF 6.0.2.
- Dependencies declared in `main/idf_component.yml`.

Configure the ESP32-S3 target and project settings using the ESP-IDF configuration tools, then build and flash using the standard ESP-IDF workflow.

For example:

```bash
idf.py set-target esp32s3
idf.py build
idf.py flash monitor
```

Review the hardware pin assignments and configuration before flashing.

## Project configuration files

| File | Purpose |
|---|---|
| `main/User_Settings.c` | Gateway, network and point-mapping configuration |
| `main/User_Private_Settings.h` | Private Wi-Fi credentials |
| `main/User_Private_Settings.example.h` | Example private settings |
| `main/Kconfig.projbuild` | UART, GPIO and Modbus serial menuconfig options |
| `sdkconfig` | ESP-IDF project configuration |
| `main/idf_component.yml` | Component dependencies |