# Looks

Read this before adding or changing a look (`effects.*`, `christmas.cpp`, `christmas_pictures.cpp`,
`shows.cpp`, `picture.h`, `noise.*`, all in `src/Scalium/lib/stairs/src/stairs/`), and when judging
one. The list of looks is in [Looks](../../src/Scalium/README.md#looks) and [Christmas
mode](../../src/Scalium/README.md#christmas-mode); the steps for adding one are in [Changing the
staircase](../../src/Scalium/README.md#changing-the-staircase).

## The staircase is one picture

- A look for these stairs has a left and a right, a foot and a top: 14 rows of 36 LEDs.
- **What failed:** looks made for a string of lights. On stairs they give each step a single colour
  or a random cloud, and that looked wrong to the owner. So 1.8.0 (`984147f`) added pictures drawn
  over all the steps. The first twelve Christmas looks, from the Luminance tree, are still of the
  old kind.
- Places are in metres from the middle of the stairs (`placeOf()`), so circles come out round.
  Christmas pictures are drawn on 14 rows and stretched to the number of steps (`rowOf()`).
- **Guard:** `test_christmas_looks_fit_every_staircase` (1 to 32 steps, 1 to 100 LEDs). Whether it
  is a good picture no test can say; see "Judging a look" below.

## Everyday looks are warm, Christmas looks are free but never dark

- Warm has a meaning the tests can check: red >= green >= blue for every LED. The owner wants warm
  white and yellow first, slow and built on noise, so `lookWeight()` shows those twice as often as
  the redder ones.
- Christmas looks may have any colour. But people walk the stairs then too, so the brightest channel
  of every LED stays at 48 or more. A night sky is dark blue, not black.
- Looks brought over from the simulator had to give way: dark parts were made lighter and some
  movements slower (`neverDark()` in `christmas_pictures.cpp`).
- **Guard:** `test_every_warm_look_is_warm_and_in_range`, `test_every_effect_is_calm`,
  `test_christmas_looks_are_in_range_and_never_dark`, `test_looks_change_from_walk_to_walk`.

## Calm: no LED changes by more than 3 of 255 from one picture to the next

- A picture lasts 20 ms, so this limits speed and hard edges together: an edge that moves is a jump
  for the LED it passes. Make edges softer (`edge()`, `ramp()`) or movements slower.
- **Guard:** `test_every_effect_is_calm`. It looks at a few seconds of the clock only. For proposed
  looks `simulator/shows_check.cpp` looks at moments all over it, so develop a look there first.

## The effect clock starts again every 4096 s, and nobody may see it

- **Why it works:** a noise coordinate that moves by a multiple of 1/16 a second has gone a whole
  number of noise periods (`kNoisePeriod`, 256) after 4096 s, and a wave must make a whole number of
  turns in that time. Then the last picture equals the first.
- **Tempting:** a speed like 0.1 or 0.3 because it looks right. It jumps about once an hour, which
  nobody notices while trying the look.
- **Guard:** `test_effects_are_seamless_when_the_clock_restarts`. **Where:** `kEffectClockWrapS`,
  the rule at the top of `effects.cpp`.

## A step is drawn in one go

- `drawStep()` gives a look the whole step. What is the same for the step is worked out once,
  outside `row.paint()`; only the rest runs for each LED.
- **Why:** the strip leaves about 4 ms of every 20 ms for 504 LEDs. The larger pictures of 1.8.0
  need this to be drawn 50 times a second.
- `NoiseRow` keeps the last grid cell, because neighbouring LEDs mostly fall into the same one. Make
  one for each layer of noise: two layers sharing one would throw the cell away at every LED.
- Skip what cannot be seen, as `carpathians()` does with ridges behind the nearest one.
- The renderer draws steps in stretches of up to 40 LEDs (`Stretch::kLongest`). A look may remember
  things from one LED to the next, but must not depend on where a stretch begins.
- **Guard:** `test_a_whole_step_is_drawn_like_its_leds_one_by_one`,
  `test_long_steps_are_drawn_whole`. **Where:** `effects.h`, `noise.h`, `renderer.cpp`, 1.8.0.

## Quick curves instead of the maths library

- The ESP32 works out roots, sines and powers in software. The curves in `picture.h` (`root()`,
  `turn()`, `direction()`, `fade()`, `bell()`) are five to ten times as quick and at most one step
  of 255 off. Multiply by a constant `1.0f / x` instead of dividing for each LED.
- The small functions are `STAIRS_INLINE`: the firmware is compiled for size, which would turn them
  into calls, and they run for every LED.
- The simulator's `shows_kit.h` uses `std::sin` and the like. When a look moves to `lib/stairs`,
  replace them.
- **Guard:** none. The PC is fast enough for anything, no test measures drawing time, and neither
  does `/api/status`. Watch the movement on the stairs.

## The numbers of the warm looks are stored, those of the Christmas looks are not

- The `effect` setting holds the number, so a new warm look goes at the **end of the warm group**.
  Anywhere else, controllers would show another look after an update.
- The order of the Christmas looks in `EffectId` is the order they are shown in: every fifth one a
  picture, and no two alike one after the other. Put a new one where it should have its turn.
- **Guard:** the `static_assert` in `settings.cpp`, `test_every_effect_has_a_name`,
  `test_every_christmas_look_has_a_drawing`, `test_christmas_looks_come_in_turn`. No test notices a
  warm look put in the wrong place.

## A look never changes while a step is lit

- `Engine::chooseLook()` changes look, direction and pattern only when the stairs are dark. **Why:**
  a second walker would otherwise make the picture jump under the first.
- Christmas looks do change while lit, so they blend into each other over 3 s (`kChristmasBlendMs`),
  each at the brightness the supply allows it.
- When Christmas mode is switched off, the picture blends into the everyday look in the same way
  while it fades out. **Why:** up to 1.9.0 the Christmas look went only once the stairs were dark, so
  a walk that began during the fade kept it, and with *Always on* it stayed for good.
- **Guard:** `test_effect_rotation`, `test_one_look_blends_into_another`,
  `test_no_christmas_look_after_it_is_switched_off`.

## The buttons for the next and the previous Christmas look

- A look asked for comes in over 0.3 s (`kLookByHandMs`) instead of 3 s, because somebody is waiting
  to see it. Pressed again before it is all there, the picture goes on from the look that shows more,
  so it jumps by half the difference at most, never from one look straight to another.
- The look's time starts again, so the one chosen is not replaced a second later.
- Presses are added up (`Shared::christmasStep`), not kept as a flag: each one counts, however quickly
  they come. Outside the hours the page switches the buttons off, the API refuses, and the engine
  drops what still arrives, so no press waits for the evening.
- **Guard:** `test_christmas_looks_by_hand`, `test_christmas_look_by_hand_comes_in_quickly`,
  `test_christmas_look_by_hand_outside_the_hours`. The page and the API have none.
- **Where:** `Engine::advanceChristmas()`, `handleLook()` in `src/Scalium/src/web.cpp`, 1.9.0.

## Judging a look

- Colours are drive levels, not screen colours: a yellow on the LEDs is about 255, 150, 0.
- The looks were picked on a screen, in the simulator. Compare them there with each other, not with
  the real stairs.
- White on a WS2812B looks colder than on a screen. This is calculated, not measured. So highlights
  of evening looks carry little blue.
- So see a new look on the stairs too: its colours and its drawing time show only there. For the
  Christmas looks the page has *Previous look* and *Next look*.
