# ANENJI Inverters — ESPHome & Home Assistant

Monitor and configure ANENJI solar hybrid inverters locally over RS485, without relying on cloud services.

**Compatibility notice:** Developed and tested with the ANENJI ANJ-3600W-LVP-WIFI (3600 W, 48 V, 120 V), OEM SPI4836M80-300P. Other ANENJI models may work, but have not been tested. Compatibility is not guaranteed. Do not write settings on an unverified model.

## Requirements

### Hardware
- ANENJI ANJ-3600W-LVP-WIFI inverter (other models untested).
- ESP32 development board with an available hardware UART and three suitable GPIOs.
- Half-duplex RS485 transceiver with 3.3 V-compatible logic and controllable DE and /RE pins (an isolated adapter is recommended).
- Suitable ESP32/transceiver power supply, RS485 wiring and inverter RJ45 connection.
- USB data cable for initial flashing.

### Software
- Home Assistant for the dashboard and remote controls.
- ESPHome Device Builder or standalone ESPHome with external component support and the datetime/time entity API.
- ApexCharts Card and TabDeck Card installed as Home Assistant frontend resources.
- HACS is recommended for installing custom cards where available, but manual installation is also possible.
- Internet access during firmware compilation to retrieve the external component and dependencies.
- Local network connectivity between ESPHome and Home Assistant.

Exact minimum Home Assistant, ESPHome and custom-card versions have not been established. Use current compatible releases. No cloud account or MQTT broker is required for normal local operation.

## Features

- Automatic discovery and persistent serial-based binding of up to six inverters.
- Solar, battery, grid, load and energy monitoring.
- Configuration controls, charging/discharging schedules and restart buttons.
- Home Assistant dashboard with per-inverter settings and explanatory popups.

## 1. Hardware and wiring

You need an ESP32, a 3.3 V logic-compatible half-duplex RS485 transceiver with DE and /RE direction control, a suitable power supply and RS485 cable.

On the tested inverter's **RS485-1 RJ45** port:

| Pin | Function |
| --- | --- |
| 1 | A |
| 2 | B |
| 7 | +5 V |
| 8 | GND |

This is not Ethernet. Verify the pinout on your hardware before connecting. Do not connect the 5 V pin to an ESP32 GPIO. Prefer an isolated RS485 adapter, particularly with multiple inverters. Follow the inverter manual and isolate equipment safely before wiring; do not open energized equipment.

Example ESP32 wiring (adjust GPIOs for your board):

| ESP32 | RS485 transceiver |
| --- | --- |
| GPIO17 (TX) | DI |
| GPIO16 (RX) | RO |
| GPIO18 | DE and /RE tied together |
| GND | Logic GND |
| Appropriate supply | VCC per adapter specification |

Connect bus A to inverter A and B to B; follow the adapter's reference-ground and isolation requirements. For multiple devices, use a daisy-chain bus with unique Modbus addresses and appropriate end termination. Do not add termination blindly. Do not run two active Modbus masters on the same bus; use a separate supported port or disconnect the competing polling device.

## 2. Install and flash ESPHome

1. Install ESPHome Device Builder (Home Assistant add-on where supported, or standalone ESPHome).
2. Create a new ESP32 device named `garage-anenji-inverter-manager` with friendly name `Garage ANENJI Inverter Manager` to match the supplied dashboard.
3. Select your actual ESP32 board and configure Wi-Fi. Keep the generated API encryption and OTA credentials.
4. Open the device YAML and merge the blocks from [examples/anenji-esphome-import.yaml](examples/anenji-esphome-import.yaml). Do not duplicate existing top-level keys. Adjust the UART and direction GPIOs for your hardware.
5. Validate the configuration, then choose Install. For the first flash, connect the ESP32 via USB and use the supported local serial installation option (or download the compiled firmware and flash with ESPHome Web). Subsequent updates can normally use wireless OTA.
6. Open Logs. Look for `Discovered inverter serial=...` and `Discovery complete`. The default scan covers addresses 1–6 at 9600 baud, 8N1. Set unique inverter addresses according to the inverter manual; adjust scan_start and scan_end if needed. Keep max_inverters at 6 for the supplied dashboard.

The external component is downloaded automatically from GitHub at build time. No separate manual component installation is needed.

## 3. Add to Home Assistant

Go to Settings > Devices & services > Add integration > ESPHome. Enter the ESP32 hostname or IP address if it is not discovered automatically, and supply the API encryption key when requested. Verify inverter serials and live measurements before using controls.

## 4. Install the dashboard

Follow the [step-by-step dashboard guide](home-assistant/README.md). Install ApexCharts Card and TabDeck Card before importing the YAML. The dashboard uses a fixed entity prefix; the guide explains how to adapt it.

## 5. Energy monitoring

The component exposes daily and lifetime energy readings. Use verified cumulative kWh sensors in Settings > Dashboards > Energy. For multiple inverters, check whether counters are individual or shared before aggregating to avoid double counting. See the dashboard guide for optional power templates and limitations.

## 6. Updating

Rebuild and install the ESPHome device to retrieve component updates from GitHub (the example uses a five-minute refresh interval). Back up your YAML and credentials first. Dashboard updates are separate: download the latest dashboard.yaml and replace the raw dashboard configuration after backing up your existing configuration and preserving entity-ID changes.

## Troubleshooting

- No inverter discovered: verify A/B polarity, port, power, direction control, unique addresses, baud rate and absence of a competing master.
- Missing entities: verify ESPHome API connectivity and actual entity IDs; check the dashboard prefix.
- Custom element not found: install both dashboard cards and refresh the browser.
- Unexpected readings: compare with the inverter display and register documentation before relying on them.
- Settings: confirm the serial and readback; never experiment with battery, grid, phase or restart controls on an unverified model. Restart may interrupt output.

## References

- [Register research](anj-3600w-lvp-wifi.md)
- [Manufacturer manual and protocol documents](docs/)
- [ESPHome installation documentation](https://esphome.io/guides/getting_started_hassio/)
