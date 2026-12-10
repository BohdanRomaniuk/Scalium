# Scalium staircase firmware

Firmware for an ESP32 that lights a staircase with an addressable LED strip and a motion sensor
at each end.

- The light runs **in the direction you walk**, starting at the sensor you passed.
- It goes dark **3 seconds after you pass the second sensor**, step by step, behind you. If
  nobody reaches the second sensor, it goes dark 10 seconds after the last movement.
- It only reacts **between sunset and sunrise**, worked out on the controller for where you live.
- Eight calm, **warm looks**, another one on every walk, mostly warm white and yellow.
  Nothing blinks, nothing moves faster than a slow breath.
- Whenever the two sensors do not add up to one person walking one way, it **stays lit** and
  switches off by a timer. It never guesses its way into leaving somebody in the dark.
- One web page for everything: settings, a live view of the stairs, a list of what the sensors
  reported and what was decided, Wi-Fi, firmware updates.

It uses the same wiring as the WLED build in `../wled`, so the two can be swapped without
touching a wire, in both directions.

## What a walk looks like

With the default settings, somebody passing the sensor at the first step at 0.5 s and the sensor
at the last step six seconds later (`#` lit, `+` and `-` fading, `.` dark; this is printed by
the tests):

```
   time  first step ........ last step
  0.50s  [..............]            sensor at the first step fires
  1.00s  [##+-..........]            steps come on 0.1 s apart, each fading in over 0.4 s
  1.50s  [#######+-.....]
  2.25s  [##############]
  6.50s  [##############]            sensor at the last step fires: wait 3 s
  9.75s  [+#############]            going dark from the end where the walk began
 10.75s  [...--#########]            0.22 s apart, each fading out over 0.7 s
 11.75s  [........-+####]
 13.00s  [..............]
```

Each step opens from its middle towards its two ends, like a pool of light.

## How it decides

The plain walk is the story above. For everything else there is one principle: **no step goes
dark under a person, and when in doubt the stairs stay lit.**

| What the sensors report | What the stairs do |
|---|---|
| The entry sensor fires again during a walk | Somebody else stepped on. The stairs wait for as many arrivals at the other end as there were entries (up to four). |
| The far sensor fires sooner than anybody can walk the stairs (*Fastest possible walk*, 2 s) | Two people from both ends, or a sensor that sees too much. The stairs light from both ends and stay lit until both sensors have been quiet for 10 s, then all steps fade out together. |
| Nobody reaches the far sensor (turned back, or only walked past) | The same timer: 10 s after the last movement, then a slow fade. |
| More movement at the far sensor during the 3 s wait | The wait starts again. |
| The entry sensor fires during the wait | The walk goes on, everything stays lit. |
| Somebody arrives while the steps are going dark | The stairs light again at once, from that person's end. Steps that are still lit simply stay lit. |
| Sunrise comes during a walk | The walk is finished as usual. |
| A sensor reports movement without a break for three minutes | It is taken to be faulty and ignored until it goes quiet. The page shows it in red. |
| A sensor is already high when the controller starts | Not a walk: motion sensors do that while they warm up. |

### Night

In the mode *To movement, at night* the stairs react between sunset and sunrise. Both are worked
out on the controller from the date and the place (Lviv, 49.84 N 24.03 E, unless changed on the
page), with the method WLED uses: the sunrise equation from the *Almanac for Computers*, with the
sun's upper edge on the horizon. The tests check that it gives the very minutes WLED showed for
Lviv, and that it stays within two minutes of an independent astronomy library through the year.
*Night starts after sunset by* and *Night ends after sunrise by* move the two moments by up to
three hours either way.

The clock comes from the internet (NTP) and runs on UTC. There is no time zone to set and no
daylight saving time to get wrong; the page shows times in the time zone of the phone that
views it. **Without a clock** (no Wi-Fi, no internet) the controller waits 20 seconds after
start-up and then treats every hour as night, so the stairs still work.

### Looks

| Look | |
|---|---|
| Warm white | Plain and steady. *Warmth* moves it between a light warm white and deep amber. |
| Candlelight | Every step is its own candle, wandering gently in brightness. |
| Embers | Deep orange with slow brighter patches drifting through it. |
| Sunset | Gold at one end of the stairs fading into dusk red at the other. |
| Golden tide | Warm gold with a slow wave of brightness rolling along with the walker. |
| Lava | Thin glowing veins of orange and yellow in a dark red crust, creeping along with the walker and changing shape as they go. |
| Honey | Golden yellow with soft, paler light drifting through it. |
| Warm mist | Warm white with slow, soft drifts of brightness, like light through linen. *Warmth* applies here too. |

*A different look on every walk* is on: every walk gets another look, never the same one twice
in a row, and the warm white and yellow ones (Warm white, Warm mist, Honey, Golden tide) come
round nearly twice as often as the redder ones. Turned off, the stairs keep the one chosen
under *Look*. A look never changes while any step is lit. The USB log names the look of each
walk.

Every look is checked by the tests: warm everywhere (never more green than red, never more blue
than green), never close to dark on a lit step, no LED changing by more than 3 of 255 levels from
one picture to the next, and no jump when the effect clock starts again.

### Brightness and the power supply

The picture is dimmed whenever it would need more current than the supply can deliver
(`kSupplyLimitMa` in `include/config.h`, 3000 mA), counting 55 mA for an LED at full white, as
WLED does. With 504 LEDs that is reached at a brightness of about 13 % for *Warm white* and *Honey*,
and 15 to 22 % for the other looks; the slider does nothing above that, and the page says what the
brightness is held at. The level is settled before the first step lights, so steps do not come
on bright and then dim as the others join them. More light needs a stronger supply, wiring
that can carry it, and then a higher `kSupplyLimitMa`.

## Hardware

| | |
|---|---|
| Board | ESP32 dev board (classic ESP32, 4 MB flash) |
| LEDs | WS2812B, 14 steps x 36 = 504 LEDs, data on GPIO 16 (labelled `RX2`) |
| Sensor at the first step | signal on GPIO 19 (`D19`). The first step is the one where the LED strip starts. |
| Sensor at the last step | signal on GPIO 17 (`TX2`) |
| Power supply | 5 V, 3 A |

Motion sensors such as HC-SR501 or AM312 connect as they are: signal straight to the GPIO (their
output is 3.3 V), sensor GND joined to ESP32 GND. A sensor counts as triggered while its signal
is HIGH. The pins have their pull-down switched on, so a wire that has come loose reads as "no
movement" and not as somebody on the stairs.

All of this is in `include/config.h`. If the light runs towards you instead of away from you,
tick *Swap the two sensors* on the page; no need to move wires.

## Build, test, install

Requires git and Python 3.

```
python build.py                           # build -> firmware/Scalium_<version>.bin
python build.py --test                    # run the tests on this computer first
python build.py --upload                  # then flash over USB
python build.py --ota <address>           # then install over Wi-Fi on a controller running Scalium
python build.py --over-wled <address>     # then install over Wi-Fi on a controller running WLED
python build.py --monitor                 # then show what the controller reports over USB (Ctrl+C ends it)
```

Add `--port COM5` if serial-port auto-detection picks the wrong one. The first build creates
`.venv/` and downloads the ESP32 toolchain under `~/.platformio` (shared with the WLED build).
Every input is pinned, PlatformIO and its Python packages in `requirements.txt`, the compiler,
SDK and libraries in `platformio.ini`, so a build next year gives the same firmware.

The tests cover everything that decides something: sensor filtering, the walk logic, sunrise and
sunset, the looks, the power limit, and the whole chain from pin levels to the colour of every
LED. They run on the PC in about twenty seconds and need no hardware.

### Three ways to install

| The controller | How |
|---|---|
| is on USB | `python build.py --upload`. Do not erase the flash first: the layout is the same as WLED's, and leaving WLED's files in place is what makes going back possible. |
| runs WLED, on Wi-Fi | `python build.py --over-wled <address>`. By hand: in WLED, **Config > Security & Updates > Update WLED**, tick **Ignore firmware validation**, choose the `.bin` file in `firmware/`. |
| runs Scalium, on Wi-Fi | `python build.py --ota <address>`. By hand: on the page, **System > New firmware**. |

New firmware is written to the spare half of the flash while the running one stays untouched.
The controller only switches over once the whole file has arrived and passed the chip's
integrity check. Should the new firmware crash three times in a row within half a minute of
starting, the controller goes back to the one before it by itself.

### Going back to WLED

Upload `../wled/firmware/WLED_16.0.1_ESP32_Staircase.bin` under **System > New firmware**, or
flash it over USB with `python build.py --upload` in `../wled` (without `--erase`). WLED finds
its settings, presets and Wi-Fi details as it left them: Scalium keeps its own settings
elsewhere and never touches WLED's.

## First start

1. A controller that has no Wi-Fi details opens its own network, **Scalium-Setup**. Join it with
   a phone. Most phones then offer to open the page ("Sign in to network"); if yours does not,
   open <http://192.168.4.1>. A computer that also has a cable connection opens a Microsoft
   page instead, because it still reaches the internet through the cable: type
   <http://192.168.4.1> there yourself.
2. Under **Wi-Fi**, choose your network, enter its password, press **Save and connect**. The
   controller restarts and joins your Wi-Fi.
3. Join your own Wi-Fi with the phone again and open <http://scalium.local>. If the phone does
   not know that name, look up the address of the device called `scalium` in your router.
4. If *Scalium-Setup* shows up again after half a minute, the name or the password was not
   right. Join it and enter them again.
5. Outside Lviv: enter your latitude and longitude under **Night**.
6. Walk the stairs, then read [Placing and tuning the sensors](#placing-and-tuning-the-sensors).

The stairs work without Wi-Fi as well, only without a clock: they then react at any hour.

The setup network has no password, and whoever joins it can change settings and install
firmware. So it is only open when somebody is evidently setting the controller up:

- at start-up, while no Wi-Fi details are stored;
- half a minute after start-up, while the stored details have never worked. Details that have
  worked before do not count: after a power cut the router just needs longer to start;
- when the **BOOT** button on the board is held down for three seconds. Use that after changing
  the router or its password. Press it only while the controller is running: held down while
  the power comes on, it makes the chip wait for a USB upload instead of starting.

It closes when the controller has joined your Wi-Fi, or when no phone has been connected to it
for ten minutes.

| Blue LED on the board | |
|---|---|
| Fast blink | The setup network is open. |
| Slow blink | Wi-Fi details are stored, but the network cannot be reached at the moment. |
| Off | All is well (or no Wi-Fi is set up and the setup network has closed). |

## Settings

Everything is changed on the page and stored in the controller at once.

| On the page | Default | |
|---|---|---|
| React | To movement, at night | Or: to movement day and night, always on, off. |
| Look | Warm white | See [Looks](#looks). |
| A different look on every walk | on | See [Looks](#looks). |
| Brightness | 12 % | See [Brightness and the power supply](#brightness-and-the-power-supply). |
| Warmth of "Warm white" | 50 % | |
| Lighting up, per step | 100 ms | Time between one step coming on and the next. |
| Going dark, per step | 220 ms | |
| Go dark when the walker reaches the far sensor | on | Off: the far sensor does not end a walk, and the timer below always decides. |
| Wait after the far sensor | 3000 ms | |
| Go dark if nobody arrives within | 10 s | Counted from the last movement either sensor saw, so the sensor's own hold time (2 to 5 s) comes on top. Raise it if somebody in the house needs more than about 12 s for the stairs. |
| Fastest possible walk | 2000 ms | A far sensor that fires sooner than this cannot be the same person. |
| Swap the two sensors | off | |
| Latitude, longitude | 49.84, 24.03 | |
| Night starts after sunset by | 0 min | Negative: before sunset. |
| Night ends after sunrise by | 0 min | Negative: before sunrise. |

The two **Try it** buttons act as if a sensor had fired. They work by day as well.

Fade times, frame rate and everything that describes the hardware are in `include/config.h`
and need a rebuild. The full list of settings with their ranges is one table in
`lib/stairs/src/stairs/settings.h`.

## Placing and tuning the sensors

The quick switch-off depends on one thing: **each sensor must see its own end of the stairs and
nothing else.** A motion sensor sees several metres in a wide cone. Pointed along the stairs it
sees a person at the other end, and the controller can no longer tell a direction.

- Aim each sensor **across** the first or last step, not up or down the stairs. A short tube or
  a strip of tape over part of the lens narrows the view.
- Turn the **hold-time** knob on the sensor to its minimum, and the sensitivity knob down as far
  as still works. The page shows how long each sensor last reported movement ("for 3.6 s").
  Most modules are blind for two or three seconds after that.
- The controller starts to light the first step within a tenth of a second of the sensor's
  signal, but the sensor itself can take up to a second to notice somebody. Let it see the
  approach to the stairs, a step before the first one, and not only the first step itself.

Then walk the stairs and read **What happened** on the page. It lists what each sensor reported
and what was decided, with times to a tenth of a second:

| The list says | Meaning | What to do |
|---|---|---|
| ...fired: lights on from there<br>...fired: walker arrived, going dark shortly<br>Going dark, starting at the ... step | A plain walk. | Nothing. |
| ...fired too soon to be the same person | The far sensor fired within *Fastest possible walk* of the entry sensor. With one person on the stairs, a sensor sees the other end. | Turn or narrow that sensor. |
| ...fired again: now expecting 2 arrivals | The entry sensor fired a second time during the walk. With one person, it saw the walker again further along. | Turn or narrow it; keep its hold time short. |
| Nobody arrived at the other end: fading out | The far sensor never fired, or it was still resting after an earlier pulse. | Check its aim; watch its dot on the page while walking past. |
| The steps start to go dark before you are off the stairs | The far sensor sees you early. | Narrow it, or raise *Wait after the far sensor*. |
| The stairs light up again after you have left them | You were still moving in view of the far sensor when it woke up again. | Narrow it so that it sees the last step and not the landing. |

The same story, live and without Wi-Fi, comes over USB: `python build.py --monitor`. One line
per change, with seconds since start-up and the pin of each sensor.

**On the workbench** two sensors lying next to each other see the same hand and fire together.
The controller then, rightly, lights "both ends" and waits for the timer. From the real sensors
on the bench:

```
106.8 s  sensor at the first step (GPIO 19): movement
106.8 s    -> lights on, starting at the first step
106.9 s  sensor at the last step (GPIO 17): movement
106.9 s    -> too soon to be the same person: lights stay on until all is quiet
109.0 s  sensor at the last step (GPIO 17): quiet, after reporting movement for 1.9 s
109.3 s  sensor at the first step (GPIO 19): quiet, after reporting movement for 2.3 s
113.9 s  sensor at the last step (GPIO 17): movement
113.9 s    -> nothing changes, waiting for quiet
116.8 s  sensor at the last step (GPIO 17): quiet, after reporting movement for 2.7 s
126.8 s    -> no movement for a while: fading out
129.3 s    -> all steps dark
```

Every new movement in view of either sensor starts the timer again, so somebody sitting next to
the bench keeps the steps lit. A plain walk needs the second sensor to fire more than two
seconds after the first (*Fastest possible walk*), which no real walk on the stairs undercuts.
Wave at one sensor, wait, then wave at the other:

```
133.1 s  sensor at the last step (GPIO 17): movement
133.1 s    -> lights on, starting at the last step
135.3 s  sensor at the first step (GPIO 19): movement
135.3 s    -> walker arrived at the first step: going dark shortly
138.3 s    -> going dark, starting at the last step
138.9 s  sensor at the first step (GPIO 19): quiet, after reporting movement for 3.5 s
140.2 s  sensor at the last step (GPIO 17): quiet, after reporting movement for 6.9 s
141.8 s    -> all steps dark
```

The *Try it* buttons a few seconds apart do the same.

## What it cannot know

Two sensors that only say "movement" leave gaps. Most of them end with the stairs lit for longer
than needed. Where a gap can put somebody on dark steps, it says so here.

- **Two people walking towards each other** get the timer, not the quick switch-off.
- **Somebody who only passes the far sensor** during another person's walk looks like that
  person arriving. The steps then start to go dark from the entry end 3 s later, behind the
  walker, who normally stays ahead of the dark; a slow walker can be caught by it.
- **A second person 5 to 8 seconds behind the first** may not be seen at all, because the entry
  sensor is still signalling the first person or resting after it. The dark that follows the
  first person can then catch the second on the last steps. A short hold time on the sensor
  narrows this gap; if it matters in your house, raise *Wait after the far sensor*.
- **Somebody who takes longer than the timer** for the stairs without reaching the far sensor
  sees the steps fade out. Raise *Go dark if nobody arrives within*.
- **Lingering in view of a sensor** after a walk starts a new one, which then runs into the timer.

## Security

- Changing anything needs a request header that only the Scalium page sends, and every request
  must be addressed to the controller by its number or by `scalium` / `scalium.local`. Together
  these keep a web page from somewhere else, opened on a phone in the same Wi-Fi, from
  reconfiguring or reflashing the controller behind your back.
- **System > Password for changes** adds a password (user name `admin`). Reading the status
  stays open. The page is plain HTTP, so the password is only as private as your Wi-Fi.
- The Wi-Fi password and the admin password are stored in the chip's flash, not encrypted.
  They are never sent back over the network, never shown on the page and never printed to the
  serial port. Somebody with the board in their hands and a USB cable can read them out.
- Nothing is sent to the internet except the question for the time.

## The pieces

| | |
|---|---|
| `include/config.h` | Pins, number of steps and LEDs, power supply, fade times, names. |
| `lib/stairs/` | All the logic, in plain C++ with no hardware in it: `sensor` (signal clean-up), `walk` (which steps are lit), `sun` (sunrise and sunset), `effects` and `renderer` (the picture), `settings`, `engine` (all of it as one object: sensors in, pictures out). |
| `src/main.cpp` | The lights task: reads the pins a thousand times a second, sends 50 pictures a second. |
| `src/network.cpp`, `src/web.cpp`, `src/web_page.h` | Wi-Fi, the clock, the page and its API. A separate task on the other processor core, so a slow phone or a missing router never delays a step lighting up. |
| `src/serial_log.cpp` | The **What happened** story written to the USB serial port, for `python build.py --monitor`. |
| `src/storage.cpp` | What survives a power cut. |
| `src/boot_guard.cpp` | Going back to the previous firmware after repeated crashes. |
| `test/` | The tests, run by `python build.py --test`. |
| `partitions.csv` | Flash layout, identical to the WLED build's. |
| `build.py`, `requirements.txt`, `platformio.ini` | The build, with every version pinned. |

The page talks to a small API that can be used from anywhere in the home network. The main
calls (`src/web.cpp` lists them all):

| | |
|---|---|
| `GET /api/status` | What the stairs are doing, sensors, sun times, the list of decisions. |
| `GET /api/settings` | All settings with their allowed ranges. |
| `POST /api/settings` | Change settings: `key=value` pairs, keys as in `settings.h`. |
| `POST /api/trigger` | `end=first` or `end=last`: act as if that sensor had fired. |
| `POST /update` | New firmware, as a file upload in the field `firmware`. |

Requests that change something need the header `X-Requested-With: scalium`. From PowerShell:

```
Invoke-RestMethod http://scalium.local/api/trigger -Method Post -Headers @{'X-Requested-With'='scalium'} -Body @{end='first'}
```

## Troubleshooting

| Symptom | Cause |
|---|---|
| Light runs towards you | Tick *Swap the two sensors*. |
| Nothing lights up by day | That is the default. *React: To movement, day and night* for testing, or use the *Try it* buttons. |
| Nothing lights up at night | The page says why under **Now**. Watch the two sensor dots while somebody walks past: a dot that never lights is a sensor without power or signal. |
| Lights stay on for 10 s or more after a walk | The quick switch-off did not apply. **What happened**, or the USB log (`python build.py --monitor`), says why; see [Placing and tuning the sensors](#placing-and-tuning-the-sensors). |
| A sensor line is red | The sensor has reported movement for three minutes without a break: hold-time knob turned far up, or a wiring fault. It is ignored until it goes quiet. |
| LEDs are dim, and the slider changes nothing | The power supply sets the limit, see [Brightness and the power supply](#brightness-and-the-power-supply). |
| Lights react at any hour | The clock is not set: the page says "The clock is not set". The controller needs Wi-Fi with internet for the time. |
| The first LEDs flicker or show wrong colours | A data-line problem (long wire, no common ground). The other output method can be tried: one line in `src/led_output.cpp`, explained there. |
| `scalium.local` does not open | Use the address from your router. The page shows it under **Wi-Fi** once connected. |
| The router or its password changed | Hold **BOOT** for three seconds, join *Scalium-Setup*, enter the new details. |
| "Last started by a crash / a hang / a drop in the supply voltage" under **System** | Shown in red when the last restart was not a normal one. A drop in the supply voltage points at the power supply or thin wires. |
| git: `unable to get local issuer certificate` | Antivirus HTTPS scanning. `build.py` handles its own downloads. |

## Changing the staircase

Another number of steps or LEDs, other pins, another power supply: `include/config.h`, then
`python build.py --test --upload`. Steps of different lengths are supported by the logic
(`Layout` in `lib/stairs/src/stairs/renderer.h`); `src/main.cpp` builds the layout.

A new look is one more entry in `EffectId`, a name in `effectName()`, a case in
`effectColor()` and its weight in `lookWeight()` (`lib/stairs/src/stairs/effects.h` and
`effects.cpp`), and a higher upper limit for `effect` in `settings.h`. The build and the tests
point out whichever of these was forgotten, and check by themselves that the new look is warm
everywhere, never flickers and stays within the power supply.
