// The complete staircase, from sensor pins to LED colours, as the firmware runs it.

#include <unity.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "stairs/engine.h"

using namespace stairs;

namespace {

constexpr uint8_t kSteps = 14;
constexpr uint16_t kLedsPerStep = 36;
constexpr uint16_t kLeds = kSteps * kLedsPerStep;

const int64_t kNight = daysFromCivil(2026, 12, 8) * 86400 + 20 * 3600;  // 20:00 UTC, 22:00 in Lviv
const int64_t kDay = daysFromCivil(2026, 12, 8) * 86400 + 10 * 3600;    // 10:00 UTC, 12:00 in Lviv

// Local time in Lviv in December, UTC+2, as minutes after midnight. (On the controller the
// time zone rule in config.h works this out, summer time included.)
int16_t lvivMinute(int64_t utc) { return int16_t(((utc / 60 + 120) % 1440 + 1440) % 1440); }

// The wait after the far sensor in these tests (see Rig).
constexpr uint32_t kExitDelayMs = 3000;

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
  // The expected colours, currents and times below were worked out for these settings,
  // whatever a new controller starts with.
  explicit Rig(int64_t utcAtStart = kNight) : engine_(makeConfig()), utcAtStart_(utcAtStart), rgb_(kLeds * 3, 0) {
    settings.set(Setting::RotateEffects, 0);
    settings.set(Setting::Effect, int32_t(EffectId::WarmWhite));
    settings.set(Setting::Brightness, 12);
    settings.set(Setting::Warmth, 50);
    settings.set(Setting::OffStepMs, 220);
    settings.set(Setting::ExitDelayMs, int32_t(kExitDelayMs));
    settings.set(Setting::SupplyMa, 3000);
    settings.set(Setting::ChristmasStart, 960);
    settings.set(Setting::ChristmasBright, 25);
    settings.set(Setting::DarkLockMs, 0);  // tested on its own
    apply();
  }

  bool clockSet = true;
  Settings settings;

  void apply() { engine_.applySettings(settings); }

  void pulse(End end, uint32_t atMs, uint32_t lengthMs = 3000) {
    pulses_.push_back({end == End::First ? SensorId::First : SensorId::Last, atMs, atMs + lengthMs});
  }
  void pulseUnder(uint32_t atMs, uint32_t lengthMs) { pulses_.push_back({SensorId::Under, atMs, atMs + lengthMs}); }
  void test(End end) { (end == End::First ? testFirst_ : testLast_) = true; }
  void testUnder() { testUnder_ = true; }
  // The buttons for the next Christmas look (1) and the one before (-1).
  void stepLook(int32_t by) { christmasStep_ += by; }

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
  // The largest change of any LED's colour from one picture sent to the next.
  int largestJump() const { return largestJump_; }
  void startWatching() {
    highestMa_ = 0.0f;
    largestJump_ = 0;
  }

  // Average level of a step in the picture last sent, 0..255, counting the strongest of
  // each LED's three colours (red, for the warm looks).
  float glow(uint8_t step) const {
    uint32_t sum = 0;
    for (uint16_t i = 0; i < kLedsPerStep; ++i) {
      const uint8_t* led = &rgb_[(step * kLedsPerStep + i) * 3];
      sum += std::max(led[0], std::max(led[1], led[2]));
    }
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
    SensorId sensor;
    uint32_t fromMs, toMs;
  };

  void step() {
    EngineInput input;
    input.nowMs = nowMs_;
    for (const Pulse& p : pulses_) {
      if (nowMs_ < p.fromMs || nowMs_ >= p.toMs) continue;
      if (p.sensor == SensorId::First) input.pinFirst = true;
      if (p.sensor == SensorId::Last) input.pinLast = true;
      if (p.sensor == SensorId::Under) input.pinUnder = true;
    }
    input.testFirst = testFirst_;
    input.testLast = testLast_;
    input.testUnder = testUnder_;
    testFirst_ = testLast_ = testUnder_ = false;
    input.christmasStep = christmasStep_;
    christmasStep_ = 0;
    input.clockSet = clockSet;
    input.utcNow = utcAtStart_ + nowMs_ / 1000;
    input.localMinute = clockSet ? lvivMinute(input.utcNow) : -1;
    engine_.update(input);

    if (engine_.frameDue(nowMs_) && engine_.draw(nowMs_, nowMs_ / 1000.0, rgb_.data())) {
      ++sent_;
      const float ma = engine_.state(nowMs_).currentMa;
      highestMa_ = ma > highestMa_ ? ma : highestMa_;
      for (size_t i = 0; i < rgb_.size(); ++i) {
        const int jump = rgb_[i] > previous_[i] ? rgb_[i] - previous_[i] : previous_[i] - rgb_[i];
        largestJump_ = jump > largestJump_ ? jump : largestJump_;
      }
      previous_ = rgb_;
    }
    ++nowMs_;
  }

  Engine engine_;
  int64_t utcAtStart_;
  uint32_t nowMs_ = 0;
  std::vector<uint8_t> rgb_;
  std::vector<uint8_t> previous_ = std::vector<uint8_t>(kLeds * 3, 0);
  std::vector<Pulse> pulses_;
  bool testFirst_ = false, testLast_ = false, testUnder_ = false;
  int32_t christmasStep_ = 0;
  int sent_ = 0;
  float highestMa_ = 0.0f;
  int largestJump_ = 0;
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
  rig.runUntil(1100 + kSensorOnMs);
  TEST_ASSERT_TRUE(rig.glow(0) > 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(6));

  rig.runUntil(4000);
  for (uint8_t s = 0; s < kSteps; ++s) TEST_ASSERT_FLOAT_WITHIN(1.0f, 30.6f, rig.glow(s));  // 255 at 12 %
  TEST_ASSERT_EQUAL(int(Phase::Active), int(rig.state().phase));
  TEST_ASSERT_EQUAL(0x3FFF, rig.state().litMask);

  // Far sensor believed at 8 s + kSensorOnMs, switch-off 3 s later, last step told to go
  // off 13 x 0.22 s after that and faded out 0.7 s later.
  const uint32_t offMs = 8000 + kSensorOnMs + kExitDelayMs;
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
  // Times: a sensor is believed once it has been high for kSensorQuietOnMs while the
  // stairs are dark, kSensorOnMs while they are lit; then the wait.
  TEST_ASSERT_UINT64_WITHIN(1, 1000 + kSensorQuietOnMs, state.events[2].atMs);
  TEST_ASSERT_UINT64_WITHIN(1, 8000 + kSensorOnMs, state.events[1].atMs);
  TEST_ASSERT_UINT64_WITHIN(1, 8000 + kSensorOnMs + kExitDelayMs, state.events[0].atMs);
  TEST_ASSERT_UINT64_WITHIN(2, 20000, state.uptimeMs);
  TEST_ASSERT_UINT32_WITHIN(10, 3600, state.sensor[0].lastPulseMs);
  TEST_ASSERT_UINT32_WITHIN(10, 3000, state.sensor[1].lastPulseMs);
}

// A walk from the first step to the last; returns when the stairs have gone dark again.
uint32_t walkUpAndGoDark(Rig& rig) {
  rig.pulse(End::First, 1000, 3000);
  rig.pulse(End::Last, 8000, 2000);
  rig.runUntil(14000);
  TEST_ASSERT_FALSE(rig.allDark());
  while (!rig.allDark() && rig.now() < 20000) rig.runUntil(rig.now() + 1);
  TEST_ASSERT_TRUE(rig.allDark());
  return rig.now();
}

// The strip's current switching off can make a sensor wire report movement: right after
// going dark the stairs do not light up again on their own.
void test_sensors_rest_right_after_going_dark() {
  Rig rig;
  rig.settings.set(Setting::DarkLockMs, 3000);
  rig.apply();
  const uint32_t darkMs = walkUpAndGoDark(rig);

  rig.pulse(End::First, darkMs + 500, 3000);  // a false trigger
  rig.runUntil(darkMs + 2500);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(WalkEventType::AfterDark), int(rig.state().events[0].type));
  TEST_ASSERT_EQUAL(1, rig.state().events[0].count);
  TEST_ASSERT_EQUAL(1u, rig.state().walks);

  // Once the moment has passed, movement lights the stairs as always.
  rig.pulse(End::Last, darkMs + 4000, 3000);
  rig.runUntil(darkMs + 4500);
  TEST_ASSERT_TRUE(rig.glow(13) > 0.0f);
  TEST_ASSERT_EQUAL(2u, rig.state().walks);
}

void test_a_test_trigger_works_right_after_going_dark() {
  Rig rig;
  rig.settings.set(Setting::DarkLockMs, 3000);
  rig.apply();
  const uint32_t darkMs = walkUpAndGoDark(rig);
  rig.runUntil(darkMs + 500);
  rig.test(End::First);
  rig.runUntil(darkMs + 700);
  TEST_ASSERT_TRUE(rig.glow(0) > 0.0f);
}

void test_no_rest_after_dark_when_switched_off() {
  Rig rig;  // DarkLockMs 0
  const uint32_t darkMs = walkUpAndGoDark(rig);
  rig.pulse(End::First, darkMs + 200, 3000);
  rig.runUntil(darkMs + 200 + kSensorOnMs + 100);
  TEST_ASSERT_TRUE(rig.glow(0) > 0.0f);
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
  TEST_ASSERT_UINT64_WITHIN(1, 217000 + kSensorQuietOnMs, state.events[0].atMs);  // time of the latest one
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
  TEST_ASSERT_UINT64_WITHIN(1, 11 * 20000 + 8000 + kSensorOnMs + kExitDelayMs, state.events[0].atMs);
  for (uint8_t i = 1; i < state.eventCount; ++i) {
    TEST_ASSERT_TRUE(state.events[i].atMs < state.events[i - 1].atMs);
  }
}

// ---------------------------------------------------------------- somebody who goes on moving

// A sensor's output goes high with the first movement and low a while (its hold time) after
// the last one. So whoever keeps moving makes a single pulse, as long as they move and the
// hold time together, and the sensor does not fire a second time.

// How long the sensors are ignored after the stairs went dark, in the tests that ask for it.
constexpr uint32_t kLockMs = 3000;

// This long after the stairs went dark, a sensor that goes on reporting movement lights them.
constexpr uint32_t kGoesOnMs = kLockMs + kUsualHoldMs + kStillMovingMs;

Rig& withDarkLock(Rig& rig) {
  rig.settings.set(Setting::DarkLockMs, kLockMs);
  rig.apply();
  return rig;
}

// Runs until the stairs are dark; returns when that was. (The LEDs look it a little sooner: a
// fade ends with levels too low to show.)
uint32_t untilDark(Rig& rig) {
  const uint32_t limitMs = rig.now() + 60000;
  while (rig.state().glowing && rig.now() < limitMs) rig.runUntil(rig.now() + 1);
  TEST_ASSERT_FALSE(rig.state().glowing);
  return rig.now();
}

// Somebody stays where they are until the stairs have gone dark, and then moves right in
// front of the sensor. It fires too soon after the dark to count, and only this once.
void test_moving_again_after_dark_lights_the_stairs() {
  for (End end : {End::First, End::Last}) {
    for (uint32_t lateMs : {0, 800, 2600}) {
      Rig rig;
      withDarkLock(rig);
      walkUpAndGoDark(rig);
      const uint32_t darkMs = untilDark(rig);
      const uint32_t movesMs = darkMs + lateMs;
      rig.pulse(end, movesMs, 12000);  // they move for 10 s
      rig.runUntil(darkMs + kGoesOnMs - 20);
      TEST_ASSERT_TRUE(rig.allDark());
      TEST_ASSERT_EQUAL(int(WalkEventType::AfterDark), int(rig.state().events[0].type));

      rig.runUntil(darkMs + kGoesOnMs + 100);
      TEST_ASSERT_TRUE(rig.glow(end == End::First ? 0 : kSteps - 1) > 0.0f);
      TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(end == End::First ? kSteps - 1 : 0));
      TEST_ASSERT_EQUAL(int(WalkEventType::StillMoving), int(rig.state().events[0].type));
      TEST_ASSERT_EQUAL(int(end), int(rig.state().events[0].end));

      // The light stays for as long as they move, and 10 s more.
      rig.runUntil(movesMs + 12000 + 9900);
      TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
      TEST_ASSERT_UINT32_WITHIN(200, movesMs + 12000 + 10000 + 2500, untilDark(rig));
      TEST_ASSERT_EQUAL(2u, rig.state().walks);
    }
  }
}

// Somebody walks up and never stands still at the last step. The walk ends as every walk
// does, but its sensor stays high all the time: it cannot fire, however long they are there.
void test_never_standing_still_at_the_far_end() {
  for (uint32_t lockMs : {uint32_t(0), kLockMs}) {
    Rig rig;
    rig.settings.set(Setting::DarkLockMs, int32_t(lockMs));
    rig.apply();
    rig.pulse(End::First, 1000, 3000);
    rig.pulse(End::Last, 8000, 40000);
    rig.runUntil(13000);
    const uint32_t lightMs = untilDark(rig) + lockMs + kUsualHoldMs + kStillMovingMs;
    rig.runUntil(lightMs - 20);
    TEST_ASSERT_TRUE(rig.allDark());
    rig.runUntil(lightMs + 100);
    TEST_ASSERT_TRUE(rig.glow(kSteps - 1) > 0.0f);
    rig.runUntil(47000);
    TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
    TEST_ASSERT_EQUAL(2u, rig.state().walks);
  }
}

// The strip going dark can set a sensor off, once or several times in a row. That makes one
// pulse, and it ends a hold time after the last time (0.4 s later here: hold times differ a
// little). However often it happens while the sensors are ignored, the stairs stay dark, after
// the first walk since a restart as well as after the next one.
void test_interference_after_dark_is_not_somebody_moving() {
  for (uint32_t holdMs : {uint32_t(2000), uint32_t(3000), kUsualHoldMs}) {
    for (uint32_t firstMs = 0; firstMs <= 2800; firstMs += 1400) {
      for (uint32_t lastMs = firstMs; lastMs <= 2800; lastMs += 1400) {
        Rig rig;
        withDarkLock(rig);
        for (uint32_t walks = 1; walks <= 2; ++walks) {
          rig.test(End::First);  // the first sensor itself has not reported anything yet
          rig.pulse(End::Last, rig.now() + 7000, holdMs);
          rig.runUntil(rig.now() + 8000);
          const uint32_t darkMs = untilDark(rig);
          rig.pulse(End::First, darkMs + firstMs, lastMs - firstMs + holdMs + 400);
          rig.runUntil(darkMs + lastMs + holdMs + 1000);
          TEST_ASSERT_TRUE(rig.allDark());
          TEST_ASSERT_EQUAL(walks, rig.state().walks);
        }
      }
    }
  }
}

// False alarms of the first sensor on the stairs, recorded on 14 December 2026: when its
// signal began and ended, counted from the dark. It usually holds its signal for about 4 s,
// but one as short as 2.9 s was measured that evening too.
void test_false_alarms_recorded_on_the_stairs() {
  const struct {
    uint32_t beginMs, endMs;
  } recorded[] = {{400, 4300}, {900, 5600}, {700, 7600}};
  Rig rig;
  withDarkLock(rig);
  for (const auto& alarm : recorded) {
    rig.pulse(End::First, rig.now() + 1000, 2930);
    rig.pulse(End::Last, rig.now() + 8000, 4360);
    rig.runUntil(rig.now() + 9000);
    const uint32_t darkMs = untilDark(rig);
    rig.pulse(End::First, darkMs + alarm.beginMs, alarm.endMs - alarm.beginMs);
    rig.runUntil(darkMs + alarm.endMs + 1000);
    TEST_ASSERT_TRUE(rig.allDark());
  }
  TEST_ASSERT_EQUAL(3u, rig.state().walks);
}

// A hold time longer than usual is not known right after a restart. Then interference can pass
// for somebody, but only once: that pulse is measured as well.
void test_a_long_hold_time_is_mistaken_only_once() {
  Rig rig;
  withDarkLock(rig);
  int times = 0;
  for (int i = 0; i < 4; ++i) {
    rig.test(End::First);
    rig.runUntil(rig.now() + 1000);
    const uint32_t falseMs = untilDark(rig) + 500;
    const uint32_t walks = rig.state().walks;
    rig.pulse(End::First, falseMs, 12000);
    rig.runUntil(falseMs + 12000 + 1000);
    if (rig.state().walks != walks) ++times;
  }
  TEST_ASSERT_EQUAL(1, times);
}

// A sensor with its hold time turned far up is still high from the walk when the stairs have
// long gone dark. That is nobody either.
void test_a_long_hold_time_is_not_somebody_moving() {
  Rig rig(kDay);
  for (uint32_t i = 0; i < 8; ++i) rig.pulse(End::Last, 1000 + i * 22000, 20000);
  rig.runUntil(180000);
  rig.setClock(kNight);
  rig.pulse(End::First, 181000, 3000);
  rig.pulse(End::Last, 188000, 21000);
  rig.runUntil(193000);
  untilDark(rig);
  rig.runUntil(212000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(1u, rig.state().walks);
}

// By day it lights nothing and is listed once. Whoever is still moving when the sun has set
// gets light then.
void test_going_on_moving_by_day() {
  Rig rig(kDay);
  rig.pulse(End::First, 1000, 30000);
  rig.runUntil(20000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(1, rig.state().eventCount);
  TEST_ASSERT_EQUAL(1, rig.state().events[0].count);
  rig.setClock(kNight);
  rig.runUntil(20200);
  TEST_ASSERT_TRUE(rig.glow(0) > 0.0f);

  // Nor does it join in when the other end is tried out by day.
  Rig tried(kDay);
  tried.pulse(End::First, 1000, 30000);
  tried.runUntil(20000);
  tried.test(End::Last);
  tried.runUntil(20200);
  TEST_ASSERT_TRUE(tried.glow(kSteps - 1) > 0.0f);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, tried.glow(0));
}

// A sensor that is high from the start (they warm up like that) or for minutes on end (it is
// broken) has nobody in front of it.
void test_a_signal_that_never_ends_is_not_somebody_moving() {
  Rig start;
  start.pulse(End::First, 0, 40000);
  start.runUntil(41000);
  TEST_ASSERT_TRUE(start.allDark());

  Rig broken;
  broken.pulse(End::First, 1000, 300000);
  broken.runUntil(182000);
  untilDark(broken);
  broken.runUntil(broken.now() + 20000);
  TEST_ASSERT_TRUE(broken.allDark());
  TEST_ASSERT_EQUAL(1u, broken.state().walks);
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
  TEST_ASSERT_EQUAL(0, Settings().get(Setting::RotateEffects));  // off for a new controller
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

// ---------------------------------------------------------------- under the stairs

Rig& withUnderSensor(Rig& rig) {
  rig.settings.set(Setting::UnderSensor, 1);
  rig.apply();
  return rig;
}

// Somebody walks under the stairs: the four top steps light up, nothing else, and go dark
// slowly, all together, 10 s after the sensor there last saw movement.
void test_under_stairs_lights_the_top_steps() {
  Rig rig(kNight);
  withUnderSensor(rig);
  rig.pulseUnder(1000, 2000);
  rig.runUntil(1600);
  for (uint8_t s = 0; s < kSteps; ++s) {
    if (s >= kSteps - 4) {
      TEST_ASSERT_TRUE(rig.glow(s) > 29.0f);  // the last steps are the top ones
    } else {
      TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(s));
    }
  }
  TEST_ASSERT_TRUE(rig.state().underLit);
  TEST_ASSERT_EQUAL_UINT32(0, rig.state().walks);  // not a walk

  // The sensor is quiet from 3.15 s on.
  rig.runUntil(13000);
  TEST_ASSERT_TRUE(rig.glow(13) > 29.0f);
  rig.runUntil(14000);
  TEST_ASSERT_FALSE(rig.state().underLit);
  TEST_ASSERT_TRUE(rig.glow(13) > 0.0f);  // fading out over 2.5 s, not 0.7 s
  rig.runUntil(16000);
  TEST_ASSERT_TRUE(rig.allDark());

  const EngineState state = rig.state();
  TEST_ASSERT_EQUAL(2, state.eventCount);
  TEST_ASSERT_EQUAL(int(WalkEventType::UnderDark), int(state.events[0].type));
  TEST_ASSERT_EQUAL(int(WalkEventType::UnderLit), int(state.events[1].type));
  TEST_ASSERT_UINT64_WITHIN(1, 1000 + kSensorQuietOnMs, state.events[1].atMs);
  TEST_ASSERT_UINT64_WITHIN(2, 13150, state.events[0].atMs);
}

// A new controller has the third sensor switched off: whatever is on its pin is ignored.
void test_under_stairs_sensor_is_off_until_switched_on() {
  Rig rig(kNight);
  rig.pulseUnder(1000, 2000);
  rig.runUntil(5000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(0, rig.state().eventCount);
  TEST_ASSERT_FALSE(rig.state().underEnabled);
}

// Somebody who moves again under the stairs just after they went dark gets the light back,
// as in front of the other two sensors.
void test_under_stairs_moving_again_after_dark() {
  Rig rig(kNight);
  withUnderSensor(withDarkLock(rig));
  rig.pulseUnder(1000, 2000);
  rig.runUntil(14000);
  const uint32_t darkMs = untilDark(rig);
  const uint32_t movesMs = darkMs + 800;
  rig.pulseUnder(movesMs, 12000);
  rig.runUntil(darkMs + kGoesOnMs - 20);
  TEST_ASSERT_TRUE(rig.allDark());
  rig.runUntil(darkMs + kGoesOnMs + 100);
  TEST_ASSERT_EQUAL(4, rig.glowingSteps());
  TEST_ASSERT_EQUAL(int(WalkEventType::UnderLit), int(rig.state().events[0].type));
  rig.runUntil(movesMs + 12000 + 9900);
  TEST_ASSERT_EQUAL(4, rig.glowingSteps());

  // By day it lights nothing, however long somebody moves there, and is listed once.
  Rig day(kDay);
  withUnderSensor(day);
  day.pulseUnder(1000, 20000);
  day.runUntil(15000);
  TEST_ASSERT_TRUE(day.allDark());
  TEST_ASSERT_EQUAL(1, day.state().events[0].count);
}

// It keeps the hours of the stairs: by day it rests, unless the test button is pressed.
void test_under_stairs_rests_by_day() {
  Rig rig(kDay);
  withUnderSensor(rig);
  rig.pulseUnder(1000, 2000);
  rig.runUntil(5000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_EQUAL(int(WalkEventType::Ignored), int(rig.state().events[0].type));
  rig.testUnder();
  rig.runUntil(6000);
  TEST_ASSERT_EQUAL(4, rig.glowingSteps());

  // "Day and night" makes it work by day as well.
  Rig any(kDay);
  any.settings.set(Setting::Mode, int32_t(Mode::Motion));
  withUnderSensor(any);
  any.pulseUnder(1000, 2000);
  any.runUntil(2000);
  TEST_ASSERT_EQUAL(4, any.glowingSteps());
}

// Somebody under the stairs while somebody else walks them: the walk goes dark behind the
// walker as usual, except for the steps over the space below, which wait for it to be quiet.
void test_under_stairs_and_a_walk_together() {
  Rig rig(kNight);
  rig.settings.set(Setting::UnderSteps, 6);
  withUnderSensor(rig);
  rig.pulseUnder(1000, 8000);
  rig.pulse(End::First, 3000, 2000);
  rig.pulse(End::Last, 7000, 2000);
  rig.runUntil(4500);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  rig.runUntil(17000);  // the walk has gone dark (from 10 s on), the space below has not
  TEST_ASSERT_EQUAL(6, rig.glowingSteps());
  for (uint8_t s = kSteps - 6; s < kSteps; ++s) TEST_ASSERT_TRUE(rig.glow(s) > 29.0f);
  rig.runUntil(19150 + 2600);  // quiet below since 9.15 s
  TEST_ASSERT_TRUE(rig.allDark());
}

// ---------------------------------------------------------------- Christmas

Rig& withChristmas(Rig& rig, int32_t fromMinute, int32_t untilMinute) {
  rig.settings.set(Setting::Christmas, 1);
  rig.settings.set(Setting::ChristmasStart, fromMinute);
  rig.settings.set(Setting::ChristmasEnd, untilMinute);
  rig.apply();
  return rig;
}

void test_christmas_hours() {
  TEST_ASSERT_TRUE(withinHours(17 * 60, 16 * 60, 23 * 60));
  TEST_ASSERT_FALSE(withinHours(15 * 60 + 59, 16 * 60, 23 * 60));
  TEST_ASSERT_FALSE(withinHours(23 * 60, 16 * 60, 23 * 60));     // up to the end, not including it
  TEST_ASSERT_TRUE(withinHours(23 * 60 + 30, 22 * 60, 2 * 60));  // over midnight
  TEST_ASSERT_TRUE(withinHours(1 * 60, 22 * 60, 2 * 60));
  TEST_ASSERT_FALSE(withinHours(3 * 60, 22 * 60, 2 * 60));
  TEST_ASSERT_TRUE(withinHours(5 * 60, 8 * 60, 8 * 60));         // the same two times: all day
}

// Within the hours every step is lit and walking makes no difference.
void test_christmas_lights_every_step_and_ignores_walkers() {
  Rig rig(kNight);  // 22:00 in Lviv
  withChristmas(rig, 21 * 60, 23 * 60);
  rig.pulse(End::First, 2000, 2000);
  rig.pulse(End::Last, 6000, 2000);
  rig.runUntil(1000);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  TEST_ASSERT_TRUE(rig.state().christmas);
  TEST_ASSERT_EQUAL(int(ArmReason::Christmas), int(rig.state().reason));
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook), int(rig.state().effect));
  rig.runUntil(15000);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  TEST_ASSERT_EQUAL_UINT32(0, rig.state().walks);
  TEST_ASSERT_EQUAL(1, rig.state().eventCount);
  TEST_ASSERT_EQUAL(int(WalkEventType::ChristmasBegan), int(rig.state().events[0].type));

  // Outside the hours (and with the hours set by day, at noon) the same stairs.
  Rig before(kNight);
  withChristmas(before, 22 * 60 + 30, 23 * 60);
  before.runUntil(3000);
  TEST_ASSERT_TRUE(before.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(before.state().reason));
  Rig noon(kDay);
  withChristmas(noon, 11 * 60, 13 * 60);
  noon.runUntil(1000);
  TEST_ASSERT_EQUAL(kSteps, noon.glowingSteps());
}

// The looks follow one another, each blending into the next without a jump.
void test_christmas_looks_change_in_turn() {
  Rig rig(kNight);
  rig.settings.set(Setting::ChristmasEveryS, 5);
  withChristmas(rig, 21 * 60, 23 * 60);
  rig.runUntil(1000);
  rig.startWatching();  // after the fade-in
  EffectId look = rig.state().effect;
  for (uint8_t i = 1; i <= kChristmasLookCount; ++i) {
    rig.runUntil(i * 5000 - 100);
    TEST_ASSERT_EQUAL(int(look), int(rig.state().effect));
    rig.runUntil(i * 5000 + 100);
    look = nextChristmasLook(look);
    TEST_ASSERT_EQUAL_MESSAGE(int(look), int(rig.state().effect), effectName(look));
  }
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook), int(look));  // all of them, and round again
  TEST_ASSERT_TRUE(rig.largestJump() <= 3);
}

// The buttons on the page: the next look, or the one before, at once and for its full time.
void test_christmas_looks_by_hand() {
  Rig rig(kNight);  // a look every 20 s
  withChristmas(rig, 21 * 60, 23 * 60);
  const auto press = [&](int32_t by) {
    rig.stepLook(by);
    rig.runUntil(rig.now() + 1);
    return int(rig.state().effect);
  };
  rig.runUntil(5000);
  TEST_ASSERT_EQUAL(int(EffectId::ChristmasTree), int(rig.state().effect));
  TEST_ASSERT_EQUAL(int(EffectId::TurningGradient), press(1));
  rig.runUntil(9000);
  TEST_ASSERT_EQUAL(int(EffectId::ChristmasTree), press(-1));
  TEST_ASSERT_EQUAL(int(EffectId::Fireflies), press(-1));  // before the first one: the last
  TEST_ASSERT_EQUAL(int(EffectId::BlendWave), press(3));   // pressed three times in a moment

  // The next one comes when this one has had its 20 s, not when the first would have.
  const uint32_t pressedAt = rig.now() - 1;
  rig.runUntil(pressedAt + 20000);
  TEST_ASSERT_EQUAL(int(EffectId::BlendWave), int(rig.state().effect));
  rig.runUntil(pressedAt + 20001);
  TEST_ASSERT_EQUAL(int(EffectId::UkrainianFlag), int(rig.state().effect));

  // All round in a hurry, as bright as the supply allows, and never more than that.
  rig.settings.set(Setting::ChristmasBright, 100);
  rig.apply();
  rig.startWatching();
  for (uint8_t i = 0; i < kChristmasLookCount; ++i) {
    press(1);
    rig.runUntil(rig.now() + 150);
    TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  }
  TEST_ASSERT_EQUAL(int(EffectId::UkrainianFlag), int(rig.state().effect));
  TEST_ASSERT_TRUE(rig.highestCurrentMa() <= 3000.0f);
  TEST_ASSERT_EQUAL(1, rig.state().eventCount);  // the list of decisions stays as it was
}

// A look asked for is there within a third of a second, without a flash, also when the button is
// pressed again before it is.
void test_christmas_look_by_hand_comes_in_quickly() {
  const auto stairs = [](Rig& rig) -> Rig& {
    rig.settings.set(Setting::ChristmasBright, 10);  // well within the supply
    return withChristmas(rig, 21 * 60, 23 * 60);
  };
  Rig early(kNight), late(kNight);
  stairs(early).runUntil(5000);
  early.stepLook(1);
  stairs(late).runUntil(10000);
  late.stepLook(1);
  early.runUntil(10100);
  late.runUntil(10100);
  TEST_ASSERT_TRUE(early.rgb() != late.rgb());  // still coming in
  early.runUntil(10340);
  late.runUntil(10340);
  TEST_ASSERT_TRUE(early.rgb() == late.rgb());  // the same look, all there

  // From the red wall behind the Christmas tree to the turning gradient and at once on to the
  // next: a third of 25 levels at most from one picture to the next, never all of them.
  Rig twice(kNight);
  stairs(twice).runUntil(10000);
  twice.startWatching();
  twice.stepLook(1);
  twice.runUntil(10080);
  twice.stepLook(1);
  twice.runUntil(11000);
  TEST_ASSERT_EQUAL(int(EffectId::BlendWave), int(twice.state().effect));
  TEST_ASSERT_TRUE(twice.largestJump() <= 8);
}

// Outside the hours the buttons do nothing, not even later, when the hours begin.
void test_christmas_look_by_hand_outside_the_hours() {
  Rig rig(kNight);  // 22:00 in Lviv
  withChristmas(rig, 22 * 60 + 30, 23 * 60);
  rig.runUntil(1000);
  rig.stepLook(2);
  rig.runUntil(3000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_FALSE(isChristmasLook(rig.state().effect));
  withChristmas(rig, 21 * 60, 23 * 60);
  rig.runUntil(4000);
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook), int(rig.state().effect));
}

// At the end of the hours somebody may be on the stairs. At night the steps stay lit until
// nobody has moved for 10 s, showing the last look, and then fade out together.
void test_christmas_ends_without_leaving_anyone_in_the_dark() {
  Rig rig(daysFromCivil(2026, 12, 8) * 86400 + 20 * 3600 + 59 * 60 + 50);  // 22:59:50 in Lviv
  withChristmas(rig, 21 * 60, 23 * 60);
  rig.pulse(End::First, 12000, 2000);
  rig.runUntil(9900);
  TEST_ASSERT_TRUE(rig.state().christmas);
  rig.runUntil(11000);
  TEST_ASSERT_FALSE(rig.state().christmas);
  TEST_ASSERT_EQUAL(int(ArmReason::Night), int(rig.state().reason));
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  TEST_ASSERT_TRUE(isChristmasLook(rig.state().effect));
  rig.runUntil(24000);  // movement until 14.15 s
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  rig.runUntil(24150 + 2600);
  TEST_ASSERT_TRUE(rig.allDark());

  const EngineState state = rig.state();
  TEST_ASSERT_EQUAL(int(WalkEventType::TimedOut), int(state.events[0].type));
  TEST_ASSERT_EQUAL(int(WalkEventType::Noted), int(state.events[1].type));
  TEST_ASSERT_EQUAL(int(WalkEventType::ChristmasEnded), int(state.events[2].type));
  TEST_ASSERT_UINT64_WITHIN(1, 10000, state.events[2].atMs);

  // The next walk has a warm look again.
  rig.pulse(End::First, 30000, 2000);
  rig.runUntil(31000);
  TEST_ASSERT_FALSE(isChristmasLook(rig.state().effect));
}

// Christmas mode unticked on the page within the hours: whoever did it is waiting to see the
// stairs go dark. They fade out at once, also while somebody moves in front of a sensor.
void test_christmas_switched_off_by_hand_goes_dark_at_once() {
  Rig rig(kNight);  // 22:00 in Lviv
  withChristmas(rig, 21 * 60, 23 * 60);
  rig.pulse(End::First, 8000, 60000);  // the one with the phone, by the stairs
  rig.runUntil(10000);
  TEST_ASSERT_EQUAL(kSteps, rig.glowingSteps());
  rig.settings.set(Setting::Christmas, 0);
  rig.apply();
  rig.startWatching();
  rig.runUntil(10100);
  TEST_ASSERT_FALSE(rig.state().christmas);
  TEST_ASSERT_EQUAL_UINT32(0, rig.state().litMask);
  TEST_ASSERT_EQUAL(int(WalkEventType::ChristmasEnded), int(rig.state().events[0].type));
  rig.runUntil(10000 + 2600);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_TRUE(rig.largestJump() <= 4);  // a fade, not a cut

  // The same when the hours are moved away instead.
  Rig moved(kNight);
  withChristmas(moved, 21 * 60, 23 * 60);
  moved.runUntil(10000);
  withChristmas(moved, 21 * 60, 21 * 60 + 30);
  moved.runUntil(10000 + 2600);
  TEST_ASSERT_TRUE(moved.allDark());

  // And when the hours are over already, but the steps are still lit until all is quiet.
  Rig late(daysFromCivil(2026, 12, 8) * 86400 + 20 * 3600 + 59 * 60 + 50);  // 22:59:50 in Lviv
  withChristmas(late, 21 * 60, 23 * 60);
  late.pulse(End::First, 12000, 60000);
  late.runUntil(15000);
  TEST_ASSERT_FALSE(late.state().christmas);
  TEST_ASSERT_EQUAL(kSteps, late.glowingSteps());
  late.settings.set(Setting::Christmas, 0);
  late.apply();
  late.runUntil(15000 + 2600);
  TEST_ASSERT_TRUE(late.allDark());
}

// Whatever lights the stairs after that shows the everyday look, not the last Christmas one:
// somebody who steps on while they fade out, or stairs that are always on.
void test_no_christmas_look_after_it_is_switched_off() {
  Rig walker(kNight);
  withChristmas(walker, 21 * 60, 23 * 60);
  walker.runUntil(10000);
  walker.settings.set(Setting::Christmas, 0);
  walker.apply();
  walker.pulse(End::First, 11000, 2000);
  walker.runUntil(14000);
  TEST_ASSERT_EQUAL(kSteps, walker.glowingSteps());
  TEST_ASSERT_EQUAL_UINT32(1, walker.state().walks);
  TEST_ASSERT_EQUAL(int(EffectId::WarmWhite), int(walker.state().effect));

  Rig always(kNight), plain(kNight);
  for (Rig* rig : {&always, &plain}) rig->settings.set(Setting::Mode, int32_t(Mode::On));
  plain.apply();
  withChristmas(always, 21 * 60, 23 * 60);
  always.runUntil(10000);
  TEST_ASSERT_TRUE(isChristmasLook(always.state().effect));
  always.settings.set(Setting::Christmas, 0);
  always.apply();
  always.startWatching();
  always.runUntil(14000);
  plain.runUntil(14000);
  TEST_ASSERT_TRUE(always.rgb() == plain.rgb());
  TEST_ASSERT_TRUE(always.largestJump() <= 4);

  // Ticked again in the middle of it: back to a Christmas look.
  always.settings.set(Setting::Christmas, 1);
  always.apply();
  always.runUntil(15000);
  always.settings.set(Setting::Christmas, 0);
  always.apply();
  always.runUntil(16000);
  always.settings.set(Setting::Christmas, 1);
  always.apply();
  always.runUntil(20000);
  TEST_ASSERT_TRUE(always.state().christmas);
  TEST_ASSERT_TRUE(isChristmasLook(always.state().effect));
  TEST_ASSERT_EQUAL(kSteps, always.glowingSteps());
}

// "Start at sunset": the hours begin at the day's sunset, whatever start time is set.
// Lviv, 8 December: sunset at about 16:22 on the local clock.
void test_christmas_from_sunset() {
  const int64_t sunset = sunTimes(2026, 12, 8, 49.84, 24.03).sunsetUtc;
  const int64_t sunsetMinuteStart = sunset / 60 * 60;
  const int64_t justBefore = sunsetMinuteStart - 60;
  Rig rig(justBefore);
  rig.settings.set(Setting::ChristmasSunset, 1);
  withChristmas(rig, 18 * 60, 23 * 60);  // the 18:00 start is not used
  rig.runUntil(30000);
  TEST_ASSERT_FALSE(rig.state().christmas);
  TEST_ASSERT_EQUAL(lvivMinute(sunset), rig.state().christmasStart);
  TEST_ASSERT_INT_WITHIN(2, 16 * 60 + 22, rig.state().christmasStart);
  rig.runUntil(90000);  // half a minute into the sunset's minute
  TEST_ASSERT_TRUE(rig.state().christmas);

  // Without it, the start time set counts.
  Rig plain(justBefore);
  withChristmas(plain, 18 * 60, 23 * 60);
  plain.runUntil(90000);
  TEST_ASSERT_FALSE(plain.state().christmas);
  TEST_ASSERT_EQUAL(18 * 60, plain.state().christmasStart);
}

// Without the time nobody knows whether it is Christmas time; and Off means off.
void test_christmas_needs_the_clock_and_off_means_off() {
  Rig rig(kNight);
  rig.clockSet = false;
  withChristmas(rig, 0, 0);  // all day
  rig.runUntil(25000);
  TEST_ASSERT_FALSE(rig.state().christmas);
  TEST_ASSERT_TRUE(rig.allDark());

  Rig off(kNight);
  off.settings.set(Setting::Mode, int32_t(Mode::Off));
  withChristmas(off, 21 * 60, 23 * 60);
  off.runUntil(3000);
  TEST_ASSERT_TRUE(off.allDark());
  TEST_ASSERT_EQUAL(int(ArmReason::SwitchedOff), int(off.state().reason));
}

// The Christmas looks have their own brightness, and stay within the supply at any.
void test_christmas_brightness_and_power() {
  Rig rig(kNight);
  rig.settings.set(Setting::ChristmasBright, 10);
  withChristmas(rig, 0, 0);
  rig.runUntil(1000);
  TEST_ASSERT_EQUAL_FLOAT(0.10f, rig.state().brightnessShown);
  TEST_ASSERT_FALSE(rig.state().powerLimited);

  printf("\n  Christmas looks at full brightness, 3000 mA supply:\n");
  rig.settings.set(Setting::ChristmasBright, 100);
  rig.settings.set(Setting::ChristmasEveryS, 5);
  rig.apply();
  rig.runUntil(5000);  // the next look begins: from here on one every 5 s
  for (uint8_t i = 0; i < kChristmasLookCount; ++i) {
    const uint32_t start = rig.now();
    rig.runUntil(start + 3100);  // past the blend
    rig.startWatching();
    const EffectId look = rig.state().effect;
    rig.runUntil(start + 4900);
    printf("  %-16s shown at %4.1f %%, highest draw %4.0f mA\n", effectName(look),
           rig.state().brightnessShown * 100.0f, rig.highestCurrentMa());
    TEST_ASSERT_TRUE_MESSAGE(rig.highestCurrentMa() <= 3000.0f, effectName(look));
    rig.runUntil(start + 5000);
  }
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
  const uint32_t darkMs = 36000 + kSensorOnMs + kExitDelayMs + 13 * 220 + 700;
  rig.runUntil(darkMs + 1000);
  TEST_ASSERT_TRUE(rig.allDark());
  TEST_ASSERT_INT_WITHIN(15, int(darkMs - 30000 - kSensorOnMs) / 20, rig.picturesSent() - before);
}

void test_power_stays_within_the_supply_for_every_effect() {
  printf("\n  full brightness asked for, 3000 mA supply:\n");
  for (uint8_t e = 0; e < kWarmLookCount; ++e) {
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

// The supply is a setting: a stronger one lets the stairs shine brighter, and the limit
// follows a change at once.
void test_the_power_supply_setting_moves_the_limit() {
  Rig rig;
  rig.settings.set(Setting::Brightness, 100);
  rig.settings.set(Setting::Mode, int32_t(Mode::On));
  rig.settings.set(Setting::SupplyMa, 6000);
  rig.apply();
  rig.runUntil(5000);
  TEST_ASSERT_TRUE(rig.highestCurrentMa() <= 6000.0f);
  TEST_ASSERT_TRUE(rig.highestCurrentMa() > 5600.0f);
  TEST_ASSERT_TRUE(rig.state().powerLimited);
  const float at6A = rig.state().brightnessShown;

  rig.settings.set(Setting::SupplyMa, 1500);
  rig.apply();
  rig.runUntil(5100);
  rig.startWatching();
  rig.runUntil(8000);
  TEST_ASSERT_TRUE(rig.highestCurrentMa() <= 1500.0f);
  TEST_ASSERT_TRUE(rig.state().brightnessShown < at6A / 3.0f);
}

// With more brightness asked for than the supply can give to 14 steps, the steps must not
// come on bright and then dim as the others join them: the brightness is settled before
// the first step lights.
void test_brightness_is_steady_during_a_walk() {
  for (uint8_t e = 0; e < kWarmLookCount; ++e) {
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

// Somebody stepping on the dark stairs sees the first step light at once: the sensor is
// believed after kSensorQuietOnMs, the picture goes out straight away and the step is past
// half brightness a tenth of a second later. Before the sensor has said anything, nothing.
void test_first_light_follows_the_sensor_at_once() {
  Rig rig;
  rig.pulse(End::First, 1000, 3000);
  rig.runUntil(1000 + kSensorQuietOnMs - 2);
  TEST_ASSERT_TRUE(rig.allDark());
  rig.runUntil(1000 + kSensorQuietOnMs + 40);
  TEST_ASSERT_TRUE(rig.glow(0) > 0.0f);
  rig.runUntil(1000 + kSensorQuietOnMs + 100);
  TEST_ASSERT_TRUE(rig.glow(0) > 15.0f);  // half of full brightness at the default 12 %
  TEST_ASSERT_EQUAL_FLOAT(0.0f, rig.glow(1));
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
  RUN_TEST(test_sensors_rest_right_after_going_dark);
  RUN_TEST(test_a_test_trigger_works_right_after_going_dark);
  RUN_TEST(test_no_rest_after_dark_when_switched_off);
  RUN_TEST(test_daytime_movement_takes_one_line);
  RUN_TEST(test_only_the_latest_decisions_are_kept);
  RUN_TEST(test_moving_again_after_dark_lights_the_stairs);
  RUN_TEST(test_never_standing_still_at_the_far_end);
  RUN_TEST(test_interference_after_dark_is_not_somebody_moving);
  RUN_TEST(test_false_alarms_recorded_on_the_stairs);
  RUN_TEST(test_a_long_hold_time_is_mistaken_only_once);
  RUN_TEST(test_a_long_hold_time_is_not_somebody_moving);
  RUN_TEST(test_going_on_moving_by_day);
  RUN_TEST(test_a_signal_that_never_ends_is_not_somebody_moving);
  RUN_TEST(test_modes);
  RUN_TEST(test_swapped_sensors);
  RUN_TEST(test_effect_rotation);
  RUN_TEST(test_under_stairs_lights_the_top_steps);
  RUN_TEST(test_under_stairs_sensor_is_off_until_switched_on);
  RUN_TEST(test_under_stairs_moving_again_after_dark);
  RUN_TEST(test_under_stairs_rests_by_day);
  RUN_TEST(test_under_stairs_and_a_walk_together);
  RUN_TEST(test_christmas_hours);
  RUN_TEST(test_christmas_lights_every_step_and_ignores_walkers);
  RUN_TEST(test_christmas_looks_change_in_turn);
  RUN_TEST(test_christmas_looks_by_hand);
  RUN_TEST(test_christmas_look_by_hand_comes_in_quickly);
  RUN_TEST(test_christmas_look_by_hand_outside_the_hours);
  RUN_TEST(test_christmas_ends_without_leaving_anyone_in_the_dark);
  RUN_TEST(test_christmas_switched_off_by_hand_goes_dark_at_once);
  RUN_TEST(test_no_christmas_look_after_it_is_switched_off);
  RUN_TEST(test_christmas_from_sunset);
  RUN_TEST(test_christmas_needs_the_clock_and_off_means_off);
  RUN_TEST(test_christmas_brightness_and_power);
  RUN_TEST(test_pictures_are_only_sent_when_needed);
  RUN_TEST(test_power_stays_within_the_supply_for_every_effect);
  RUN_TEST(test_the_power_supply_setting_moves_the_limit);
  RUN_TEST(test_brightness_is_steady_during_a_walk);
  RUN_TEST(test_first_light_follows_the_sensor_at_once);
  RUN_TEST(test_walker_going_up_is_never_in_the_dark);
  RUN_TEST(test_walker_going_down_is_never_in_the_dark);
  RUN_TEST(test_print_a_walk);
  return UNITY_END();
}
