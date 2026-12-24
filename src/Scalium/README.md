# Scalium staircase firmware

Firmware for an ESP32 that lights a staircase with an addressable LED strip and a motion sensor
at each end.

- The light runs **in the direction you walk**, starting at the sensor you passed.
- It goes dark **a few seconds after you pass the second sensor** (5 s to begin with), step by
  step, behind you. If nobody reaches the second sensor, it goes dark 10 seconds after the last
  movement.
- It only reacts **between sunset and sunrise**, worked out on the controller for where you live.
- Eight calm, **warm looks**: one you choose, or another one on every walk.
  Nothing blinks, nothing moves faster than a slow breath.
- Short blips on a sensor wire are ignored, and right after going dark the stairs **do not
  light up again by themselves**, which a noisy sensor wire could otherwise make them do.
  Somebody who goes on moving in front of a sensor gets the light back all the same.
- Whenever the two sensors do not add up to one person walking one way, it **stays lit** and
  switches off by a timer. It never guesses its way into leaving somebody in the dark.
- Optional **third sensor under the stairs**: somebody walking underneath gets the top four
  steps lit, until 10 seconds after they leave. Off until switched on on the page.
- Optional **Christmas mode**: every day between two times you choose, all steps are lit with
  44 colourful looks taking turns, and walking makes no difference.
- One web page for everything: settings, a live view of the stairs, a list of what the sensors
  reported and what was decided, Wi-Fi, firmware updates.

It uses the same wiring as the WLED build in `../wled`, so the two can be swapped without
touching a wire, in both directions.

## What a walk looks like

Somebody passing the sensor at the first step at 0.5 s and the sensor at the last step six
seconds later, with a 3 s wait after the far sensor and 0.22 s per step going dark (`#` lit,
`+` and `-` fading, `.` dark; this is printed by the tests):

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

Each step opens from its middle towards its two ends, like a pool of light.

## How it decides

The plain walk is the story above. For everything else there is one principle: **no step goes
dark under a person, and when in doubt the stairs stay lit.**

| What the sensors report | What the stairs do |
|---|---|
| The entry sensor fires again during a walk | Somebody else stepped on. The stairs wait for as many arrivals at the other end as there were entries (up to four). |
| The far sensor fires sooner than anybody can walk the stairs (*Fastest possible walk*, 2 s) | Two people from both ends, or a sensor that sees too much. The stairs light from both ends and stay lit until both sensors have been quiet for 10 s, then all steps fade out together. |
| Nobody reaches the far sensor (turned back, or only walked past) | The same timer: 10 s after the last movement, then a slow fade. |
| More movement at the far sensor during the wait after it | The wait starts again. |
| The entry sensor fires during the wait | The walk goes on, everything stays lit. |
| Somebody arrives while the steps are going dark | The stairs light again at once, from that person's end. Steps that are still lit simply stay lit. |
| Sunrise comes during a walk | The walk is finished as usual. |
| A sensor reports movement without a break for three minutes | It is taken to be faulty and ignored until it goes quiet. The page shows it in red. |
| A sensor is already high when the controller starts | Not a walk: motion sensors do that while they warm up. |
| A sensor fires within 3 s of the stairs going dark (*Ignore sensors after going dark*) | Ignored, and listed as such. The strip's current switching off can make a sensor wire report movement, and the stairs would light up again and again with nobody there. *Try it* still works. |
| Somebody goes on moving in front of a sensor after the stairs have gone dark | They light again from that end, 9 s after they went dark. The sensor cannot say so by firing: it holds its signal for as long as it sees movement, and for its hold time after that. So once the 3 s above are over, the signal has to go on for a hold time and 1 s more. Only movement after those 3 s makes it last that long; interference during them does not, however often it sets the sensor off. The hold time is taken to be 5 s, or longer if the controller measures more. |
| A sensor pin is high for less than 0.1 s | Ignored: a blip on the wire, not a person. A motion sensor holds its signal for seconds. While the stairs are dark and still the strip makes no interference, so 0.02 s is enough there: the first step lights as soon as the sensor reports somebody. |

### Night

In the mode *To movement, at night* the stairs react between sunset and sunrise. Both are worked
out on the controller from the date and the place (Lviv, 49.84 N 24.03 E, unless changed on the
page), with the method WLED uses: the sunrise equation from the *Almanac for Computers*, with the
sun's upper edge on the horizon. The tests check that it gives the very minutes WLED showed for
Lviv, and that it stays within two minutes of an independent astronomy library through the year.
*Start after sunset* and *End after sunrise* (under **Night**) move the two moments by up to
three hours either way.

The clock comes from the internet (NTP) and runs on UTC; sunrise and sunset need no time zone,
and the page shows times in the time zone of the phone that views it. Only the Christmas hours
are local time: the time zone rule is `kTimeZone` in `include/config.h` (Lviv, summer time
included), and has to be changed there for a staircase elsewhere. **Without a clock** (no
Wi-Fi, no internet) the controller waits 20 seconds after start-up and then treats every hour
as night, so the stairs still work; Christmas mode waits for the clock.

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

With *A different look on every walk* ticked, every walk gets another look, never the same one
twice in a row, and the warm white and yellow ones (Warm white, Warm mist, Honey, Golden tide)
come round nearly twice as often as the redder ones. Unticked, as on a new controller, the
stairs keep the one chosen under *Look* (Lava to begin with). A look never changes while any step is lit. The USB log names the look of each
walk.

Every look is checked by the tests: warm everywhere (never more green than red, never more blue
than green), never close to dark on a lit step, no LED changing by more than 3 of 255 levels from
one picture to the next, and no jump when the effect clock starts again.

### Under the stairs

A third motion sensor (GPIO 21) can watch the space under the stairs. With *Use the sensor
under the stairs* ticked, somebody walking there gets the top steps lit (4 by default, counted
from the last step, `kLastStepIsTop` in `include/config.h`), in the look of the day. They stay
lit while the sensor sees movement and go dark slowly 10 s after it last did. It keeps the hours
of the stairs: at night only, unless *React* says otherwise. A walk on the stairs at the same
time goes on as usual; the steps over the space below just wait until that is quiet too.
Unticked, the sensor is ignored completely, wired or not.

### Christmas mode

With *Christmas mode* ticked, every day from *Every day from* to *Until* (local time; the
hours may run over midnight, and the same two times mean all day) all steps are lit and the
sensors make no difference. With *Start at sunset* ticked, the hours begin at each day's real
sunset instead (the time in the page header; the night shifts do not move it), and the
*Every day from* field shows today's sunset. Where the sun does not set that day, the time set
counts. 44 looks take turns, each shown for *Next look every* (20 s, so a round takes about
15 minutes) and blending into the next over 3 seconds. Every fifth look is a Christmas picture.

*Previous look* and *Next look* change the look at once, to try them all on the stairs. The one
chosen stays for its full time; raise *Next look every* to watch it for longer. The buttons work
only while the Christmas looks are shown, so during the hours.

Christmas pictures, each as large as the whole staircase:

| Look | |
|---|---|
| Christmas tree | A tree against a red wall, a string of bulbs winding round it, a star on top. |
| Snowman | A snowman in a red hat and scarf, looking from side to side while snow falls. |
| Present | A red box as high as the stairs, with a golden ribbon and bow. |
| Street lamp | A street lamp on a winter night, snow blowing through its light. |
| Christmas star | A bright star with a long tail over a town at night. |
| Gift ribbon | A ribbon, red outside and gold inside, winding up over green. |
| Paper lanterns | Glowing paper lanterns rising into the night. |
| Northern lights | Two curtains of green and violet light waving in the night sky. |
| Candy cane | Red and white stripes winding up a candy cane. |

Gradients and shows for any occasion, over the whole staircase too:

| Look | |
|---|---|
| Ukrainian flag | Blue above yellow, rippling in a light wind. |
| Carpathians | Ridge behind ridge at dawn, mist moving through the valleys. |
| Turning gradient | One gradient over everything, its direction going round like the hand of a clock. |
| Watercolour | Six wet paints wandering over the stairs and running into each other. |
| Satin | Heavy silk in deep, swaying folds, slowly changing colour. |
| Hourglass | Coloured sand running through the narrow middle of the stairs. |
| Ripple pool | Rings from four places running through each other on blue-green water. |
| Day and night | Sunrise, noon, sunset, then the moon and stars: a day in two minutes. |
| Cotton candy | Pink, peach, lavender and light blue sliding past in soft puffs. |
| Peacock | Teal, emerald, gold and violet flowing up in feathered arcs. |
| Ocean depth | Bright turquoise at the top, deep blue at the bottom, sunlight playing in the water. |
| Fire and ice | Fire from below and ice from above, pushing each other back and forth. |
| Soap bubble | The shifting colours of a soap film. |
| Rainbow garland | A rainbow ribbon wound round the stairs like a garland round a tree. |
| Retro sun | A striped sun over a neon floor that rolls towards the foot of the stairs. |
| Code rain | Green signs running down the stairs in columns. |
| Stained glass | A church window in deep colours, the sun wandering behind it. |
| Pinwheel | A paper pinwheel in four colours, turning in a light wind. |
| Neon tunnel | Glowing frames flying out of the middle of the stairs. |
| Kaleidoscope | Six mirrored wedges of coloured glass, turning and changing. |
| Jewel sparkle | Hundreds of small bulbs twinkling, each in the colour of a gradient sliding behind them. |
| Fireflies | Fireflies wandering through a dark green wood, glowing on and off. |
| Beating heart | A big red heart beating, each beat sending a wave of colour outwards. |

Patterns in which each step is a band or a cloud of its own:

| Look | |
|---|---|
| Blend wave | Two hues drifting round the colour wheel, blending into each other in a slow wave. |
| Emerald | Shades of Christmas-tree green moving like slow clouds. |
| Party | Purple, blue, pink, orange and yellow waves running up the stairs. |
| Rainbow | A rainbow marching along the stairs, its bands slowly widening and narrowing. |
| Dusk | Deep red, orange and violet clouds, like a winter evening sky. |
| Landscape | Green, gold and sky blue, flowing down the stairs. |
| Two sines | Two coloured waves, at different speeds, passing through each other. |
| Pink splash | Red and magenta clouds. |
| Lagoon | Blue, cyan and yellow waves. |
| Fairy lights | A green tree with coloured bulbs glowing up and fading here and there. |
| Aurora | Green, blue and violet clouds, like northern lights. |
| Frost | Deep blue, sky blue and white clouds. |

These twelve come from the SmartChristmasTree sketch in the author's
[Luminance](https://github.com/BohdanRomaniuk/Luminance/tree/master/obsolete/SmartChristmasTree)
repository, slowed down and made seamless for stairs. All the Christmas looks keep the rules of
the warm ones (no LED changes by more than 3 of 255 levels from one picture to the next, no jump
when the clock starts again), except that colours are free; nothing is ever close to dark either.

Christmas mode has its own *Brightness* (79 %). The power limit holds as always; with 3 A the
looks reach between 15 % (Cotton candy, Aurora) and 54 % (Paper lanterns) before they are
held back. *React: Off* switches Christmas mode off too. When the hours end, at night the
steps stay lit, showing the last Christmas look, until nobody has moved for 10 s, so nobody is
left in the dark on the stairs; by day they fade out at once. Untick *Christmas mode*, or move
its hours away from now, and they fade out at once at any time. With *React: Always on* the steps
stay lit and the everyday look takes over.

### Brightness and the power supply

The picture is dimmed whenever it would need more current than the supply can deliver
(*Power supply* under **Wiring and power** on the page, 10000 mA to begin with), counting 55 mA
for an LED at full white, as WLED does. The current is worked out for every picture before it
goes to the strip, so FastLED's own power limit is not used: it would dim a second time, after
the engine has already spread the in-between levels over neighbouring LEDs. With 504 LEDs (the
default 14 steps of 36) and a 3 A supply the limit is reached at a brightness of about 13 % for
*Warm white* and *Honey*, and 15 to 22 % for the other looks; with 10 A at four times that,
about 52 % and 60 to 88 %. The slider does nothing above that, and the page says what the
brightness is held at. The level is settled before the first step lights, so steps do not come
on bright and then dim as the others join them. More light needs a stronger supply, wiring
that can carry it, and then a higher *Power supply* on the page. A lower number than the
supply's rating keeps the supply cooler and the stairs dimmer.

## Hardware

| | |
|---|---|
| Board | ESP32 dev board (classic ESP32, 4 MB flash) |
| LEDs | WS2812B, 14 steps x 36 = 504 LEDs, data on GPIO 16 (labelled `RX2`); about 28 A if all were at full white |
| Sensor at the first step | signal on GPIO 19 (`D19`). The first step is the one where the LED strip starts. |
| Sensor at the last step | signal on GPIO 17 (`TX2`) |
| Sensor under the stairs (optional) | signal on GPIO 21 (`D21`). Ignored until ticked on the page. |
| Power supply | 5 V, 3 A |

Motion sensors such as HC-SR501 or AM312 connect as they are: signal straight to the GPIO (their
output is 3.3 V), sensor GND joined to ESP32 GND. A sensor counts as triggered while its signal
is HIGH. The pins have their pull-down switched on, so a wire that has come loose reads as "no
movement" and not as somebody on the stairs.

These pins are the defaults. Other pins are chosen on the page, under **Wiring and power**;
the controller offers only pins that are safe to use (the list and the reasons are in
`lib/stairs/src/stairs/pins.h`) and refuses one pin for two jobs. Sensors move to a new pin
at once; for a new LED strip pin the controller restarts by itself, because FastLED fixes the
pin when it starts. Pins 34, 35, 36 and 39 are offered for sensors only and have no
pull-down, so a sensor there must stay connected. The number of steps and of LEDs on each
step are set there too: up to 32 steps and 1000 LEDs in all (the strip takes 30 µs per LED to
receive a picture, so a longer one could not keep up with 50 pictures a second). A change
restarts the controller, which sets the strip up for the new length. If the light runs towards you instead of away from you, tick *Swap the
two sensors* on the page; no need to move wires.

## Build, test, install

Requires git and Python 3.

```
python build.py                           # build -> firmware/Scalium_<version>.bin and _full.bin
python build.py --test                    # run the tests on this computer first
python build.py --upload                  # then flash over USB
python build.py --ota <address>           # then install over Wi-Fi on a controller running Scalium
python build.py --over-wled <address>     # then install over Wi-Fi on a controller running WLED
python build.py --monitor                 # then show what the controller reports over USB (Ctrl+C ends it)
python build.py --simulator               # only the simulator, see below
```

`Scalium_<version>.bin` is for installing over Wi-Fi; `Scalium_<version>_full.bin` holds the
bootloader and partition table as well, for a first install over USB at address `0x0`. The
version is in `version.txt` at the root of the repository. Ready-made files for every version
are on the [Releases](https://github.com/BohdanRomaniuk/Scalium/releases) page.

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

## Simulator

`python build.py --simulator` compiles `lib/stairs` to WebAssembly and puts it in one page,
`firmware/Scalium_<version>_simulator.html`. It opens from disk in any browser, with no server
and no internet; only the 3D view needs WebGL 2. The engine in it is the controller's,
unchanged, so walks, the Christmas hours, the looks and the power limit behave as on the stairs;
the page plays the sensors, the clock and the strip, and draws the light on the stairs. The
first run downloads the compiler, Zig, pinned in `simulator/requirements.txt`.

| | |
|---|---|
| **All looks** | On the picture, and the default: every look side by side, each on small stairs. **Proposed** has the looks the controller does not have yet: Ukraine, gradients over all the stairs, light shows and living pictures for any occasion, then those for every evening and for Christmas, and other ways the steps could come on. **New versions** shows the 20 looks of version 1.7.0, each beside one redrawn for a staircase. ♥ puts one into **My picks**, a list to copy. |
| **2D / 3D** | On the picture. 2D shows the stairs from the front with every LED, not to scale. 3D is a staircase in a room, to look around: drag to turn, scroll or pinch to come closer. |
| **Show** | What the controller shows, one look on its own, or your picks in turn; with every step lit or on a walk. |
| **Clock** | Date and time, in the controller's time zone (`config.h`), and how fast the clock runs. |
| **People** | Walk up or down (0.6 s a step), or movement at one sensor. Each sensor's output stays high for 3 s, like a PIR sensor's. |
| Settings | The same as on the page, with the same defaults. **Settings from your controller** takes over everything at once: paste what `http://scalium.local/api/settings` shows. |
| **View** | Exposure and the material of the steps; in 3D also where to look from and the width of the steps. |
| **What happened** | The engine's decisions, worded as on the page. |

What the drawing assumes: each strip lies in a profile under the nose of its step and shines
down, on the riser below it and on the step below that; steps rise 17 cm and go 28 cm, with a
wall on one side. The light falls off with distance and angle, the lit steps throw some back
into the room, and steps in its way cast shadows. 2D shows only the light on the risers. On a
slow graphics card 3D gets softer rather than slower. A screen cannot be as bright as LEDs in a
dark stairwell, so compare looks with each other rather than with the real stairs; **Exposure**
makes the whole picture brighter or darker.

The sensors in the simulator are clean: no noise on the wires, no sensor that keeps firing. The
clock is set from the start. Wi-Fi, the page and the WLED app are not part of it.

## First start

1. A controller that has no Wi-Fi details opens its own network, **Scalium-Setup**. Join it with
   a phone. Most phones then offer to open the page ("Sign in to network"); if yours does not,
   open <http://192.168.4.1>. A computer that also has a cable connection opens a Microsoft
   page instead, because it still reaches the internet through the cable: type
   <http://192.168.4.1> there yourself.
2. Under **Wi-Fi**, choose your network, enter its password, press **Connect**. The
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

## The WLED phone app

The stairs show up in the WLED app ([Android](https://play.google.com/store/apps/details?id=ca.cgagnier.wlednativeandroid),
iOS) like any WLED light: the app finds them on the Wi-Fi by itself (or add them by the address the page shows under
**Wi-Fi**), lists them as **Scalium** and opens this page when you tap them.

| In the app | On the stairs |
|---|---|
| On/off switch | Off sets the mode to *Off*; on sets it back to the mode it had before (*Auto* if the controller has restarted since). |
| Brightness slider | The brightness of what is shown now: *Christmas brightness* during the Christmas hours, otherwise *Brightness*. Stored 3 s after the slider is let go. |
| Colour of the entry | The colour of the current look, from the middle of the stairs. |
| Firmware updates | Never offered: the controller tells the app that updates over Wi-Fi are off, and its update page only takes files sent from the Scalium page. |

The app talks to the controller through a part of WLED's interface (`/json`, `/json/state`,
`/json/info` and a WebSocket at `/ws`), described in `src/wled_app.h`.

## Settings

Everything is changed on the page and stored in the controller at once.

The page speaks English and Ukrainian: **EN / UA** at the top right switches every text at
once, without reloading. The browser remembers the choice; on the first visit the page follows
the phone's or computer's language. All the texts are in `src/web_page.h`: the page is
written in English, and the `UK` table next to it holds the Ukrainian for each text. A text
missing from the table shows in English.

| On the page | Default | |
|---|---|---|
| React | To movement, at night | Or: to movement day and night, always on, off. |
| Look | Lava | See [Looks](#looks). |
| A different look on every walk | off | See [Looks](#looks). |
| Brightness | 33 % | See [Brightness and the power supply](#brightness-and-the-power-supply). |
| Warmth of "Warm white" | 85 % | |
| Lighting up, per step | 100 ms | Time between one step coming on and the next. |
| Going dark, per step | 150 ms | |
| Go dark when the walker reaches the far sensor | on | Off: the far sensor does not end a walk, and the timer below always decides. |
| Wait after the far sensor | 5000 ms | |
| Go dark if nobody arrives within | 10 s | Counted from the last movement either sensor saw, so the sensor's own hold time (2 to 5 s) comes on top. Raise it if somebody in the house needs more than about 12 s for the stairs. |
| Fastest possible walk | 2000 ms | A far sensor that fires sooner than this cannot be the same person. |
| Ignore sensors after going dark | 3000 ms | After the stairs have gone dark, the sensors cannot light them again for this long; see [How it decides](#how-it-decides). Somebody who goes on moving gets the light back that much later. 0: never ignored, so somebody who moves again gets it back at once. |
| Swap the two sensors | off | |
| Latitude, longitude | 49.84, 24.03 | |
| Start after sunset | 0 min | When night starts. Negative: before sunset. |
| End after sunrise | 0 min | When night ends. Negative: before sunrise. |
| Use the sensor under the stairs | off | See [Under the stairs](#under-the-stairs). |
| Steps to light, from the top | 4 | |
| Go dark after no movement for | 10 s | |
| Christmas mode | off | See [Christmas mode](#christmas-mode). |
| Start at sunset | off | The hours begin at each day's sunset instead of *Every day from*. |
| Every day from, Until | 17:00, 23:59 | Local time. |
| Next look every | 20 s | |
| Brightness (Christmas) | 79 % | |
| Steps, LEDs per step | 14, 36 | Up to 32 steps and 1000 LEDs in all. A change restarts the controller. |
| LED strip | GPIO 16 | A change restarts the controller. See [Hardware](#hardware). |
| Sensor at the first step, at the last step, under the stairs | GPIO 19, 17, 21 | |
| Power supply | 10000 mA | Set it to what your supply delivers. See [Brightness and the power supply](#brightness-and-the-power-supply). |

The **Try it** buttons act as if a sensor had fired. They work by day as well. The one for the
sensor under the stairs is shown once that sensor is ticked.

Fade times, frame rate, the current per LED and the rest of the hardware are in
`include/config.h` and need a rebuild. The full list of settings with their ranges is one table in
`lib/stairs/src/stairs/settings.h`.

## Placing and tuning the sensors

The quick switch-off depends on one thing: **each sensor must see its own end of the stairs and
nothing else.** A motion sensor sees several metres in a wide cone. Pointed along the stairs it
sees a person at the other end, and the controller can no longer tell a direction.

- Aim each sensor **across** the first or last step, not up or down the stairs. A short tube or
  a strip of tape over part of the lens narrows the view.
- Turn the **hold-time** knob on the sensor to its minimum, and the sensitivity knob down as far
  as still works. The page shows how long each sensor last reported movement ("for 3.6 s").
  Most modules are blind for two or three seconds after that. A longer hold time also makes
  somebody who moves again in the dark wait longer for the light.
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
| The stairs light up again after you have left them | You were still moving in view of the far sensor when it woke up again, or for some seconds after the stairs had gone dark. | Narrow it so that it sees the last step and not the landing. |
| ...still sees movement: lights on from there | Somebody went on moving in front of that sensor after the stairs had gone dark. | Nothing. With nobody there, it is interference that lasts longer than *Ignore sensors after going dark*: see the next two lines. Right after a restart, it can also be a sensor with a hold time above 5 s. |
| Movement ignored: the stairs had just gone dark | A sensor fired within *Ignore sensors after going dark* of the stairs going dark. With nobody there, it is interference: the strip's current switching off disturbs the sensor's supply or its wire. | Power the sensors from a clean 5 V (or the controller's), with a capacitor at each sensor; run their wires apart from the strip's power wires; add a 10 kΩ pull-down at the controller. A supply that is too weak for the strip makes it worse. |
| The stairs light up again and again with nobody there | Interference that lasts longer than *Ignore sensors after going dark*. The sensor's dot on the page goes on and off with the lights. | The same as above; meanwhile, raise *Ignore sensors after going dark*. |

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
  person arriving. The steps then start to go dark from the entry end after *Wait after the far
  sensor*, behind the walker, who normally stays ahead of the dark; a slow walker can be caught
  by it.
- **A second person 5 to 8 seconds behind the first** may not be seen at all, because the entry
  sensor is still signalling the first person or resting after it. The dark that follows the
  first person can then catch the second on the last steps. A short hold time on the sensor
  narrows this gap; if it matters in your house, raise *Wait after the far sensor*.
- **Somebody who takes longer than the timer** for the stairs without reaching the far sensor
  sees the steps fade out. Raise *Go dark if nobody arrives within*.
- **Lingering in view of a sensor** after a walk starts a new one, which then runs into the timer.
- **Somebody who begins to move within 3 s of the stairs going dark** (*Ignore sensors after
  going dark*) is not believed at once. The light comes when they go on moving in view of the
  sensor, 9 s after the dark, or when the sensor fires again. Somebody who walks off
  sooner climbs in the dark. Set it to 0 if the sensors are wired cleanly.
- **Somebody who never stops moving at the end of a walk** has the steps go dark all the same,
  and gets the light back 9 s later; sooner with a shorter *Ignore sensors after going dark*.

## Security

- Changing anything needs a request header that only the Scalium page sends, and every request
  must be addressed to the controller by its number or by `scalium` / `scalium.local`. Together
  these keep a web page from somewhere else, opened on a phone in the same Wi-Fi, from
  reconfiguring or reflashing the controller behind your back.
- The WLED app cannot send that header, so its two settings (on/off and brightness) are also
  accepted without it from senders that are not a web page: browsers always name the site a
  request comes from, apps name none. A page from another site still cannot change them.
- There is no password for the page: anybody in your Wi-Fi can open it and change settings,
  so the Wi-Fi password is what keeps strangers out.
- The Wi-Fi password is stored in the chip's flash, not encrypted. It is never sent back over
  the network, never shown on the page and never printed to the serial port. Somebody with
  the board in their hands and a USB cable can read it out.
- Nothing is sent to the internet except the question for the time.

## The pieces

| | |
|---|---|
| `include/config.h` | Which end is the top, current per LED, fade times, names. |
| `lib/stairs/` | All the logic, in plain C++ with no hardware in it: `sensor` (signal clean-up), `walk` (which steps are lit), `sun` (sunrise and sunset), `effects`, `christmas`, `christmas_pictures` and `shows` (the looks), `renderer` (the picture), `settings`, `pins` (which pins may be chosen), `shape` (steps and LEDs), `engine` (all of it as one object: sensors in, pictures out). |
| `src/main.cpp` | The lights task: reads the pins a thousand times a second, sends 50 pictures a second. |
| `src/led_output.cpp` | The LED strip, driven by [FastLED](https://github.com/FastLED/FastLED). It sends the engine's pictures unchanged: brightness and the power limit are already in them. |
| `src/network.cpp`, `src/web.cpp`, `src/web_page.h` | Wi-Fi, the clock, the page and its API. A separate task on the other processor core, so a slow phone or a missing router never delays a step lighting up. |
| `src/serial_log.cpp` | The **What happened** story written to the USB serial port, for `python build.py --monitor`. |
| `src/wled_app.cpp` | The part of WLED's interface the WLED phone app uses; the message parsing and WebSocket frames it relies on are in `lib/stairs/src/stairs/wled_api.cpp`, with tests. |
| `src/storage.cpp` | What survives a power cut. |
| `src/boot_guard.cpp` | Going back to the previous firmware after repeated crashes. |
| `test/` | The tests, run by `python build.py --test`. |
| `simulator/` | The simulator: `sim.cpp` drives the engine the way `src/main.cpp` does, `index.html` is the page, `shows.cpp` and `redrawn.cpp` hold proposed looks; built by `python build.py --simulator`. See its [README](simulator/README.md). |
| `partitions.csv` | Flash layout, identical to the WLED build's. |
| `build.py`, `requirements.txt`, `platformio.ini` | The build, with every version pinned. |
| `extra_script.py` | Part of the build: takes the version from `../../version.txt` and makes the full flash image. |

The page talks to a small API that can be used from anywhere in the home network. The main
calls (`src/web.cpp` lists them all):

| | |
|---|---|
| `GET /api/status` | What the stairs are doing, sensors, sun times, the list of decisions. |
| `GET /api/settings` | All settings with their allowed ranges. |
| `POST /api/settings` | Change settings: `key=value` pairs, keys as in `settings.h`. |
| `POST /api/trigger` | `end=first`, `end=last` or `end=under`: act as if that sensor had fired. |
| `POST /api/look` | `show=next` or `show=previous`: another Christmas look, during the Christmas hours. |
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

Other pins, another power supply, or another number of steps or LEDs per step: on the page,
under **Wiring and power**. Steps of different lengths are supported by the logic (`Layout`
in `lib/stairs/src/stairs/renderer.h`); the page offers only steps of one length, and
`layoutOf()` in `lib/stairs/src/stairs/shape.cpp` builds the layout from the settings.

A new warm look is one more entry in `EffectId` before `ChristmasTree`, a name in `effectName()`,
a case in `warmColor()` and its weight in `lookWeight()` (`lib/stairs/src/stairs/effects.h`
and `effects.cpp`), and a higher upper limit for `effect` in `settings.h`. A new Christmas look
is an entry among the Christmas looks, at the place where it should have its turn, a name, and a
function in `shows.cpp` or `christmas_pictures.cpp` (same folder) with its case at the end of
that file; `picture.h` has what to draw it with. The build and the tests point out whichever of
these was forgotten, and check by themselves that the new look follows the rules above, never
flickers and stays within the power supply.
