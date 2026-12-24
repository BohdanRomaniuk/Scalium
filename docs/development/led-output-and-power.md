# LED output and power

Read this before changing `src/led_output.cpp`, `renderer.*`, `pins.*`, `shape.*`, the fade times,
the frame rate or the power limit, and when LEDs flicker, look too dim or change brightness. The
user's view is in [Brightness and the power
supply](../../src/Scalium/README.md#brightness-and-the-power-supply) and
[Hardware](../../src/Scalium/README.md#hardware). Logic is in `src/Scalium/lib/stairs/src/stairs/`,
hardware in `src/Scalium/src/`.

## FastLED only sends; the engine decides every colour

- Brightness 255, no colour correction, no temperature, no dithering: `led::begin()` switches all of
  it off.
- **Why it works:** the bytes the tests check are the bytes the strip gets. Anything FastLED changes
  comes after the power limit and the rounding, where no test sees it.
- **Guard:** none on the PC. `led_output.cpp` is not part of the tests; look at the strip.
- **Where:** `led_output.cpp`, 1.1.1 (`5c0aa2e`), when FastLED replaced NeoPixelBus.

## FastLED stays out of `lib/stairs`

- It does not build in the native test environment on Windows: MinGW fails inside its minimp3 and
  its RMT5 mock. One include in `lib/stairs` and no test runs there any more.
- `platformio.ini` lists it only under `env:esp32`, pinned to a commit. Colours in the library use
  the project's own `Color` (`color.h`).

## The RMT output is used; there is one untested fallback

- RMT is FastLED's standard output on this chip and what runs on the stairs.
- Should the strip ever flicker, `FastLED.setExclusiveDriver<fl::Bus::FLEX_IO, 0>()` before
  `addLeds` switches to the I2S output. It compiles, but was **never tried on a strip**. Look at the
  data line first (common ground, length).

## Every allowed LED pin is compiled in, and a new one restarts the controller

- FastLED takes the pin as a template argument, so it cannot come from a setting. `addLedsOn()` has
  one case for each pin of `STAIRS_LED_PINS`, the same list the page offers and the tests check.
- A strip cannot be moved to another pin while running, hence the restart. Sensors move at once.
- **Do not add** pins 0, 2, 1, 3, 6 to 11 or 12: `pins.h` has the reason for each. Pin 12 is the
  treacherous one: a sensor that sees somebody at power-up would keep the chip from starting.
- Pins 34 to 39 have no pull-down: a loose sensor wire there reads as anything.
- One pin of one board (GPIO 4) was found dead. That is a damaged board, not a reason to take GPIO 4
  off the list.
- **Guard:** `test_pins_the_board_needs_are_never_offered`,
  `test_read_only_pins_are_for_sensors_only`, `test_a_pin_cannot_do_two_jobs`. **Where:** `pins.h`,
  1.3.0 (`02c7aff`).

## Buffers for the longest strip, everything else set up once at start-up

- `picture` and `leds` are static and sized for `kMaxLeds`; the engine and FastLED are set up for
  the stored steps and LEDs. **Why it works:** nothing is resized while running, so a change just
  restarts the controller.
- 1000 LEDs is a limit of time, not only of memory: at 30 µs per LED a picture takes 30 ms, already
  more than the 20 ms between two pictures.
- Stored pins or shapes that cannot work go back to the defaults at start-up (`repairPins()`,
  `repairShape()`): the flash may have been written by other firmware.
- **Guard:** `test_too_many_leds_are_refused`,
  `test_too_many_stored_leds_go_back_to_the_default_staircase`,
  `test_unusable_stored_pins_go_back_to_the_defaults`. **Where:** `shape.*`, 1.6.0 (`4080783`).

## The lights task never waits for the network

- The lights run alone on core 1; Wi-Fi, the page and updates run in a task on core 0. They exchange
  small copies under a lock (`shared.h`). **Why it works:** a slow phone, a missing router or an
  upload cannot delay a step.
- So do not call anything in `network.cpp` or `web.cpp` from `loop()`, and hold the lock of `Shared`
  only for a copy. A watchdog restarts the controller if `loop()` hangs (`enableLoopWDT()`).

## 20 ms a picture, of which the strip takes 15

- 504 LEDs at 30 µs each are about 15 ms. `led::show()` waits for the previous picture, so what is
  left for drawing is about 4 ms. How the looks stay within that is in [looks.md](looks.md).
- After a hiccup a fade goes on from where it was (`kLongestFrameMs`) instead of jumping.
- Dark stairs get a black picture every 3 s (`kDarkRefreshEveryMs`), in case a glitch on the data
  line has left an LED on. Otherwise nothing is sent in the dark.
- **Guard:** `test_pictures_are_only_sent_when_needed`. No test measures time on the chip.

## The power limit: decide the brightness before the first step lights

- `sustainableShare()` works out what the supply can give with **every** step lit and holds that
  share from the start. `limitPower()` then only catches what goes over.
- **Why it works:** with `limitPower()` alone the first steps come on bright and dim as others join.
  The share is worked out once for each lit period, and 3 % is held back because moving looks draw a
  bit more at some moments than at others.
- **Tempting:** FastLED's `setMaxPowerInVoltsAndMilliamps`. It would dim a second time, after the
  in-between levels have been spread over neighbouring LEDs, and undo that.
- The current is an estimate, 55 mA for an LED at full white as in WLED, not a measurement.
- The limit protects only if `supplyMa` matches the supply. Its default is 10000 mA since 1.7.0,
  taken from the controller this was built for; a 3 A supply needs it lowered.
- **Guard:** `test_brightness_is_steady_during_a_walk`, `test_power_limit_always_holds`,
  `test_power_stays_within_the_supply_for_every_effect`,
  `test_the_power_supply_setting_moves_the_limit`.

## In-between levels are spread over neighbouring LEDs, not over time

- At low brightness 256 levels are too coarse. Each LED has a fixed rounding threshold
  (`roundingThreshold()`), so 19.5 becomes half the LEDs at 19 and half at 20.
- **Why it works:** the threshold belongs to the LED and never changes, so nothing flickers. That is
  also why FastLED's dithering, which works over time, stays off.
- Colours stay `float` until the last step; rounding earlier brings the coarse levels back.
- Values under 1 are all rounded alike (`toByte()`), or single LEDs would stay lit at the end of a
  fade.
- **Guard:** `test_brightness_scales_the_picture`.

## Fades: the level is squared, and the middle of the step leads

- `smoothstep`, then squared, because the eye is far more sensitive to changes at the dark end than
  at the bright end. A straight fade does not look even.
- The ends follow the middle (`kEndLag`), which makes a step open like a pool of light.
- Three fade-out paces: behind a walker (`kFadeOutMs`), together after a timeout, and for the steps
  over the space below (both `kTimeoutFadeMs`).
- **Guard:** `test_step_fades_in_from_the_middle_and_out_again`,
  `test_steps_fade_out_at_their_own_pace`.
