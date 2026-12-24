<div align="center">

<img src="docs/logo.svg" width="112" alt="Scalium logo">

# Scalium

**Staircase lighting that follows you.**

ESP32 firmware for an addressable LED strip under the steps and a motion sensor at each end of
the stairs. The light runs ahead of you in the direction you walk and goes dark behind you.

[![ESP32](https://img.shields.io/badge/ESP32-classic%2C%204%20MB-31c469?logo=espressif&logoColor=white)](#hardware)
[![PlatformIO](https://img.shields.io/badge/build-PlatformIO-31c469?logo=platformio&logoColor=white)](src/Scalium/platformio.ini)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-31c469?logo=cplusplus&logoColor=white)](src/Scalium/lib/stairs)
[![Tests](https://img.shields.io/badge/tests-run%20on%20the%20PC-31c469)](src/Scalium/test)
[![LEDs](https://img.shields.io/badge/LEDs-WS2812B-31c469)](#hardware)
[![Release](https://img.shields.io/github/v/release/BohdanRomaniuk/Scalium?color=31c469)](https://github.com/BohdanRomaniuk/Scalium/releases/latest)
[![FastLED](https://img.shields.io/badge/driver-FastLED-31c469)](src/Scalium/src/led_output.cpp)
[![Page](https://img.shields.io/badge/page-English%20%7C%20Ukrainian-31c469)](#features)
[![WLED app](https://img.shields.io/badge/works%20with-WLED%20app-31c469)](src/Scalium/README.md#the-wled-phone-app)

[Features](#features) •
[How it works](#how-it-works) •
[Hardware](#hardware) •
[Getting started](#getting-started) •
[Repository](#repository-layout) •
[Full documentation](src/Scalium/README.md)

</div>

<br>

<p align="center">
  <img src="docs/web-page.png" width="420" alt="The Scalium web page in English: the stairs lit during a walk, the location with today's sunrise and sunset, the light and walking settings">
  <br>
  <sub>The controller's own web page, during a walk. Everything is set up and watched from here.<br>
  <b>EN / UA</b> at the top switches the whole page between English and Ukrainian.</sub>
</p>

## Features

- **Follows the walker.** The steps light one after another from the sensor you passed, the
  first one the moment it sees you, and go dark behind you as you reach the other end (the
  wait is set on the page).
- **Never leaves anyone in the dark.** Two people from both ends, somebody turning back, a
  follower: whenever the sensors do not add up to one person walking one way, the stairs stay
  lit and switch off by a timer.
- **Not fooled by a noisy wire.** Short blips on a sensor wire are ignored, and right after
  going dark the stairs do not light up again by themselves. Somebody who goes on moving in
  front of a sensor gets the light back all the same.
- **Only at night.** Sunrise and sunset are worked out on the controller for where you live,
  to the very minutes WLED shows.
- **Calm, warm looks.** Eight looks in warm white, gold and amber: one you choose, or another
  one on every walk.
  Nothing blinks; no LED changes faster than a slow breath.
- **Christmas mode.** Every day between two times you choose, or from sunset, all steps glow
  with 44 colourful looks taking turns, and walking makes no difference.
- **Under the stairs.** An optional third sensor lights the top steps for whoever walks
  underneath.
- **Within the power supply.** The picture is dimmed whenever it would need more current
  than the supply delivers, before the first step comes on. The limit is set on the page.
- **Wiring on the page.** The pins of the LED strip and of all three sensors are chosen on the
  page; only pins that are safe to use are offered.
- **One web page for everything.** Settings, a live view of every step and sensor, a list of
  what was decided and why, Wi-Fi setup, firmware updates over Wi-Fi. Compact on a phone,
  with related settings side by side.
- **English and Ukrainian.** The page speaks both and switches at once with **EN / UA**; on the
  first visit it follows the phone's language.
- **In the WLED app.** The stairs show up in the WLED phone app (Android and iOS) next to your
  other lights, with an on/off switch and a brightness slider; tapping them opens this page.
- **Safe updates.** New firmware goes to the spare half of the flash; after three crashes in a
  row the controller goes back to the previous one by itself.
- **Tested on the PC.** Sensor filtering, the walk logic, the sun, every look and the power
  limit are covered by tests that need no hardware.

## How it works

Somebody passes the sensor at the first step at 0.5 s and the one at the last step six seconds
later, with a 3 s wait after the far sensor (`#` lit, `+` and `-` fading, `.` dark; printed by
the tests):

```
   time  first step ........ last step
  0.50s  [..............]            sensor at the first step fires
  0.75s  [##-...........]            the first step lights at once, the rest 0.1 s apart
  1.25s  [#######-......]            each fading in over 0.15 s
  2.00s  [##############]
  6.50s  [##############]            sensor at the last step fires: wait 3 s
  9.75s  [+#############]            going dark from the end where the walk began
 10.75s  [...-+#########]            0.22 s apart, each fading out over 0.7 s
 11.75s  [........-+####]
 13.00s  [.............-]
```

Each step opens from its middle towards its two ends, like a pool of light. Every case that is
not a plain walk is described in [How it decides](src/Scalium/README.md#how-it-decides).

### Christmas mode

<p align="center">
  <img src="docs/christmas-looks.png" alt="The 44 Christmas looks, each shown as the 14 steps of the staircase">
</p>

44 looks take turns: Christmas pictures and colour shows as large as the whole staircase, and
twelve patterns adapted from the SmartChristmasTree sketch in
[Luminance](https://github.com/BohdanRomaniuk/Luminance/tree/master/obsolete/SmartChristmasTree),
slowed down and made seamless for stairs. Each tile above is the whole staircase, one row per
step. *Previous look* and *Next look* on the page step through them. See
[Christmas mode](src/Scalium/README.md#christmas-mode).

### Simulator

<p align="center">
  <img src="docs/simulator.jpg" alt="The simulator showing the Party look: on the left in 2D, every LED on fourteen steps seen from the front; on the right in 3D, the light falling on the steps and the wall">
</p>

The firmware's own engine, compiled to WebAssembly, in a browser: the staircase, a clock, people
walking up and down and every setting. It opens in 2D, with every LED seen from the front; the
**2D / 3D** switch turns it into a staircase to look around, with the light each strip throws on
the step below it and on the wall. Walks, the Christmas hours and every look behave as on the
controller. `python build.py --simulator` makes it, one page that opens from disk. See
[Simulator](src/Scalium/README.md#simulator).

## Hardware

| Part | |
|---|---|
| Board | ESP32 dev board (classic ESP32, 4 MB flash) |
| LEDs | WS2812B, 14 steps × 36 = 504 LEDs, data on **GPIO 16** (`RX2`) |
| Sensor at the first step | **GPIO 19** (`D19`), at the step where the strip starts |
| Sensor at the last step | **GPIO 17** (`TX2`) |
| Sensor under the stairs | **GPIO 21** (`D21`), optional |
| Power supply | 5 V, 3 A |

Motion sensors such as HC-SR501 or AM312 connect directly: signal to the GPIO, GND to GND.
The pins and the staircase above are the defaults. Other pins, another power supply, and
another number of steps or LEDs per step (up to 32 steps and 1000 LEDs) are chosen on the
page, under **Wiring and power**.

## Getting started

The quickest way: download `Scalium_<version>_full.bin` from the
[latest release](https://github.com/BohdanRomaniuk/Scalium/releases/latest) and write it to the
board at address `0x0`, with `esptool.py --chip esp32 write_flash 0x0 <file>` or Espressif's
[web flasher](https://espressif.github.io/esptool-js/).

To build it yourself, you need git and Python 3; everything else is downloaded and pinned by
the build.

```sh
git clone https://github.com/BohdanRomaniuk/Scalium.git
cd Scalium/src/Scalium
python build.py --test --upload        # run the tests, build, flash over USB
```

1. The controller opens its own Wi-Fi, **Scalium-Setup**. Join it with a phone; the page opens
   by itself, or go to <http://192.168.4.1>.
2. Under **Wi-Fi**, choose your network, enter its password and press **Connect**. The
   controller restarts and joins it.
3. Open <http://scalium.local>. Outside Lviv, enter your latitude and longitude under **Night**.
   Wired differently, or a different power supply? Set it under **Wiring and power**.

Later updates go over Wi-Fi:

```sh
python build.py --ota scalium.local
```

The [firmware README](src/Scalium/README.md) covers every setting, placing and tuning the sensors,
the USB log, the API and troubleshooting.

## Repository layout

| Folder | |
|---|---|
| [`src/Scalium/`](src/Scalium/README.md) | The custom firmware: the logic in plain C++ with its tests, the web page, the build, the simulator. |
| [`src/wled/`](src/wled/README.md) | The alternative: [WLED](https://github.com/wled/WLED) with its Animated Staircase usermod, built for the same wiring, with this staircase's settings and presets. |
| [`docs/`](docs) | The logo and the pictures in this README. [`development/`](docs/development) records what was decided for the firmware, why it works and what failed before. |
| [`version.txt`](version.txt) | The firmware version, the one place it is written. |
| [`.github/workflows/`](.github/workflows) | The pull request check and the release. |
| [`CLAUDE.md`](CLAUDE.md) | Notes for working on the project with Claude Code: commands, structure, house rules. |

Both firmwares use the same wiring and the same flash layout. Either can be installed over the
other, by USB or over Wi-Fi, without touching a wire, and neither disturbs the other's
settings. Each firmware folder has its own `build.py` and a README with everything needed to
set up a new device from scratch.

## Development

```sh
cd src/Scalium
python build.py --test                 # the tests, about 20 s, no hardware needed
python build.py --monitor              # what the controller reports over USB
python build.py --simulator            # the engine and its looks in a browser, without the stairs
```

Every input of the build is pinned (PlatformIO and its packages in `requirements.txt`, the
compiler, SDK and libraries in `platformio.ini`), so a build next year gives the same
firmware.

The version is written once, in [`version.txt`](version.txt). GitHub Actions run the tests, the
build and the simulator build for every pull request ([`check.yml`](.github/workflows/check.yml)). A release with
both firmware files is published by hand, by pushing the tag `v<version>`
([`release.yml`](.github/workflows/release.yml)).

## Acknowledgements

- [WLED](https://github.com/wled/WLED): the sunrise calculation the night mode matches, and the
  base of the `src/wled/` build.
- [FastLED](https://github.com/FastLED/FastLED): drives the LED strip, and its palettes, with the
  SmartChristmasTree sketch in [Luminance](https://github.com/BohdanRomaniuk/Luminance), are the
  origin of twelve of the Christmas looks.
