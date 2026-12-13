# Plan: relay that powers the LED strip only during a walk

**Status: plan only, written 2026-12-08. Nothing in this file is applied** to the device, to
`cfg.json`, to `presets.json` or to the build. What is installed is the setup without a relay
described in `README.md`. Finish testing that first (see [Order of work](#order-of-work)).

The plan comes from reading the WLED 16.0.1 source. None of it has been run on the device, so
the behaviour described here is a prediction until step 2 of the order of work confirms it.

"A walk" below means one sensor-triggered run: the steps sweep on, stay lit for 10 s
after the last sensor pulse, sweep off. That is 15 to 20 s in total.

## Goal

- The ESP32 and both motion sensors stay powered all the time.
- The +5 V wire of the LED strip goes through a relay. The relay closes when a sensor starts a
  walk and opens when the last step has gone dark.
- Between sunrise and sunset the relay never closes.

The saving is the idle current of 504 dark LEDs. A typical figure is 0.3 to 0.5 A at 5 V
(1.5 to 2.5 W) around the clock; it has not been measured on this strip.

## How stock WLED does it

No WLED source changes are needed. Two existing settings do the work:

| Setting | What it does |
|---|---|
| **Relay GPIO** (Config > LED & Hardware) | The pin follows master power. It switches on as soon as power is on, and WLED then waits 50 ms before sending LED data. It switches off about 0.6 s after brightness has reached zero. |
| **Toggle On Off** (Config > Usermods > staircase) | The usermod switches master power on when a sensor starts a walk and off when the last step is dark. |

One thing has to move because of this. Today the day/night switch *is* master power: preset 3
turns it off at sunrise and the sensors then do nothing. With *Toggle On Off* a sensor simply
turns the power back on. So the day/night switch becomes "usermod enabled / usermod disabled".

## Parts and wiring

```
5 V supply (+) --+-- ESP32 5V (VIN)
                 +-- both sensors VCC
                 +-- relay module VCC
                 +-- relay COM ... relay NO --- strip +5 V (every feed point)

5 V supply (-) ----- ESP32 GND, sensors GND, relay module GND, strip GND   (never switched)

ESP32 D18 ---------- relay module IN
```

- **Switch +5 V only.** Ground stays connected at all times. With ground switched, the data wire
  becomes the only return path and the first LED or the ESP32 pin can be damaged.
- **Every +5 V feed goes through the relay.** If power is fed into several steps, branch after
  the relay, not before it.
- **Relay signal on GPIO 18 (`D18`).** No setting in `cfg.json` uses it and it is on the same
  side of the board as the other signal wires. `D5`, between `TX2` and `D18`, is skipped because
  it pulses while the ESP32 boots. The pin names assume the usual 30-pin dev board.
- **Relay module:** 5 V coil, contacts rated 10 A or more (WLED limits the strip to 3 A). Take
  one with a "high level trigger" (many have an H/L jumper); the settings below are for that
  type. A "low level trigger" module needs `"rev": true` and probably `"odrain": true`.
- **A mechanical relay clicks** at the start and end of every walk. The silent alternative is a
  high-side switch (P-channel MOSFET load switch) in the +5 V wire. The common cheap MOSFET
  boards switch the ground side and must not be used here.
- Optional: a 330 ohm resistor in the data wire close to the strip, if there is none yet. It
  limits the current into the first LED while the strip has no power.

## Changes

### Settings (`cfg.json`)

| Where in WLED | Now | Planned | Key in `cfg.json` |
|---|---|---|---|
| LED & Hardware > Relay GPIO | unused | `18` | `hw.relay.pin` |
| LED & Hardware > relay polarity | - | pin HIGH while the strip is powered, no open drain | `hw.relay.rev: false`, `hw.relay.odrain: false` |
| LED & Hardware > Turn LEDs on after power up/reset | ticked | not ticked | `def.on: false` |
| Usermods > staircase > Toggle On Off | not ticked | ticked | `um.staircase."toggle-on-off": true` |
| Time & Macros > timers | sunset -> preset 2, sunrise -> preset 3 | add a third: sunrise + 1 minute -> preset 4 | `timers.ins`, new entry with `"hour":255,"min":1,"macro":4` |

Notes for whoever applies it:

- All of it can be sent to `/json/cfg`. The relay pin and *Toggle On Off* take effect at once;
  `def.on` matters only at boot. `timers.ins` is replaced as a whole, so send all three timers.
- Do not go by the *Invert* label in the web UI. In the source a ticked box, which is the
  default, means HIGH = on. Set `"rev": false` and let the dry run show the polarity.
- The two sunrise timers must be in different minutes. Two timers firing in the same minute
  overwrite each other and only the last one runs.

### Presets (`presets.json`)

| Preset | Now | Planned |
|---|---|---|
| 1 Stairs (boot) | `"on":true`, 14 dark segments, look playlist | `"on":false`, add `"staircase":{"enabled":true}`. Brightness, segments and playlist stay. |
| 2 Stairs on (sunset) | `{"playlist":{...},"on":true}` | `{"staircase":{"enabled":true},"playlist":{...}}` |
| 3 Stairs off (sunrise) | `{"on":false}` | `{"on":true,"staircase":{"enabled":false}}` |
| 4 Power off (sunrise + 1 min) | does not exist | `{"on":false}` |
| 10 to 31, the looks | | unchanged |
| Look duration in the playlists of 1 and 2 | `1800` (3 min) | to decide, see quirk 1. Starting value `600` (1 min). |

Why they look like this:

- **Preset 1** must not switch power on, or the relay closes at every boot and stays closed
  until the first walk. `"bri":128` stays in it, so the first walk still uses that brightness.
  `"enabled":true` makes every boot start armed, whatever was saved (see quirk 5).
- **Preset 2** only arms the usermod and restarts the looks. It does not touch power. If the
  steps happen to be lit by hand at sunset, the usermod sweeps them off and switches power off.
- **Preset 3 says `"on":true`, which looks wrong but is deliberate.** When the usermod is
  disabled it lights every step and, if power is off, switches power on. `"on":true` is
  processed first within the same preset, so the usermod's own toggle switches power off again
  before brightness has risen. Result from the idle state: power off, relay never closes, no
  flash.
- **Preset 4** covers the other case. If someone is on the stairs at the moment of sunrise,
  power is already on, the usermod does not toggle, and all steps stay lit. One minute later
  preset 4 switches power off whatever happened.

### Build and docs

- `platformio_override.ini`: add `-D RLYPIN=18`, so a device without settings has the same pin.
- `README.md`: Hardware table (relay row), wiring step in "Set up a new device", both tables in
  "What the two files set", "Using it" (power button, test command), "Looks" (when they change),
  "Saving changes back to these files" (quirk 5), Troubleshooting.
- Delete this file once its content is in the README.

## Quirks to expect

Predicted from the source. Each one is a check in the dry run.

1. **Looks change only during a walk.** A WLED playlist does not advance while power is off.
   The first walk after boot or sunset gets a fresh look at its start. After that the look
   changes at a random moment during a walk, when the timer happens to run out: about one walk
   in ten at 3 minutes, about one in three at 1 minute. Below 20 s a single walk can change twice.
2. **A walk that starts within about a second after the lights finished switching off stays
   dark.** The usermod decides "power is off" from a flag that lags by 0.6 s. The next walk is
   normal again.
3. **Sunrise during a walk:** all steps are lit for up to one minute, then go off.
4. **The power button is no longer the switch for the stairs.** At night, switch them off by
   hand with preset 3, followed by the power button if the steps stay lit, and on again with
   preset 2. By day the power button lights all steps, which works as a manual full light.
   Applying preset 3 a second time while already in day mode also lights all steps.
5. **Saving any settings page during the day stores the usermod as disabled.** Preset 1 undoes
   that at the next boot. A `cfg.json` exported during the day contains `"enabled":false` under
   `um.staircase`; set it back to `true` before committing.
6. **The test command in the README** (`{"staircase":{"bottom-sensor":true}}`) also re-arms the
   stairs when sent during the day. They then stay armed until the next sunrise.
7. **After a power cut during the day** the stairs are armed until the next sunrise. Same as now.
8. **Transition time must never be 0**, neither in LED settings nor in a playlist's
   `"transition"` list. The usermod's power-off rides on a brightness transition. With 0 the
   relay stays closed after a walk and the next walk is dark.

## Order of work

1. **Now: test the setup without a relay**, with the files as committed. Wiring, direction of
   the sweep, the first sunset and sunrise, the looks. Nothing from this plan.
2. **Dry run without a relay.** Apply the settings and presets above. Watch
   `http://<address>/json/pins`: GPIO 18 shows `"s":1` while the relay would be closed. First
   confirm there that GPIO 18 is free. Go on only if every row below passes.

   | Do this | Expected |
   |---|---|
   | Reboot | Pin stays LOW, no step lights. |
   | Trigger a sensor | Pin HIGH, steps sweep on, sweep off after 10 s, pin LOW about a second after the last step. |
   | Trigger again right after the last step went dark | Quirk 2: note how often it really happens. |
   | Apply preset 3 while idle | Pin stays LOW, nothing lights, sensors do nothing afterwards. |
   | Apply preset 3 during a walk, then preset 4 | All steps lit, then dark, pin LOW. |
   | Apply preset 2 | Sensors work again, the first walk shows a look. |
   | Several walks | The look changes only during walks. Settle the duration. |
   | Leave it over one sunrise and one sunset | Day: disabled, pin LOW. Night: armed. |

3. **Add the relay.** First the module alone on `D18`: it must not click while the ESP32 powers
   up or reboots, and it must release fully when the pin is LOW. Then route the strip +5 V
   through it. The first step must light cleanly, and the strip must be fully dark between
   walks. A faint glow means current is reaching the strip through the data wire.
4. **Save it:** export both files (at night, see quirk 5), strip them as described in the
   README, make the build and README changes, commit.

**To undo:** upload the committed `presets.json` (*Restore presets*) and set the settings in
the table back to the "Now" column. Do not restore `cfg.json` for this, because that also clears
the Wi-Fi name.

## Alternatives

- **A. Relay for the night only.** Set only *Relay GPIO* and wire the relay. Presets, timers and
  the usermod stay as they are. The relay is closed from sunset to sunrise and open all day.
  None of the quirks above apply. This is the fallback if the dry run disappoints.
- **B. Own copy of the usermod in this repo** with three small changes: disabling leaves the
  stairs dark, the power check uses the real power state, and each walk picks a random look.
  That removes quirks 1 to 4. The cost is about 570 lines to carry along whenever WLED is
  updated, so only if the quirks turn out to matter.

## To decide before starting

1. Which relay module (high or low level trigger), or a high-side MOSFET switch instead.
2. How often the look should change (quirk 1).
3. Whether every +5 V feed of the strip can be routed through one relay.

## Where this comes from in the source

Paths are inside `WLED/`.

| Fact | File |
|---|---|
| Relay follows brightness, 50 ms wait, 0.6 s off delay | `wled00/button.cpp`, `handleOnOff()` |
| Usermod toggles power at start and end of a walk and when disabled | `usermods/Animated_Staircase/Animated_Staircase.cpp`, lines 200, 256, 303 |
| `"on"` is handled before the usermod's keys within one preset | `wled00/json.cpp`, `deserializeState()` |
| Playlists pause while brightness is 0 | `wled00/playlist.cpp`, `handlePlaylist()` |
| Sunrise and sunset timers, offset in minutes, one preset per minute | `wled00/ntp.cpp`, `checkTimers()` |
| Relay pin state in `/json/pins` | `wled00/json.cpp` |
