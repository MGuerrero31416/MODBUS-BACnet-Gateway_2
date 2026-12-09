# ESP32-S3 Modbus RTU to BACnet Gateway

An ESP32-S3 based gateway that reads data from Modbus RTU devices and exposes the configured points as BACnet objects over:

- **BACnet/IP** over Wi-Fi
- **BACnet MS/TP** over a dedicated RS-485 interface

Both BACnet transports can operate concurrently. The gateway acts as a Modbus RTU master and a BACnet server.

## Features

- Configurable Modbus RTU polling and point mappings.
- BACnet Analog Input, Binary Input, Analog Value and Binary Value objects.
- Concurrent BACnet/IP and MS/TP operation.
- BACnet Change of Value (COV) notifications, including confirmed notifications.
- Persistent COV subscriptions across gateway restarts.
- Object reliability and fault reporting.
- Writable BACnet objects and Out_Of_Service support.
- OLED display for selected sensor values.

## Hardware

The reference configuration uses an ESP32-S3 development board and two separate RS-485 transceivers:

| Function | UART | TX | RX | DE / RE |
|---|---:|---:|---:|---:|
| Modbus RTU | 1 | GPIO4 | GPIO6 | GPIO5 |
| BACnet MS/TP | 2 | GPIO47 | GPIO48 | GPIO1 |

Use a separate RS-485 transceiver for each bus. Connect DE and active-low /RE together to the corresponding direction-control GPIO.

Ensure that the transceiver output connected to the ESP32 RX pin is compatible with its 3.3 V logic. Provide a common reference ground and observe the correct RS-485 A/B polarity.

The reference OLED display uses I2C with the following GPIO assignments:

| OLED function | GPIO |
|---|---:|
| SDA | GPIO17 |
| SCL | GPIO18 |
| Reset | GPIO21 |
| Power control | GPIO36 |

Pin assignments and other hardware settings may need adjustment for your particular ESP32-S3 board.

## Modbus configuration

The default configuration is intended for a Honeywell HD200 air quality monitor:

| Parameter | Default |
|---|---|
| Mode | Modbus RTU master |
| Unit ID | 1 |
| Baud rate | 9600 |
| Serial format | 8N1 |
| Function code | 03 – Read Holding Registers |
| Polling interval | 5000 ms |
| Stale timeout | 15000 ms |

The gateway supports configurable Modbus point mappings, including register addresses, function codes, data formats and scaling.

Modbus addresses in the mapping configuration are zero-based protocol addresses.

## Configuring point mappings

Point mappings are defined in `main/User_Settings.c`, in the `USER_POINT_MAPPINGS` configuration.

Each mapping specifies:

- BACnet object type and instance.
- Modbus unit ID, function code and register address.
- Data format and scaling.
- BACnet engineering units.
- COV increment, where applicable.

Ensure that BACnet object instances are unique and that the Modbus settings match the connected device.

## Network and BACnet configuration

Before building the firmware:

1. Copy `main/User_Private_Settings.example.h` to `main/User_Private_Settings.h`.
2. Enter your Wi-Fi credentials.
3. Configure the network and BACnet settings in `main/User_Settings.c`.

The configuration includes:

- BACnet device instance.
- BACnet/IP and MS/TP enablement.
- MS/TP MAC address and network settings.
- Static IP or DHCP configuration.
- Optional BBMD settings.

Use a unique BACnet device instance and MS/TP MAC address on the installation network.

BACnet/IP and MS/TP expose the same configured BACnet objects. The gateway does not route BACnet messages between the two networks.

## BACnet MS/TP defaults

| Parameter | Default |
|---|---|
| Baud rate | 38400 |
| MAC address | 34 |
| Max Master | 126 |
| Max Info Frames | 4 |

The MS/TP settings must match the connected BACnet network.

The BACnet stack supports a maximum APDU size of 480 bytes. Segmentation is not supported.

## COV and object behaviour

The gateway supports BACnet COV subscriptions, including confirmed notifications. Subscription information is saved and restored after gateway restarts.

Notifications are sent over the transport on which the subscription was received.

Modbus communication failures are reflected in the corresponding BACnet object's reliability status. The last valid value is retained rather than replaced with an invalid reading.

Writable BACnet objects support Modbus write operations. Setting an object Out_Of_Service allows it to be operated independently of the physical Modbus point.

## Serial logging

INFO logging includes startup confirmation and periodic Modbus, BACnet queue and MS/TP health summaries. Warnings and errors include communication failures, dropped messages and failed COV notifications. New and restored COV subscriptions are reported, while renewals are logged at DEBUG.

Detailed COV state, notification queueing, subscription requests, MS/TP counters and RX samples are available at DEBUG. In `idf.py menuconfig`, set the maximum log level to at least DEBUG and either set the default log level to DEBUG or enable DEBUG for the relevant tags (`bacnet_cov`, `bacnet_app`, and `mstp_rs485`) using ESP-IDF's `esp_log_level_set()`. The current default and maximum log levels are INFO, so DEBUG messages are otherwise compiled out.

## OLED display

The OLED displays selected sensor values, including TVOC, CO2, PM2.5 and AQI. Unavailable or stale values are shown as `--`.

## Build and flash

The project requires:

- ESP32-S3 development board.
- ESP-IDF 6.0.2.
- Dependencies declared in the project configuration.

Build and flash using the standard ESP-IDF workflow:

```bash
idf.py set-target esp32s3
idf.py build
idf.py flash monitor
```

Review the hardware pin assignments and configuration before flashing.