// The complete staircase, from sensor pins to LED colours, as the firmware runs it.

#include <unity.h>

#include <cstdio>
#include <cstring>
#include <vector>

#include "stairs/engine.h"

using namespace stairs;

namespace {

constexpr uint8_t kSteps = 14;
constexpr uint16_t kLedsPerStep = 36;
constexpr uint16_t kLeds = kSteps * kLedsPerStep;

const int64_t kNight = daysFromCivil(2026, 12, 8) * 86400 + 20 * 3600;  // 20:00 UTC in Lviv
const int64_t kDay = daysFromCivil(2026, 12, 8) * 86400 + 10 * 3600;    // 10:00 UTC

// The wait after the far sensor on a new controller.
const uint32_t kExitDelayMs = uint32_t(Settings().get(Setting::ExitDelayMs));

EngineConfig makeConfig() {
  EngineConfig config;
  config.layout = Layout::uniform(kSteps, kLedsPerStep);
  return config;
}

// The firmware's main loop on the workbench: one pass per millisecond, a picture every
// 20 ms, sensor pulses scheduled in advance.
class Rig {
 public:
  // The tests look at the colours of one look, Warm white, unless they say otherwise; the
  // look changing from walk to walk has its own test.
  explicit Rig(int64_t utcAtStart = kNight) : engine_(makeConfig()), utcAtStart_(utcAtStart), rgb_(kLeds * 3, 0) {
    settings.set(Setting::RotateEffects, 0);
    apply();
  }

  bool clockSet = true;
  Settings settings;

  void apply() { engine_.applySettings(settings); }

  void pulse(End end, uint32_t atMs, uint32_t lengthMs = 3000) {
    pulses_.push_back({end, atMs, atMs + lengthMs});
  }
  void test(End end) { (end == End::First ? testFirst_ : testLast_) = true; }

  void runUntil(uint32_t untilMs) {
    while (nowMs_ < untilMs) step();
  }

  // Set the controller's clock, as a time signal from the internet would.
  void setClock(int64_t utc) { utcAtStart_ = utc - nowMs_ / 1000; }

  uint32_t now() const { return nowMs_; }
  EngineState state() const { return engine_.state(nowMs_); }
  const std::vector<uint8_t>& rgb() const { return rgb_; }
  int picturesSent() const { return sent_; }
  float highestCurrentMa() const { return highestMa_; }

  // Average red level of a step in the picture last sent, 0..255.
  float glow(uint8_t step) const {
    uint32_t sum = 0;
    for (uint16_t i = 0; i < kLedsPerStep; ++i) sum += rgb_[(step * kLedsPerStep + i) * 3];
    return float(sum) / kLedsPerStep;
  }
  bool allDark() const {
    for (uint8_t value : rgb_) {
      if (value != 0) return false;
    }
    return true;
  }
  int glowingSteps() const {
    int count = 0;
    for (uint8_t s = 0; s < kSteps; ++s) count += glow(s) > 0.0f ? 1 : 0;
    return count;
  }

 private:
  struct Pulse {
    End end;
    uint32_t fromMs, toMs;
  };

  void step() {
    EngineInput input;
    input.nowMs = nowMs_;
    for (const Pulse& p : pulses_) {
      if (nowMs_ >= p.fromMs && nowMs_ < p.toMs) (p.end == End::First ? input.pinFirst : input.pinLast) = true;
    }
    input.testFirst = testFirst_;
    input.testLast = testLast_;
    testFirst_ = testLast_ = false;
    input.clockSet = clockSet;
    input.utcNow = utcAtStart_ + nowMs_ / 1000;
    engine_.update(input);

    if (engine_.frameDue(nowMs_) && engine_.draw(nowMs_, nowMs_ / 1000.0, rgb_.data())) {
      ++sent_;
      const float ma = engine_.state(nowMs_).currentMa;
      highestMa_ = ma > highestMa_ ? ma : highestMa_;
    }
    ++nowMs_;
  }

  Engine engine_;
  int64_t utcAtStart_;
  uint32_t nowMs_ = 0;
  std::vector<uint8_t> rgb_;
  std::vector<Pulse> pulses_;
  bool testFirst_ = false, testLast_ = false;
  int sent_ = 0;
  float highestMa_ = 0.0f;
};

// ---------------------------------------------------------------- night and day

void test_walk_at_night_lights_the_strip() {
  Rig rig(kNight);
  rig.pulse(End::First, 1000);
  rig.pulse(End::Last, 8000);

  rig.runUntil(900);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(rig.state().reason));
  TEST_ASSERT_TRUE(rig.state().armed);

  // 100 ms after the sensor fires the first step is already glowing.
  rig.runUntil(1140);
  TEST_ASSERT_TRUE(rig.glow(0) > 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(6));

  rig.runUntil(4000);
  for (uint8_t s = 0; s < kSteps; ++s) TEST_ASSERT_FLOAT_WITHIN(1.0f, 30.6f, rig.glow(s));  // 255 at 12 %
  TEST_ASSERT_EQUAL(int(Phase::Active), int(rig.state().phase));
  TEST_ASSERT_EQUAL(0x3FFF, rig.state().litMask);

  // Far sensor at 8.04 s, switch-off 3 s later, last step told to go off 13 x 0.22 s after
  // that and faded out 0.7 s later.
  const uint32_t offMs = 8040 + kExitDelayMs;
  rig.runUntil(offMs - 140);
  for (uint8_t s = 0; s < kSteps; ++s) TEST_ASSERT_TRUE(rig.glow(s) > 29.0f);
  rig.runUntil(offMs + 1460);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(0));
  TEST_ASSERT_TRUE(rig.glow(13) > 29.0f);
  rig.runUntil(offMs + 13 * 220 + 700 + 200);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_FALSE(rig.state().glowing);
  TEST_ASSERT_EQUAL(int(Phase::Idle), int(rig.state().phase));
  TEST_ASSERT_EQUAL_UINT32(1, rig.state().walks);
}

void test_nothing_lights_by_day() {
  Rig rig(kDay);
  rig.pulse(End::First, 1000);
  rig.pulse(End::Last, 8000);
  rig.runUntil(20000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::Day), int(rig.state().reason));
  TEST_ASSERT_FALSE(rig.state().armed);
  TEST_ASSERT_EQUAL_UINT32(0, rig.state().walks);
  // The sensors are still read and reported, so the web page can show them working.
  TEST_ASSERT_EQUAL_UINT32(1, rig.state().sensor[0].triggers);
  TEST_ASSERT_EQUAL_UINT32(1, rig.state().sensor[1].triggers);
}

void test_test_button_works_by_day() {
  Rig rig(kDay);
  rig.runUntil(1000);
  rig.test(End::Last);
  rig.runUntil(3500);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  TEST_ASSERT_EQUAL(-1, rig.state().direction);
  rig.test(End::First);  // the "walker" arrives
  rig.runUntil(5000);
  TEST_ASSERT_EQUAL(int(Phase::ExitDelay), int(rig.state().phase));
  rig.runUntil(11000);
  TEST_ASSERT_TRUE(rig.allDark());
}

void test_sunset_arms_the_stairs() {
  // 14:10 UTC on 8 December: 13 minutes before sunset in Lviv.
  Rig rig(daysFromCivil(2026, 12, 8) * 86400 + 14 * 3600 + 10 * 60);
  rig.pulse(End::First, 1000, 2000);
  rig.runUntil(20000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::Day), int(rig.state().reason));

  // With "night starts 30 minutes before sunset" the same moment is night.
  rig.settings.set(Setting::SunsetShiftMin, -30);
  rig.apply();
  rig.pulse(End::First, 21000, 2000);
  rig.runUntil(23000);
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(rig.state().reason));
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
}

void test_night_begins_at_sunset_to_the_second() {
  const SunDay day = sunTimes(2026, 12, 8, 49.84, 24.03);
  Rig rig(day.sunsetUtc - 3);
  rig.runUntil(2900);
  TEST_ASSERT_EQUAL(int(ArmReason::Day), int(rig.state().reason));
  rig.runUntil(3100);  // the clock is looked at once a second
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(rig.state().reason));
  TEST_ASSERT_TRUE(rig.state().sun.previousIsSunset);
  TEST_ASSERT_EQUAL_INT64(day.sunsetUtc, rig.state().sun.previousUtc);
  TEST_ASSERT_FALSE(rig.state().sun.nextIsSunset);
}

void test_follows_a_clock_that_is_moved() {
  Rig rig(kNight);
  rig.runUntil(1500);
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(rig.state().reason));
  rig.setClock(kDay);
  rig.runUntil(2600);
  TEST_ASSERT_EQUAL(int(ArmReason::Day), int(rig.state().reason));
  rig.setClock(kNight - 86400 * 400);  // more than a year back
  rig.runUntil(3700);
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(rig.state().reason));
  rig.setClock(kDay + 86400 * 30);
  rig.runUntil(4800);
  TEST_ASSERT_EQUAL(int(ArmReason::Day), int(rig.state().reason));
}

// The controller keeps the sun's timetable between checks instead of working it out
// every second. Over a whole year, minute by minute, that must never disagree with
// working it out afresh; in Lviv and far north, where the sun may not rise or set at all.
void neverDisagreesWithTheSun(double latitude, double longitude, int32_t sunsetShiftMin, int32_t sunriseShiftMin) {
  Engine engine(makeConfig());
  Settings settings;
  settings.set(Setting::LatitudeE4, int32_t(latitude * 10000));
  settings.set(Setting::LongitudeE4, int32_t(longitude * 10000));
  settings.set(Setting::SunsetShiftMin, sunsetShiftMin);
  settings.set(Setting::SunriseShiftMin, sunriseShiftMin);
  engine.applySettings(settings);

  const int64_t start = daysFromCivil(2026, 12, 9) * 86400;
  int changes = 0;
  bool wasDown = false;
  for (int minute = 0; minute < 366 * 24 * 60; ++minute) {
    EngineInput input;
    input.nowMs = uint32_t(minute) * 1000u;
    input.clockSet = true;
    input.utcNow = start + int64_t(minute) * 60;
    engine.update(input);
    const bool down = sunState(input.utcNow, settings.latitude(), settings.longitude(),
                               sunsetShiftMin * 60, sunriseShiftMin * 60).down;
    if (down != engine.state(input.nowMs).armed) {
      char message[64];
      snprintf(message, sizeof(message), "minute %d at latitude %.2f", minute, latitude);
      TEST_FAIL_MESSAGE(message);
    }
    if (minute > 0 && down != wasDown) ++changes;
    wasDown = down;
  }
  // Sanity: in Lviv the sun rises and sets every day of the year.
  if (latitude < 60.0) TEST_ASSERT_EQUAL(2 * 366, changes);
}

void test_kept_timetable_never_disagrees_with_the_sun() {
  neverDisagreesWithTheSun(49.84, 24.03, 0, 0);       // Lviv
  neverDisagreesWithTheSun(49.84, 24.03, -45, 30);    // Lviv with shifted night
  neverDisagreesWithTheSun(69.65, 18.96, 0, 0);       // far north: polar night and midnight sun
  neverDisagreesWithTheSun(-33.87, 151.21, 20, -20);  // southern hemisphere, far east
}

// Without internet the clock is never set. Movement is ignored for the first 20 s (the
// clock may still arrive), after that the stairs work at any hour.
void test_without_a_clock() {
  Rig rig;
  rig.clockSet = false;
  rig.pulse(End::First, 5000, 2000);
  rig.runUntil(19000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::WaitingForClock), int(rig.state().reason));

  rig.pulse(End::First, 25000, 2000);
  rig.runUntil(27000);
  TEST_ASSERT_EQUAL(int(ArmReason::NoClock), int(rig.state().reason));
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
}

// ---------------------------------------------------------------- the list of decisions

void test_decisions_are_listed_newest_first() {
  Rig rig(kNight);
  rig.pulse(End::First, 1000, 3600);
  rig.pulse(End::Last, 8000, 3000);
  rig.runUntil(20000);
  const EngineState state = rig.state();
  TEST_ASSERT_EQUAL(3, state.eventCount);
  TEST_ASSERT_EQUAL(int(WalkEventType::GoingDark), int(state.events[0].type));
  TEST_ASSERT_EQUAL(int(WalkEventType::Arrived), int(state.events[1].type));
  TEST_ASSERT_EQUAL(int(End::Last), int(state.events[1].end));
  TEST_ASSERT_EQUAL(0, state.events[1].count);
  TEST_ASSERT_EQUAL(int(WalkEventType::Started), int(state.events[2].type));
  TEST_ASSERT_EQUAL(int(End::First), int(state.events[2].end));
  // Times: a sensor is believed once it has been high for 40 ms; then the 3 s wait.
  TEST_ASSERT_UINT64_WITHIN(1, 1040, state.events[2].atMs);
  TEST_ASSERT_UINT64_WITHIN(1, 8040, state.events[1].atMs);
  TEST_ASSERT_UINT64_WITHIN(1, 8040 + kExitDelayMs, state.events[0].atMs);
  TEST_ASSERT_UINT64_WITHIN(2, 20000, state.uptimeMs);
  TEST_ASSERT_UINT32_WITHIN(10, 3600, state.sensor[0].lastPulseMs);
  TEST_ASSERT_UINT32_WITHIN(10, 3000, state.sensor[1].lastPulseMs);
}

// By day the sensors fire all the time. That must not push last night out of the list.
void test_daytime_movement_takes_one_line() {
  Rig rig(kNight);
  rig.pulse(End::First, 1000, 2000);
  rig.pulse(End::Last, 8000, 2000);
  rig.runUntil(20000);
  rig.setClock(kDay);
  for (uint32_t t = 21000; t < 221000; t += 4000) rig.pulse(t % 8000 == 0 ? End::First : End::Last, t, 2000);
  rig.runUntil(225000);
  const EngineState state = rig.state();
  TEST_ASSERT_EQUAL(4, state.eventCount);
  TEST_ASSERT_EQUAL(int(WalkEventType::Ignored), int(state.events[0].type));
  TEST_ASSERT_EQUAL(50, state.events[0].count);
  TEST_ASSERT_UINT64_WITHIN(1, 217040, state.events[0].atMs);  // time of the latest one
  TEST_ASSERT_EQUAL(int(WalkEventType::GoingDark), int(state.events[1].type));
  TEST_ASSERT_EQUAL(int(WalkEventType::Started), int(state.events[3].type));
}

void test_only_the_latest_decisions_are_kept() {
  Rig rig(kNight);
  for (uint32_t walk = 0; walk < 12; ++walk) {
    rig.pulse(End::First, 1000 + walk * 20000, 2000);
    rig.pulse(End::Last, 8000 + walk * 20000, 2000);
  }
  rig.runUntil(12 * 20000);
  const EngineState state = rig.state();  // 36 decisions were taken
  TEST_ASSERT_EQUAL(kMaxEventRecords, state.eventCount);
  TEST_ASSERT_EQUAL(int(WalkEventType::GoingDark), int(state.events[0].type));
  TEST_ASSERT_UINT64_WITHIN(1, 11 * 20000 + 8040 + kExitDelayMs, state.events[0].atMs);
  for (uint8_t i = 1; i < state.eventCount; ++i) {
    TEST_ASSERT_TRUE(state.events[i].atMs < state.events[i - 1].atMs);
  }
}

// ---------------------------------------------------------------- modes

void test_modes() {
  Rig rig(kDay);

  rig.settings.set(Setting::Mode, int32_t(Mode::Motion));
  rig.apply();
  rig.pulse(End::First, 1000, 2000);
  rig.runUntil(3000);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  TEST_ASSERT_EQUAL(int(ArmReason::AnyTime), int(rig.state().reason));

  // Off in the middle of a walk: everything fades out and stays out.
  rig.settings.set(Setting::Mode, int32_t(Mode::Off));
  rig.apply();
  rig.runUntil(4000);
  TEST_ASSERT_TRUE(rig.allDark());
  rig.pulse(End::Last, 5000, 2000);
  rig.test(End::First);
  rig.runUntil(8000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::SwitchedOff), int(rig.state().reason));

  rig.settings.set(Setting::Mode, int32_t(Mode::On));
  rig.apply();
  rig.runUntil(9000);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  TEST_ASSERT_EQUAL(0x3FFF, rig.state().litMask);
  rig.runUntil(60000);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());  // and it stays on

  rig.settings.set(Setting::Mode, int32_t(Mode::Auto));
  rig.apply();
  rig.runUntil(61000);
  TEST_ASSERT_TRUE(rig.allDark());
}

void test_swapped_sensors() {
  Rig rig;
  rig.settings.set(Setting::SwapSensors, 1);
  rig.apply();
  rig.pulse(End::First, 1000);  // the pin wired for the first step ...
  rig.runUntil(1200);
  TEST_ASSERT_TRUE(rig.glow(13) > 0.0f);  // ... now belongs to the last step
  TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(0));
  TEST_ASSERT_EQUAL(-1, rig.state().direction);
}

void test_effect_rotation() {
  Rig rig;
  TEST_ASSERT_EQUAL(1, Settings().get(Setting::RotateEffects));  // on for a new controller
  rig.settings.set(Setting::RotateEffects, 1);
  rig.apply();
  uint8_t previous = uint8_t(rig.state().effect);

  uint32_t t = 1000;
  for (int walk = 1; walk <= 12; ++walk) {
    rig.pulse(End::First, t, 1500);
    rig.pulse(End::Last, t + 6000, 1500);
    rig.runUntil(t + 3000);
    const uint8_t during = uint8_t(rig.state().effect);
    TEST_ASSERT_NOT_EQUAL(previous, during);  // another look on every walk
    rig.runUntil(t + 13500);
    TEST_ASSERT_TRUE(rig.allDark());
    TEST_ASSERT_EQUAL(during, uint8_t(rig.state().effect));  // never changes while lit
    previous = during;
    t += 14000;
  }

  // Rotation off: back to the chosen effect.
  rig.settings.set(Setting::RotateEffects, 0);
  rig.settings.set(Setting::Effect, int32_t(EffectId::Embers));
  rig.apply();
  TEST_ASSERT_EQUAL(int(EffectId::Embers), int(rig.state().effect));
}

// ---------------------------------------------------------------- the picture stream

void test_pictures_are_only_sent_when_needed() {
  Rig rig;
  rig.runUntil(30000);
  // Dark and idle: the first black picture, then one every 3 s as a safeguard.
  TEST_ASSERT_INT_WITHIN(1, 10, rig.picturesSent());

  const int before = rig.picturesSent();
  rig.pulse(End::First, 30000, 2000);
  rig.pulse(End::Last, 36000, 2000);
  // Lit from 30.04 s until the last step has faded out after the switch-off, at 50
  // pictures a second.
  const uint32_t darkMs = 36040 + kExitDelayMs + 13 * 220 + 700;
  rig.runUntil(darkMs + 1000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_INT_WITHIN(15, int(darkMs - 30040) / 20, rig.picturesSent() - before);
}

void test_power_stays_within_the_supply_for_every_effect() {
  printf("\n  full brightness asked for, 3000 mA supply:\n");
  for (uint8_t e = 0; e < kEffectCount; ++e) {
    Rig rig;
    rig.settings.set(Setting::Effect, e);
    rig.settings.set(Setting::Brightness, 100);
    rig.settings.set(Setting::Mode, int32_t(Mode::On));
    rig.apply();
    rig.runUntil(60000);
    printf("  %-12s shown at %4.1f %%, highest draw %4.0f mA\n", effectName(EffectId(e)),
           rig.state().brightnessShown * 100.0f, rig.highestCurrentMa());
    TEST_ASSERT_TRUE_MESSAGE(rig.highestCurrentMa() <= 3000.0f, effectName(EffectId(e)));
    // ... and not dimmed more than needed: the supply is used.
    TEST_ASSERT_TRUE_MESSAGE(rig.highestCurrentMa() > 2800.0f, effectName(EffectId(e)));
    TEST_ASSERT_TRUE(rig.state().powerLimited);
  }
  // At the default brightness nothing needs dimming.
  Rig rig;
  rig.settings.set(Setting::Mode, int32_t(Mode::On));
  rig.apply();
  rig.runUntil(3000);
  TEST_ASSERT_FALSE(rig.state().powerLimited);
  TEST_ASSERT_TRUE(rig.highestCurrentMa() < 3000.0f);
}

// With more brightness asked for than the supply can give to 14 steps, the steps must not
// come on bright and then dim as the others join them: the brightness is settled before
// the first step lights.
void test_brightness_is_steady_during_a_walk() {
  for (uint8_t e = 0; e < kEffectCount; ++e) {
    Rig rig;
    rig.settings.set(Setting::Effect, e);
    rig.settings.set(Setting::Brightness, 100);
    rig.apply();
    rig.pulse(End::First, 1000);
    rig.runUntil(1500);  // step 0 is fully lit, 4 more are on their way
    const float alone = rig.state().brightnessShown;
    TEST_ASSERT_TRUE(rig.glow(0) > 10.0f);
    TEST_ASSERT_TRUE(alone < 0.25f);  // far below the 100 % asked for
    float lowest = alone, highest = alone;
    for (uint32_t t = 1520; t < 6000; t += 20) {
      rig.runUntil(t);
      const float shown = rig.state().brightnessShown;
      lowest = shown < lowest ? shown : lowest;
      highest = shown > highest ? shown : highest;
    }
    TEST_ASSERT_EQUAL_FLOAT_MESSAGE(lowest, highest, effectName(EffectId(e)));
    TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  }

  // The plain look does not move, so there the LEDs themselves can be compared: the
  // first step is as bright alone as it is with all fourteen lit.
  Rig rig;
  rig.settings.set(Setting::Brightness, 100);
  rig.apply();
  rig.pulse(End::First, 1000);
  rig.runUntil(1500);
  const float alone = rig.glow(0);
  rig.runUntil(6000);
  TEST_ASSERT_FLOAT_WITHIN(0.6f, alone, rig.glow(0));
  TEST_ASSERT_TRUE(rig.state().powerLimited);

  // Moving the brightness slider while the stairs are lit takes effect at once.
  rig.settings.set(Setting::Brightness, 5);
  rig.apply();
  rig.runUntil(6100);
  TEST_ASSERT_FLOAT_WITHIN(0.6f, 255.0f * 0.05f, rig.glow(0));
  TEST_ASSERT_FALSE(rig.state().powerLimited);
  TEST_ASSERT_EQUAL_FLOAT(0.05f, rig.state().brightnessShown);
}

// The point of the whole thing. A person takes half a second per step. The step under
// their feet must be lit from a third of a second after the sensor sees them; from 0.7 s
// on, the two steps ahead must be lit as well; and when the lights go out they must go
// out behind the walker, never under their feet.
void walkerIsNeverInTheDark(End from) {
  Rig rig;
  const uint32_t enterMs = 2000, perStepMs = 500;
  const uint32_t exitMs = enterMs + kSteps * perStepMs;
  // The entry sensor sees the walker as they step on, the far sensor as they reach the
  // second-to-last step.
  rig.pulse(from, enterMs, 2500);
  rig.pulse(opposite(from), enterMs + (kSteps - 2) * perStepMs, 2500);

  // "Lit" means more than half of full brightness (30.6 at the default 12 %).
  for (uint32_t t = enterMs + 340; t < exitMs; t += 20) {
    rig.runUntil(t);
    const int position = int((t - enterMs) / perStepMs);  // 0 = first step they tread on
    const int lookAhead = t >= enterMs + 700 ? 2 : 0;
    for (int ahead = 0; ahead <= lookAhead && position + ahead < kSteps; ++ahead) {
      const int index = from == End::First ? position + ahead : kSteps - 1 - (position + ahead);
      char message[64];
      snprintf(message, sizeof(message), "t=%u ms, step %d", unsigned(t), index);
      TEST_ASSERT_TRUE_MESSAGE(rig.glow(uint8_t(index)) > 15.0f, message);
    }
  }

  // Afterwards: dark within 7 s of leaving, and the far end goes dark last.
  bool farEndLastToGo = true;
  const uint8_t entryStep = from == End::First ? 0 : kSteps - 1;
  const uint8_t exitStep = from == End::First ? kSteps - 1 : 0;
  for (uint32_t t = exitMs; t < exitMs + 7000; t += 20) {
    rig.runUntil(t);
    if (rig.glow(entryStep) > rig.glow(exitStep) + 0.5f) farEndLastToGo = false;
  }
  TEST_ASSERT_TRUE(farEndLastToGo);
  TEST_ASSERT_TRUE(rig.allDark());
}

void test_walker_going_up_is_never_in_the_dark() { walkerIsNeverInTheDark(End::First); }
void test_walker_going_down_is_never_in_the_dark() { walkerIsNeverInTheDark(End::Last); }

// A film strip of one walk, printed for a human to look at (run the tests with -v).
void test_print_a_walk() {
  Rig rig;
  rig.pulse(End::First, 500, 2500);
  rig.pulse(End::Last, 6500, 2500);
  printf("\n   time  first step ........ last step   state\n");
  for (uint32_t t = 0; t <= 14000; t += 250) {
    rig.runUntil(t);
    char row[kSteps + 1];
    for (uint8_t s = 0; s < kSteps; ++s) {
      const float g = rig.glow(s) / 30.6f;
      row[s] = g <= 0.0f ? '.' : g < 0.33f ? '-' : g < 0.9f ? '+' : '#';
    }
    row[kSteps] = '\0';
    static const char* names[] = {"idle", "someone on the stairs", "arrived, waiting", "going dark"};
    printf("%6.2fs  [%s]            %s\n", t / 1000.0, row, names[int(rig.state().phase)]);
  }
  TEST_ASSERT_TRUE(rig.allDark());
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_walk_at_night_lights_the_strip);
  RUN_TEST(test_nothing_lights_by_day);
  RUN_TEST(test_test_button_works_by_day);
  RUN_TEST(test_sunset_arms_the_stairs);
  RUN_TEST(test_night_begins_at_sunset_to_the_second);
  RUN_TEST(test_follows_a_clock_that_is_moved);
  RUN_TEST(test_kept_timetable_never_disagrees_with_the_sun);
  RUN_TEST(test_without_a_clock);
  RUN_TEST(test_decisions_are_listed_newest_first);
  RUN_TEST(test_daytime_movement_takes_one_line);
  RUN_TEST(test_only_the_latest_decisions_are_kept);
  RUN_TEST(test_modes);
  RUN_TEST(test_swapped_sensors);
  RUN_TEST(test_effect_rotation);
  RUN_TEST(test_pictures_are_only_sent_when_needed);
  RUN_TEST(test_power_stays_within_the_supply_for_every_effect);
  RUN_TEST(test_brightness_is_steady_during_a_walk);
  RUN_TEST(test_walker_going_up_is_never_in_the_dark);
  RUN_TEST(test_walker_going_down_is_never_in_the_dark);
  RUN_TEST(test_print_a_walk);
  return UNITY_END();
}
