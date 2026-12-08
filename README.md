# Scalium

ESP32 controller for staircase lighting: an addressable LED strip under the steps and a motion
sensor at each end of the stairs.

There are two firmwares here for the same hardware and the same wiring. Either can be installed
over the other, by USB or over Wi-Fi, and neither disturbs the other's settings.

| Folder | |
|---|---|
| [`Scalium/`](Scalium/README.md) | The custom firmware. The light follows the walker and goes dark behind them a moment after they pass the second sensor, only between sunset and sunrise, in a handful of calm warm looks. Its logic is covered by tests that run on a PC. |
| [`wled/`](wled/README.md) | [WLED](https://github.com/wled/WLED) with its Animated Staircase usermod, built for this staircase, with the device's settings and presets. |

| Hardware | |
|---|---|
| Board | ESP32 dev board (classic ESP32, 4 MB flash) |
| LEDs | WS2812B, 14 steps x 36 = 504 LEDs, data on GPIO 16 (`RX2`) |
| Motion sensors | GPIO 19 (`D19`) at the step where the strip starts, GPIO 17 (`TX2`) at the other end |
| Power supply | 5 V, 3 A |

Each folder has its own `build.py` that builds the firmware from pinned sources and can flash
it, and a README with everything needed to set up a new device from scratch.
