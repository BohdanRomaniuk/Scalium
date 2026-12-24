# Sensors and walks

Read this before changing `sensor.*`, `walk.*` or the sensor side of `engine.cpp`, and when the
stairs light by themselves, stay dark or react late. What the stairs do in each case is in [How it
decides](../../src/Scalium/README.md#how-it-decides); this file says why. Code paths are relative to
`src/Scalium/lib/stairs/src/stairs/`.

## What a motion sensor reports

- It fires once and holds its output high for as long as it sees movement **plus its hold time**,
  then is blind for about 2.5 s. Whoever keeps moving makes one long signal, not many, and cannot
  fire the sensor again.
- Hold time on the stairs this was built for, measured: usually 3.9 to 4.3 s, but single signals as
  short as 2.2 to 3.2 s occur beside them.
- Interference that sets a sensor off several times in a row also makes one long signal. So the
  length of a signal alone never proves a person.

## What the interference looked like (measured, 14 December 2026, version 1.6.0)

The stairs lit by themselves again and again: the first sensor fired right after the strip had gone
dark, the walk timed out, the strip went dark, and it fired again. At 97 % brightness, about 9.8 A
by the engine's own estimate:

- False signals began 0.2 to 0.9 s after the dark. Counted from the dark, single ones ended at 4.3,
  5.6 and 7.6 s, and one whose beginning was missed at about 6.9 s.
- Blips of up to 400 ms while steps were coming on; drop-outs under 150 ms while the strip was lit.

The cause is taken to be the strip's changing current disturbing the sensor's wire or supply. That
is the best explanation, **not proven**. The cure is in the wiring; the firmware only keeps it from
lighting the stairs.

## Sensors cannot start a walk just after the stairs went dark (`darkLockMs`)

- **Why it works:** the false signals begin within a second of the dark, so 3 s covers them. It
  breaks the circle of dark, false signal, light, dark.
- The time counts from the moment the last fade has ended (`Renderer::dark()`), not from the moment
  the walk ended. Triggers while steps are still going dark light the stairs as before.
- *Try it* still works, and the movement is listed as `AfterDark`, so interference can be told from
  a sensor that saw nothing.
- **Guard:** `test_sensors_rest_right_after_going_dark`,
  `test_a_test_trigger_works_right_after_going_dark`, `test_no_rest_after_dark_when_switched_off`.
  The other engine tests run with `darkLockMs` 0.
- **Where:** `Engine::justWentDark()`, 1.7.0 (`1d71a71`).

## Two filter lengths: 100 ms while the strip can disturb the wire, 20 ms while it is dark and still

- **Why it works:** dark, still LEDs draw no changing current, so there is nothing to filter but
  glitches, and that is just when somebody waits for the first light. Up to 1.6.0 it was 40 ms
  always: too short for the interference, longer than needed in the dark.
- **Tempting:** a longer `kSensorOnMs` against the 400 ms blips. While 1.7.0 was made, more than 100
  ms lit the step under a walker's feet too late for the engine tests. Do not count on them to show
  it now: their walks start from dark stairs, where `kSensorQuietOnMs` applies, and with 150 ms all
  of them still pass (tried with 1.8.2). A longer `kSensorOnMs` would delay the light for somebody
  who steps on while the steps are going dark.
- A low must last 150 ms (`offMs`), which bridges the drop-outs seen while the strip is lit.
- **Guard:** `test_sensor_believes_sooner_when_quiet`, `test_sensor_ignores_spikes_and_dropouts`.
- **Where:** `kSensorOnMs`, `kSensorQuietOnMs` in `sensor.h`, `quiet` in `Engine::update()`, 1.7.0.

## "Still moving" counts only what lasts a hold time beyond the guard

A signal lights dark stairs without firing anew once it has gone on for `holdMs()` +
`kStillMovingMs` **after the guard has ended**: with the defaults 3 + 5 + 1 = 9 s after the dark.

- **Why it works:** whatever interference does while the sensors are ignored, its signal is over one
  hold time after the guard ends. A signal that lasts longer was set off after the guard. No earlier
  moment is safe. The extra second covers hold times that differ from one signal to the next.
- **What failed:** 1.8.1 (`cc6b8fc`) compared the length of the *whole* signal with the hold time
  plus 1.5 s, about 4 s in all. Interference that fires a sensor several times makes a longer signal
  than that, and the false lighting was back.
- **Simulated** with the signals measured here, false lights in 3000 tries: 1.8.1 1612 to 2044; a
  first fix that trusted the shortest measured signal 254, when interference came late; 1.8.2 none.
  1.7.0 has none either, but never lights for somebody who keeps moving. That simulation is not in
  the repository.
- **Accepted on purpose:** whoever keeps moving waits the 9 s (a shorter `darkLockMs` shortens it),
  and interference that begins after the guard still lights the stairs.
- **Guard:** `test_interference_after_dark_is_not_somebody_moving`,
  `test_false_alarms_recorded_on_the_stairs` (the recorded signals),
  `test_moving_again_after_dark_lights_the_stairs`, `test_never_standing_still_at_the_far_end`.
- **Where:** `Engine::stillMoving()`, `kStillMovingMs` in `engine.h`, 1.8.2 (`09e8681`).

## The hold time is never taken to be under 5 s

- **Why it works:** the two mistakes do not cost the same. Too long, somebody waits a little more;
  too short, interference passes for a person. Interference also cuts signals short, so a measured
  short one proves nothing.
- **What failed:** 1.8.1 went down to 2.5 s, also until eight signals had been measured, and one
  blip or cut-short signal lowered the value again.
- Longer hold times are measured: the shortest of the last eight signals, leaving out those under
  `kShortestHoldMs` and one that began before start-up. Right after a restart, a hold time above 5 s
  is not known yet and interference can light the stairs once.
- **Guard:** `test_sensor_finds_out_its_hold_time`, `test_a_long_hold_time_is_mistaken_only_once`.
- **Where:** `kUsualHoldMs`, `MotionSensor::holdMs()`, 1.8.2.

## The first light comes within a tenth of a second

- Three things together, all 1.7.0: the 20 ms filter, the first picture drawn at once instead of at
  the next 20 ms tick (`Engine::frameDue()`), and a fade-in of 0.15 s instead of 0.4 s
  (`kFadeInMs`).
- The rest of the delay is the sensor itself, up to a second. Only aiming it helps.
- **Guard:** `test_first_light_follows_the_sensor_at_once`,
  `test_walker_going_up_is_never_in_the_dark`, `test_walker_going_down_is_never_in_the_dark`.

## When the sensors do not add up, wait for quiet instead of guessing

- The far sensor ends a walk only if it can be the same person: not sooner than `minTravMs`, and
  once for every entry (at most `kMaxOccupants`). Anything else sets `twoWay_`: all lit until both
  sensors have been quiet for `idleTimeoutS`.
- **Why it works:** a wrong guess here only leaves the light on too long, never a person in the
  dark. Once both ends are in use, arrivals are no longer counted, because the count means nothing
  then.
- On the bench both sensors fired within 0 to 1.4 s of each other for one movement (measured). The
  `BothEnds` rule is for that; it is not a fault.
- The end of the Christmas hours at night uses the same wait (`holdUntilQuiet()`), but only when the
  clock ends them. **What failed:** up to 1.9.0 unticking Christmas mode waited too. Every movement
  starts the 10 s again, so with somebody by the stairs they stayed lit as if nothing had been
  saved. Whoever changes a setting sees the stairs and waits for the dark, so now they fade out at
  once (`Engine::leaveChristmas()`, 1.9.1).
- **Guard:** `test_story_of_two_sensors_that_see_the_same_thing`, `test_walker_turns_back`,
  `test_two_people_walking_towards_each_other`,
  `test_christmas_ends_without_leaving_anyone_in_the_dark`,
  `test_christmas_switched_off_by_hand_goes_dark_at_once`.

## A signal that is there at start-up, or never ends, is not a person

- Sensors are high while they warm up, so the level at start-up is a starting point, not a trigger.
  After three minutes without a break (`stuckMs`) a sensor counts as faulty until it goes quiet, so
  it cannot hold the light for ever.
- **Guard:** `test_sensor_high_at_power_up_is_not_a_trigger`,
  `test_stuck_entry_sensor_cannot_hold_the_lights`,
  `test_a_signal_that_never_ends_is_not_somebody_moving`.

## When the stairs light by themselves

Look at **What happened** on the page or the USB log before changing code. `AfterDark` lines are the
guard at work. "Still sees movement" with nobody there is interference that outlasts it. The
simulator cannot show any of this: its sensors are clean. Put a recorded signal into an engine test
instead, as `test_false_alarms_recorded_on_the_stairs` does.
