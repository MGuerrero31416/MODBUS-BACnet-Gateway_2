# ESP32-S3 Modbus to BACnet Gateway

This ESP-IDF firmware polls a Modbus RTU slave and publishes configured points
as BACnet objects over BACnet/IP on Wi-Fi and BACnet MS/TP on an independent
RS-485 bus. The BACnet stack and gateway services are based on
[ESP32-MODBUS-Bacnet-Gateway](https://github.com/MGuerrero31416/ESP32-MODBUS-Bacnet-Gateway).

## Verified status

The following operation is user-confirmed as of 2026-12-08:

- Modbus RTU polling is functional.
- BACnet MS/TP communication is functional on the independent RS-485 trunk.
- BACnet/IP communication over Wi-Fi is functional.
- Modbus, BACnet MS/TP, and BACnet/IP can operate concurrently.
- The NAE discovers the four field points and updates their values.

COV persistence passes the isolated host regression tests described below.
Restoration after a gateway restart and long-duration stability still require
hardware verification; the host tests do not establish either.

The configured verification setup uses Modbus unit 1 on UART1, a separate
BACnet MS/TP device on UART2, and BACnet device instance 55534. Keep the
network, MS/TP trunk, Modbus slave, and mapping settings coordinated when
deploying to another installation.

## Default points

The starter mappings read Modbus unit 1, input registers 0 through 3
(function code 04), as unsigned 16-bit values. They are exposed as BACnet
Analog Input instances 1 through 4 and polled every five seconds. Edit `USER_POINT_MAPPINGS` in
`main/User_Settings.c` to map other registers, data formats, and BACnet objects.
Addresses in the mapping are zero-based Modbus protocol addresses.

## OLED display

The 128x64 OLED shows the first four configured points together as P1 through
P4 (input registers 0 through 3 with the default mappings). The screen refreshes
once per second using the latest acquired values; Modbus polling remains every
five seconds. Values use up to six significant digits. Each unacquired, failed,
stale, or missing point shows `--` independently, without hiding the other
readings. The header shows `ID: <USER_BACNET_DEVICE_INSTANCE>`. When none is
available, the header shows `Modbus offline`.
OLED I2C transfers time out after 100 ms; initialization and refresh failures
are logged and the main loop retries the display without stopping the gateway.

## Network and BACnet identity

Copy `main/User_Private_Settings.example.h` to
`main/User_Private_Settings.h` and set the Wi-Fi SSID and password. The private
file is ignored by Git. Replace the example credentials before first boot;
BACnet/IP requires a successful Wi-Fi connection. BACnet/IP and MS/TP are
enabled with `USER_ENABLE_BACNET_IP` and `USER_ENABLE_BACNET_MSTP`. Wi-Fi
uses the static IPv4 settings in `main/User_Settings.c` by default; set
`USER_WIFI_USE_STATIC_IP` to `false` to use DHCP. Set a unique BACnet device
instance and MS/TP MAC address for the installation. BBMD registration is
disabled until `USER_ENABLE_BBMD` and the BBMD address are configured.
When enabled, foreign-device registration is renewed at half its configured
lifetime and broadcasts are sent to the BBMD for distribution. Registration
results are logged; validate BBMD operation on the target network before use.
If either BACnet transport fails to initialize, the other starts when available.
The failed transport is not automatically reinitialized until the next restart.

## Serial wiring (dual-bus configuration)

| Bus | UART | TX | RX | RS-485 DE + /RE |
|---|---:|---:|---:|---:|
| Modbus RTU (Board A) | 1 | GPIO4 | GPIO6 | GPIO5 |
| BACnet MS/TP (Board B) | 2 | GPIO47 | GPIO48 | GPIO1 |

This configuration assigns separate pins to the two buses in `sdkconfig`
and `sdkconfig.defaults`. `USER_ENABLE_BACNET_MSTP` in
`main/User_Settings.c` is true. BACnet/IP stays enabled. UART numbers, baud
rates, device instance, and MS/TP MAC are unchanged.

With power off, connect Board A DI to GPIO4, divided RO to GPIO6, and joined
DE+/RE to GPIO5. Connect Board B DI to GPIO47, divided RO to GPIO48, and joined
DE+/RE to GPIO1. Connect the Modbus bus to Board A and the NAE trunk to Board B,
preserving the A/B polarity that worked on each bus. Do not join the two buses.
Remove any GPIO47-to-GPIO48 loopback jumper.
Leave PowerHud at unit 1, 9600 baud, 8N1 with input registers 0 through 3.

Use separate RS-485 transceivers for the two buses. The OLED remains on I2C0
(SDA GPIO17, SCL GPIO18, reset GPIO21, power GPIO36). Change UART and GPIO
assignments under `Modbus BACnet Gateway` in `idf.py menuconfig` if your board
uses different pins. Confirm the selected pins are available on the specific
ESP32-S3 module and are not reserved for flash, PSRAM, USB, or other hardware.
Existing `sdkconfig` files retain their configured values when defaults change;
confirm all six GPIO settings match the table above before flashing.

The default Modbus format is 9600 baud, 8N1, unit 1, input register 0. The
default MS/TP settings are 38400 baud, MAC 34, Max Master 126, and four Max Info
Frames. The baud rate, Max Master, Max Info Frames, and 1 kHz FreeRTOS tick
match the LoRa-BACnet-Gateway model project; this gateway retains its own MAC
and serial pins.

The MS/TP outgoing queue has eight slots, separate from the four-frame
per-token limit. The shared stack advertises a 480-byte maximum APDU on both
MS/TP and BACnet/IP, rather than the multi-datalink default of 1476 bytes.
This keeps local MS/TP requests and replies within the 512-byte UART frame
buffers. BACnet/IP still supports the same objects and values, but clients may
need smaller batches for large ReadPropertyMultiple requests. Segmentation is
not supported. As in the working model, startup I-Am broadcasts are deferred
until runtime tasks are active, then repeated every five seconds during the
first minute and every minute thereafter. A randomized restart sequence marks
each boot. UART FIFO/idle thresholds use the driver defaults and DE stays high
for 1 ms after successful transmission, matching the model's serial timing.
The UART RX pin has an idle-high pull-up because MAX485 RO is high-impedance
while the joined DE+/RE signal disables reception during transmission.

## Serial commissioning and diagnostics

MS/TP requires `CONFIG_FREERTOS_HZ=1000`. At 100 Hz, the receive task's 1 ms
delay rounds down to zero, causing a high-priority busy loop instead of the
required periodic service. Set the tick rate in existing `sdkconfig` files
as well as defaults. Startup rejects an incompatible tick rate.

For the NAE, confirm the trunk is 38400 baud and its Max Master includes MAC
34. MAC 34 and device instance 55534 must be unique. This firmware exposes
the device on both links; it does not route BACnet/IP traffic onto MS/TP.
Every 30 seconds, the serial log reports MS/TP RX bytes, preambles, and
received BACnet PDUs. No RX bytes suggests a wiring, transceiver, or inactive
trunk issue; bytes without valid preambles suggest baud, polarity, or noise.
PDU counts exclude token and Poll For Master frames. Additional cumulative
statistics show transmitted frames, valid/invalid received frames, CRC errors,
received Poll For Master frames, and lost tokens. Each interval also logs up to
32 received UART bytes in hexadecimal. If repeated samples have no `55 FF`
preamble, discovery/queue changes alone cannot resolve the reception problem:
verify the actual trunk baud rate, A/B polarity, transceiver supply/logic
levels, ground, and the configured MS/TP RX signal.

For stale NAE values with healthy Modbus and MS/TP traffic, the `bacnet_cov`
logs show subscription acceptance/rejection and successfully queued COV
notifications, including the originating link and object type/instance.
`link=mstp object=0:1` identifies Analog Input 1 on MS/TP. Queued notifications
are not proof of receipt by the NAE.
After a confirmed notification times out or is rejected, the latest value is
retried after 30 seconds while the subscription remains active.
Negative responses are accepted only when the invoke ID, source address and
receiving link match a pending transaction; unmatched responses are logged.
SubscribeCOVProperty requests specifying a COV increment are rejected because
per-subscriber thresholds are not supported.

COV subscriptions are saved in NVS on acceptance, renewal, cancellation, and
expiry. Remaining lifetimes are checkpointed every 60 seconds, not on every
value change. After objects are created at startup, saved subscriptions for
enabled links and existing objects are restored with their original recipient,
process identifier, transport, and confirmed/unconfirmed mode. A fresh
notification is requested; in-flight transactions are not restored.
Subscriptions for an unavailable link are retained in storage and their
lifetimes continue to count down; they can be restored after a later restart.

The saved remaining lifetime resumes after restart; time powered off does not
count. A sudden reset can also lose up to 60 seconds of lifetime countdown.
Lifetime zero retains its BACnet meaning of an indefinite subscription.
Saved data is versioned and bound to the gateway device instance. Storage
errors and invalid records are logged explicitly. Erasing NVS (including
`USER_OVERRIDE_NVS_ON_FLASH`) removes saved subscriptions. One real subscription
must first be received from the NAE; persistence cannot reconstruct an empty
subscription table or prevent expiry when a subscriber does not renew.
Legacy local BACnet/IP recipients are migrated when their saved IP and port
are available. Subscribers previously merged into one entry cannot be
reconstructed and must subscribe again.

Mapped object names must be nonempty and at most 64 bytes; descriptions may
be empty and are limited to 128 bytes. Both use BACnet ANSI/UTF-8 character
strings without embedded NULs. AI COV increments must be finite and positive.
Invalid or duplicate saved metadata is logged and ignored at startup.

Host-only persistence tests are in `tests/cov_persistence`. On Windows, set
`ZIG` to a Zig compiler (or `CLANG` to a host-capable Clang) and `LLD` to
`lld.exe`, then run `python tests\cov_persistence\run.py`. The runner compiles
the COV service with mocked storage/protocol dependencies into a temporary
host DLL; it does not build firmware or access serial ports.
The same compiler settings run `python tests\npdu_dispatch\run.py`,
`python tests\bip_bbmd\run.py`, and `python tests\write_cancellation\run.py`
for isolated dispatch, BACnet/IP broadcast, and write
cancellation checks.

Every 30 seconds, `COV state` reports active subscriptions by link, pending
notifications, in-flight confirmations, and free transactions. Subscription
expiry, notification enqueue failures, and exhausted confirmation retries
are logged explicitly.
The 30-second `BACnet queue` log reports cumulative receive drops, the
observed peak queue depth, and maximum queue delay. The observed depth is
sampled after enqueue and can undercount a peak during concurrent dequeue;
these metrics do not replace a simultaneous-traffic load test.

All-zero RX samples with one received byte per transmitted frame strongly
suggest local direction-switching artefacts rather than valid trunk traffic.
The RX pull-up prevents a floating input while RO is disabled, but cannot
correct a transceiver that actively drives RO low. Verify DI, RO, and joined
DE+/RE against the active protocol's GPIO settings. During receive, DE+/RE must be low
and RO should be UART idle-high between frames, at a voltage safe for a 3.3 V
input. Check the transceiver and A/B wiring against the working installation.

The gateway is a Modbus **master**. Windows PowerHud must run as an RTU
**slave/server**, unit 1, 9600 baud, 8N1, serving input registers 0 through 3.
The default polling groups these into two FC04 reads of two registers each.
The firmware logs the first successful value for each point and recovery
after a communication error. Failed requests include unit, function,
address, count, and ESP error; 30-second summaries distinguish timeouts
from exception responses. A timeout alone does not establish a mapping bug:
check that the simulator receives the requests and sends responses.
For writable mappings, a BACnet write is acknowledged when queued, not when
the Modbus slave completes it. Setting Out_Of_Service cancels queued writes
that the worker has not claimed; a claimed write may finish. Cancelled writes
are discarded rather than replayed.

On each separate MAX485 board, connect DE and active-low /RE together to
that bus's direction GPIO, connect a common reference ground, and verify
A/B polarity, bus bias, and termination. Ensure the transceiver's RO output
is safe for the ESP32's 3.3 V inputs.

## Build

Requires ESP-IDF 6.0.2 and the dependencies declared in
`main/idf_component.yml`. Configure the ESP32-S3 target and project settings,
then build with the normal ESP-IDF project workflow. Building does not flash
the device.
