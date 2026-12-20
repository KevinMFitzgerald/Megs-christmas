# MegChristmas

PlatformIO / Arduino project for the ESP32-2432S028R Cheap Yellow Display.

## Current progress

- CYD display and XPT2046 touch test passed on the connected board.
- Christmas home screen is implemented and flashed.
- Household navigation and Home Assistant presence are implemented.

The common ESP32-2432S028R pin profile is in `include/hardware_config.h`.
The observed ESP32 module is D0WD-V3. The displayed board model/revision is
not captured in the workspace, though the configured display and touch pins
worked during the physical hardware test.

## Build targets

Use the PlatformIO environment selector or CLI:

```sh
pio run -e megchristmas
pio run -e cyd_hardware_test
```

Flash the Christmas screen to a serial port such as COM6:

```sh
pio run -e megchristmas -t upload --upload-port COM6
pio device monitor --port COM6 --baud 115200
```

The hardware diagnostic can be flashed again with `-e cyd_hardware_test`.
It shows display color blocks and live XPT2046 raw touch values.

## Christmas screen and time

The startup screen has a dark forest palette, personalized greeting, digital
clock panel, Christmas countdown, a hand-drawn tree with presents, and
nonblocking animated snow. The display and animation run without Wi-Fi.

The ESP32 has no battery-backed real-time clock on this board profile. To set
the clock, copy `include/wifi_config.example.h` to `include/wifi_config.h` and
fill in your own Wi-Fi SSID and password. That local file is ignored by Git.
Use a 2.4 GHz Wi-Fi network; this ESP32 does not support 5 GHz. The firmware
uses NTP and the Europe/Dublin timezone. Until a valid network time is
available, the screen shows connection status, an unsynced date, and countdown.

## Household presence

Presence is read from configured Home Assistant entities; the ESP32 does not
scan the LAN or identify devices from router traffic. Install Home Assistant
on a server/computer, then enable the Companion app's tracker for each
household member with their consent.

The firmware reads `assets/settings.json` from LittleFS. Copy
`data/settings.example.json` to that path, set `presence.mode` to
`homeassistant`, enter your Home Assistant base URL and each member's
`device_entities` (for example, `device_tracker.kevin`). Create a
long-lived access token in Home Assistant and put it in `presence.token`.
Never commit the token: `assets/settings.json` is ignored by Git.

Build and upload the filesystem, then upload the firmware:

```sh
pio run -e megchristmas -t uploadfs --upload-port COM6
pio run -e megchristmas -t upload --upload-port COM6
```

## Hardware profile

| Function | GPIO |
| --- | ---: |
| TFT SCK / MISO / MOSI | 14 / 12 / 13 |
| TFT CS / DC / Reset | 15 / 2 / ESP32 reset |
| TFT backlight | 21, active high |
| Touch SCK / MISO / MOSI | 25 / 39 / 32 |
| Touch CS / IRQ | 33 / 36 |

The TFT uses an ILI9341 driver on HSPI. The XPT2046 touchscreen is on the
separate VSPI bus with its board-specific pins. Rotation 1 is landscape at
320 × 240. The display SPI clock is set to 27 MHz.

