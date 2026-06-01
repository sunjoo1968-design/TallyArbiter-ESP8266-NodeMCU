# TallyArbiter ESP8266 NodeMCU Listener

Wireless Tally Arbiter listener firmware for a NodeMCU Lua WiFi V3 ESP8266 board.

This listener connects to a Tally Arbiter server over Socket.IO and displays Program, Preview, and Idle states using a 0.96 inch SSD1306 OLED display and chained WS2812 NeoPixel LEDs.

## Features

- ESP8266 NodeMCU based wireless tally listener
- Tally Arbiter Socket.IO client
- 128x64 SSD1306 I2C OLED status display
- WS2812 NeoPixel output for performer and operator indicators
- Chained LED layout: performer 8-pixel ring first, operator 8-pixel bar second
- Wi-Fi setup portal using WiFiManager
- Configurable Tally server IP, port, device ID, LED brightness, and idle color
- OLED hold-status screen for setup reset and factory reset
- Idle indicator color options: `G`, `B`, `R`, `Y`, `W`

## Hardware

| Part | Description |
| --- | --- |
| Board | NodeMCU Lua WiFi V3 ESP8266 |
| Display | 0.96 inch SSD1306 I2C OLED, 128x64 |
| Performer LEDs | WS2812 8-pixel ring |
| Operator LEDs | WS2812 8-pixel bar |
| Tally server | Tally Arbiter |

## Pinout

| Function | NodeMCU Pin | ESP8266 GPIO | Target |
| --- | --- | --- | --- |
| OLED SCL | D1 | GPIO5 | SSD1306 SCL |
| OLED SDA | D2 | GPIO4 | SSD1306 SDA |
| NeoPixel DATA | D5 | GPIO14 | Performer ring DIN |
| Setup button | D3 | GPIO0 | On-board FLASH button |
| Power | 3V3 | - | OLED VCC, LED VCC |
| Ground | GND | - | OLED GND, LED GND |

LED signal chain:

```text
NodeMCU D5
  -> Performer WS2812 8-pixel ring DIN
  -> Performer ring DOUT
  -> Operator WS2812 8-pixel bar DIN
```

The tested prototype powered the OLED and 16 WS2812 LEDs from the NodeMCU 3V3 and GND pins at low brightness. For higher brightness or more LEDs, use a separate LED power supply and connect all grounds together.

## Button Behavior

The firmware uses the on-board FLASH button.

| Action | Result |
| --- | --- |
| Hold for 3 seconds, then release | Open Wi-Fi/config setup portal |
| Hold for 10 seconds, then release | Factory reset Wi-Fi and Tally settings |

While the button is held, the OLED shows the hold time and the pending action.

## Arduino IDE Setup

Install the ESP8266 board package by adding this Boards Manager URL:

```text
https://arduino.esp8266.com/stable/package_esp8266com_index.json
```

Recommended board settings:

| Setting | Value |
| --- | --- |
| Board | NodeMCU 1.0 (ESP-12E Module) |
| Upload Speed | 115200 |
| CPU Frequency | 80 MHz |
| Flash Size | 4MB |

Install these libraries from Arduino IDE Library Manager:

- WiFiManager by tzapu
- WebSockets by Markus Sattler
- ArduinoJson by Benoit Blanchon
- Adafruit GFX Library
- Adafruit SSD1306
- Adafruit NeoPixel

## Initial Setup

1. Open `ESP8266_Tally_NodeMCU/ESP8266_Tally_NodeMCU.ino` in Arduino IDE.
2. Select `NodeMCU 1.0 (ESP-12E Module)`.
3. Compile and upload the sketch.
4. On first boot, connect your phone or PC to the `TALLY-SETUP` Wi-Fi access point.
5. Enter the Tally Arbiter server IP, port, device ID, and LED settings.
6. Save the configuration and reboot the device.

Default idle LED setting:

```text
Idle Brightness: 1
Idle Color: B
```

Idle color values:

| Value | Color |
| --- | --- |
| `G` | Green |
| `B` | Blue |
| `R` | Red |
| `Y` | Yellow |
| `W` | White |

## Repository Layout

```text
ESP8266_Tally_NodeMCU/
  ESP8266_Tally_NodeMCU.ino
docs/
  TALLY-Sunjoo_V1.0_ESP8266_제작_설치_가이드.md
```

Large generated files, such as PDF build/setup guides, are published as GitHub Release assets instead of being stored directly in the repository.

## Downloads

Download the PDF setup guide from the latest GitHub Release:

[GitHub Releases](https://github.com/sunjoo1968-design/TallyArbiter-ESP8266-NodeMCU/releases)

## Notes

This is a custom ESP8266 listener implementation for Tally Arbiter. It is maintained separately from the upstream Tally Arbiter project.
