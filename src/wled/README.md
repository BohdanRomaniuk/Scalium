# WLED for the staircase

[WLED](https://github.com/wled/WLED) 16.0.1 with its **Animated Staircase** usermod: a motion
sensor at each end of the stairs lights the steps one by one in the direction you walk, then
switches them off behind you.

This is the official ESP32 build of WLED with that usermod switched on and this staircase's LED
settings as defaults. No WLED source is modified.

| File | Purpose |
|---|---|
| `WLED/` | WLED itself, a git submodule pinned to release `v16.0.1`. The usermod ships inside it (`usermods/Animated_Staircase`). |
| `platformio_override.ini` | The build definition: board, usermod, defaults. |
| `build.py` | Builds the firmware and optionally flashes it. |
| `presets.json` | All presets, exported from the working device. Restored during setup. |
| `cfg.json` | All settings, exported from the working device, without Wi-Fi name, passwords or device name. Restored during setup. |

## Hardware

The wiring is the same as the custom firmware's defaults in `../Scalium` (its settings table,
`lib/stairs/src/stairs/settings.h`), so the two can be swapped without touching a wire. The
three signal pins are all on one side of the board. All of it can be changed later in the WLED
UI without rebuilding. Do not put sensors on `TX0`/`RX0`, which are the USB serial port.

| | |
|---|---|
| Board | ESP32 dev board (classic ESP32, 4 MB flash) |
| LEDs | WS2812, 14 steps x 36 = 504 LEDs, data on GPIO 16 (labelled `RX2`) |
| Current limit | 3000 mA |
| Motion sensors | signal on GPIO 17 (`TX2`) and GPIO 19 (`D19`) |

The usermod treats a sensor as triggered while its signal pin is HIGH. PIR modules such as
HC-SR501 or AM312 work as they are: signal straight to the GPIO (their output is 3.3 V), sensor
GND joined to ESP32 GND. A sensor whose output goes LOW when triggered needs an inverter in
between, because the usermod has no setting for that.

## Build and flash

Requires git, Python 3 and Node.js 20 or newer.

```
python build.py                     # build -> firmware/WLED_16.0.1_ESP32_Staircase.bin
python build.py --erase --upload    # first install: wipe the ESP32, then flash over USB
python build.py --upload            # later USB flashes, settings are kept
```

Add `--port COM5` if serial-port auto-detection picks the wrong one. The first build fetches the
WLED submodule if it is missing and downloads the ESP32 toolchain, about 1.3 GB under
`~/.platformio` and `~/.buildcache`. `.venv/` and `firmware/` are build output and not committed.

Once WLED is running, updates do not need USB: **Config > Security & Updates > Update WLED >
Manual upload**, with the `.bin` from `firmware/`. The *Auto update* button on that page only
knows the official builds and will report that it cannot find this one.

## Set up a new device

Everything the staircase needs is in this folder. On a blank ESP32:

1. **Wire it** as in the Hardware table. The sensor at the end of the stairs where the LED strip
   starts goes to `D19`, the sensor at the other end to `TX2`.
2. **Flash it** over USB: `python build.py --erase --upload`.
3. **Connect to it**: join the Wi-Fi network `WLED-AP` (password `wled1234`) and open
   <http://4.3.2.1>.
4. **Restore the settings**: **Config > Security & Updates > Restore configuration**, choose
   `cfg.json`. The device restarts; join `WLED-AP` again.
5. **Restore the presets**: on the same page, **Restore presets**, choose `presets.json`.
6. **Enter your Wi-Fi** under **Config > WiFi & Network** and save. Do this last, because
   restoring `cfg.json` clears the Wi-Fi name. The device restarts, joins your network and the
   stairs are ready. Find its address in your router, or open `http://wled-XXXXXX.local`.
7. **Outside Lviv**: set your own latitude, longitude and time zone under **Config > Time &
   Macros**, otherwise sunset and sunrise are wrong.

The stairs stay dark until a sensor fires. If the light runs towards you instead of away from
you, swap the two sensor numbers under **Config > Usermods**.

## What the two files set

`cfg.json` and `presets.json` are exports from the working device. If a restore ever fails, the
same result can be entered by hand:

| Where in WLED | Setting |
|---|---|
| Config > LED & Hardware | WS281x, GRB, length `504`, data GPIO `16`, maximum current `3000` mA, *Apply preset* `1` *at boot* |
| Config > Usermods > staircase | Enabled ticked, Segment Delay Ms `150`, On Time S `10`, TopPIRorTrigger Pin `17`, BottomPIRorTrigger Pin `19`, ultrasound boxes and Toggle On Off not ticked, Echo pins unused |
| Config > Time & Macros | *Get time from NTP server* ticked, time zone `EET/EEST`, latitude `49.84` N, longitude `24.03` E |
| Config > Time & Macros, timers | Sunset, offset 0, preset `2`, all weekdays. Sunrise, offset 0, preset `3`, all weekdays |
| Presets | `presets.json` holds them all; they cannot reasonably be typed in by hand |

| Preset | What it does |
|---|---|
| 1 Stairs | Loaded at every boot: one segment per step (14 x 36 LEDs), all dark, and starts the look playlist |
| 2 Stairs on | Run at sunset: master power on and starts the look playlist |
| 3 Stairs off | Run at sunrise: master power off, so the sensors do nothing during the day |
| 10 to 31 | The looks, see below |

After a power cut during the day the stairs are active until the next sunrise, because preset 1
switches master power on.

## Using it

- The WLED power button has to stay on. Switching it off disables the stairs until the next sunset.
- To trigger a run without walking, from PowerShell (`top-sensor` runs the other way):

  ```
  Invoke-RestMethod http://<address>/json/state -Method Post -ContentType application/json -Body '{"staircase":{"bottom-sensor":true}}'
  ```

- `http://<address>/json/state` shows the live sensor readings under `staircase`.

## Looks

Presets 10 to 31 are looks: an effect, a palette and colours applied to every step, without
changing which steps are lit. Presets 1 and 2 start a shuffled playlist that switches to another
look every 3 minutes (`"dur":1800`, in tenths of a second). The first 14 looks use the effect and
colour values of the
[Ultimate WLED Scenes Collection](https://github.com/illiam08/Ultimate-WLED-Scenes-Collection-Pre-configured-Brilliance-to-a-World-of-Vivid-Light-Scenes);
scenes that blink or leave most of a step dark were left out, because the steps must stay visible.
The stock usermod cannot pick a look per sensor trigger, so the change is timed instead.

To add a look, create a preset with *Use current state* unticked and an API command such as
`{"seg":{"fx":38,"fxdef":true,"pal":50,"sx":24,"ix":128}}`, then add its number to the playlists in
presets 1 and 2. To drop a look, delete its preset and remove its number from both playlists. Do
not save preset 1 with *Overwrite with state*: that replaces it with a plain snapshot and the
playlist no longer starts at boot.

## Saving changes back to these files

After changing anything on the device, download both files again under **Config > Security &
Updates** (*Backup presets* and *Backup configuration*) and replace the ones here. WLED never
exports passwords, but the configuration backup contains the Wi-Fi name and the password lengths.
Before committing it, empty the `"ins"` list under `"nw"` and delete every `"pskl"` entry.

## Troubleshooting

| Symptom | Cause |
|---|---|
| Light runs towards you | Swap the two sensor pins in **Config > Usermods**. |
| Steps never switch off | They stay lit while either sensor reports motion, plus *On Time S*. Turn the hold-time trimmer on the sensor to minimum. A sensor pin with nothing connected also reads as motion, because the usermod enables the pull-up. |
| One sensor never triggers, or its reading never changes | Watch the live readings (see "Using it") while moving the wire. A pin with nothing connected must read `true`, and `false` when joined to GND. If it does not, that GPIO is damaged: move the wire to another free pin and set it in **Config > Usermods**. This is why `D19` is used and not `D4`, which was dead on the first board. |
| Nothing lights up | The WLED power button is off, the usermod is not enabled, or the 14 segments are missing (preset 1 is not applied at boot). A run only starts when exactly one sensor is HIGH, so two unconnected pins never trigger. |
| LEDs are dim | The 3000 mA limit caps brightness when many steps are lit. Raise *Maximum PSU Current* under **Config > LED & Hardware** only if the power supply and wiring can deliver it. |
| git: `unable to get local issuer certificate` | Antivirus HTTPS scanning. `build.py` handles its own downloads; for your own git commands run `git config --global http.sslBackend schannel` once. |

## Updating WLED

Move the submodule to a newer [release tag](https://github.com/wled/WLED/releases), rebuild, and
commit the new pin. Replace `<tag>` with the release, written like `v16.0.1`:

```
cd WLED
git fetch --depth 1 origin tag <tag>
git checkout <tag>
cd ..
python build.py
git add WLED
```
