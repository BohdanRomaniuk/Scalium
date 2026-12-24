# CLAUDE.md

Staircase lighting for an ESP32: a WS2812B strip under the steps (14 steps of 36 LEDs by
default) and motion sensors at both ends (and optionally under the stairs). The user-facing
overview is `README.md`; everything about the firmware is in `src/Scalium/README.md`.

## Layout

- `src/Scalium/` — the custom firmware (PlatformIO). This is where the work happens.
  - `lib/stairs/` — all the logic in plain C++, no hardware: sensors, walks, sun, looks,
    power limit, settings, pins, WLED-app message parsing. Covered by tests in `test/`.
  - `src/` — the hardware side: `main.cpp` (lights task), `led_output.cpp` (FastLED),
    `network.cpp`, `web.cpp` (API), `web_page.h` (the whole page), `wled_app.cpp`.
  - `include/config.h` — which end is the top, current per LED, fade times, names.
  - `extra_script.py` — part of the PlatformIO build: the version from `version.txt`, and the
    full flash image (`firmware/Scalium_<version>_full.bin`, written at `0x0`).
  - `simulator/` — the engine in a browser: `sim.cpp` drives `lib/stairs` like `main.cpp` does
    and is compiled to WebAssembly with Zig; `index.html` plays the sensors and the clock and
    draws the stairs in 2D (a plain canvas, the default) or 3D (WebGL 2). `build.py --simulator`
    puts both into one page, `firmware/Scalium_<version>_simulator.html`. `shows.cpp` and
    `redrawn.cpp` have looks that are only proposed. More of those, and the stage that shows a
    look on its own, come from `engine.wasm`, built before (see `simulator/README.md`).
- `src/wled/` — the alternative WLED build for the same wiring. `src/wled/WLED` is a
  submodule.
- `docs/` — logo and README pictures; `docs/development/`: why things are the way they are, see
  "Decisions and their reasons".
- `version.txt` — the firmware version, the only place it is written.
- `.github/workflows/` — `check.yml` runs the tests, the build and the simulator build for
  every pull request; `release.yml` publishes release `v<version>` with both `.bin` files, only
  when started by hand: pushing the tag `v<version>`, or **Run workflow** on the Actions page.

## Commands

Run from `src/Scalium/`. Python comes from `.venv` (created by `build.py` on first use).

```sh
python build.py --test                 # PC tests, then the ESP32 build -> firmware/Scalium_<version>.bin
python build.py --ota scalium.local    # install over Wi-Fi (run it on its own, not together with --test)
python build.py --upload --port COM5   # install over USB
python build.py --monitor              # the controller's USB log
python build.py --simulator            # only the simulator page -> firmware/Scalium_<version>_simulator.html
.venv/Scripts/python.exe -m platformio test -e native   # tests only
```

On Windows set `PYTHONIOENCODING=utf-8 PYTHONUTF8=1` first, or PlatformIO's output can fail
to print.

This machine runs Avast with HTTPS scanning, which re-signs TLS. `build.py` already makes
PlatformIO, pip and git trust the Windows certificate store. Never turn TLS verification off
and never change the global git config. Push with `git -c http.sslBackend=schannel push`.

## How the code is organised

- **Settings** are one table, `STAIRS_SETTINGS` in `lib/stairs/src/stairs/settings.h`: key,
  range, default. Storage, the API and the page all follow it. A new setting is one line
  there, plus a `FIELDS` entry in `web_page.h`.
- **Pins** that may be chosen, and the rule that one pin does one job: `stairs/pins.h`.
  FastLED takes the LED pin as a template argument, so `led_output.cpp` sets up every
  allowed pin and picks one at start-up; a new LED pin restarts the controller.
- **Steps and LEDs per step** are settings too (`stairs/shape.h`: at most 32 steps and
  `kMaxLeds` LEDs). The LED buffers are sized for `kMaxLeds`; the engine and FastLED are set
  up for the stored values at start-up, so a change restarts the controller.
- **Looks** draw a whole step at once (`drawStep()`, `stairs/effects.h`). What is the same for
  the step is worked out once, outside `row.paint()`. The strip leaves about 4 ms of every 20 ms
  for drawing, and the ESP32 is slow at divisions, roots and sines: multiply instead of
  dividing, and use the curves of `stairs/picture.h`. The Christmas looks are played in the
  order of `EffectId`.
- **Power limit**: the engine dims each picture to stay within the `supplyMa` setting.
  FastLED's own power limit stays off; it would dim a second time.
- **FastLED is device-only.** It does not build for the native test environment on Windows,
  so nothing in `lib/stairs` may include it.
- **The page** (`src/web_page.h`) is one HTML file with no external resources (it must work
  on the setup network, without internet).
  - It is written in English. The `UK` table holds the Ukrainian for every text, and a text
    missing from it shows in English. Fixed texts carry `data-t`; texts built in the script
    go through `t('...')`.
  - Every new or changed text needs its `UK` entry.
  - `PAIRS` puts two related settings in one row.
  - Keep hints short: one line, only what the controls do not already say.
- **Security**: changes need the header `X-Requested-With: scalium` and a request addressed
  to the controller itself (`web.cpp`). The WLED app's on/off and brightness are the only
  exception (`wled_app.cpp`).

## Decisions and their reasons

`docs/development/` records what was decided, why it works and what failed before. Open only the
file that fits the task, before you start on it; none is needed for anything else.

- `docs/development/sensors-and-walks.md` — before you change `sensor.*`, `walk.*` or the sensor
  side of `engine.*`, or when the stairs light by themselves, stay dark or react late.
- `docs/development/led-output-and-power.md` — before you change `led_output.cpp`, `renderer.*`,
  `pins.*`, `shape.*`, fades, frame rate or power limit, or when LEDs flicker or are too dim.
- `docs/development/looks.md` — before you add, change or judge a look.
- `docs/development/web-page-and-api.md` — before you change `web*`, `json_writer.h`, `network.cpp`,
  `storage.cpp`, `wled_app.cpp` or add a setting or an event.
- `docs/development/build-install-release.md` — before you change the build, partitions or
  workflows, or when a build, an install or a release fails.
- `docs/development/simulator.md` — before you change `simulator/` or rely on what it shows.

## Working rules

- Bump `version.txt` for every firmware change. One commit per version, message
  `Scalium X.Y.Z: <what changed>`, with the details in the body. Releases are never automatic:
  push a `v<version>` tag (which publishes a public release) only when the user asks.
- After changing `src/web.cpp` or `src/web_page.h`, check the result on the device:
  - `/api/status` and `/api/settings` still parse as JSON;
  - the page script has no errors;
  - the layout still works at phone width (390 px).

  The PC tests do not cover the page.
- Update `README.md` and `src/Scalium/README.md` when a feature or a page label changes.
- When a decision changes or a new one proves itself, update its entry in `docs/development/` too.
- To retake `docs/web-page.png`:
  1. Press a *Try it* button, so the stairs are lit.
  2. Within about 3 s, take a screenshot with headless Chrome: `--lang=en-US`, a fresh
     profile, `--force-device-scale-factor=2`, `--window-size=600,...`.
  3. Crop it below the **Walking** section.
- Tell the user about every flash. Going back to WLED, or erasing the flash, needs their
  go-ahead first.
- Commit and push only when asked. `master` is the main branch: do new work on a branch of
  its own and bring it in with a pull request. Never merge a pull request yourself.
- Do not apply `src/wled/RELAY_PLAN.md` and do not edit the `src/wled/WLED` submodule unless
  asked.
- Never name the developer whose staircase project some of the firmware's ideas come from,
  anywhere in the repository or in commit messages. The user's own project, Luminance, may be
  named.
- Keep private data out of the repository: the Wi-Fi password (never printed, logged or sent
  back by the firmware either), the home network's name, and its addresses. Write
  `scalium.local` or "the address the page shows" instead.
