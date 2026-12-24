// The sensor filter and the walk logic, driven by scripted sensor signals.

#include <unity.h>

#include <cstdio>
#include <string>
#include <vector>

#include "stairs/sensor.h"
#include "stairs/walk.h"

using namespace stairs;

namespace {

constexpr uint8_t kSteps = 14;
constexpr uint32_t kTickMs = 5;

// The timings these tests were written for (WalkTiming's own defaults).
const uint32_t kExitDelayMs = WalkTiming().exitDelayMs;      // 3 s
const uint32_t kIdleTimeoutMs = WalkTiming().idleTimeoutMs;  // 10 s

// A staircase on the workbench: two sensors, the walk controller, and a clock. Sensor
// pulses are scheduled in advance and the whole thing is run in 5 ms steps, the way the
// firmware's main loop does it.
class Stairs {
 public:
  explicit Stairs(uint32_t startMs = 1000) : nowMs_(startMs), originMs_(startMs) {
    walk_.configure(timing);
    step();  // lets the sensors take their starting level
  }

  WalkTiming timing;
  bool armed = true;
  // What the engine finds out: somebody goes on moving in front of the sensor at that end.
  bool stillMoving[2] = {false, false};

  void applyTiming() { walk_.configure(timing); }

  // The sensor at `end` reports movement from `atMs` for `lengthMs` (times since start).
  void pulse(End end, uint32_t atMs, uint32_t lengthMs = 3000) {
    pulses_.push_back({end, atMs, atMs + lengthMs});
  }

  void runUntil(uint32_t untilMs) {
    while (elapsed() < untilMs) step();
  }

  uint32_t elapsed() const { return nowMs_ - originMs_; }
  const WalkController& walk() const { return walk_; }
  MotionSensor& sensor(End end) { return sensors_[uint8_t(end)]; }

  int litCount() const {
    int count = 0;
    for (uint8_t i = 0; i < kSteps; ++i) count += walk_.lit()[i] ? 1 : 0;
    return count;
  }
  bool lit(uint8_t index) const { return walk_.lit()[index]; }

  // Run until the number of lit steps equals `count`; returns the time, or -1 if it did
  // not happen before `limitMs`.
  long whenLitCountIs(int count, uint32_t limitMs) {
    while (elapsed() < limitMs) {
      if (litCount() == count) return long(elapsed());
      step();
    }
    return -1;
  }

  // Everything the controller decided so far, as one line: what happened, at which end
  // and, if anybody is still expected to arrive, how many ("+1").
  std::string story() const {
    static const char* names[] = {"start", "still", "ignored", "joined", "both", "arrived", "again",
                                  "back", "noted", "dark", "timeout", "under", "underdark", "xmas",
                                  "xmasover", "afterdark"};
    std::string text;
    for (const WalkEvent& event : events_) {
      if (!text.empty()) text += ' ';
      text += names[uint8_t(event.type)];
      text += event.end == End::First ? "@first" : "@last";
      if (event.waitingFor > 0) text += "+" + std::to_string(event.waitingFor);
    }
    return text;
  }

  void holdUntilQuiet() { walk_.holdUntilQuiet(nowMs_); }

  // "####......" style picture of the staircase, first step on the left.
  const char* picture() {
    for (uint8_t i = 0; i < kSteps; ++i) picture_[i] = walk_.lit()[i] ? '#' : '.';
    picture_[kSteps] = '\0';
    return picture_;
  }

 private:
  struct Pulse {
    End end;
    uint32_t fromMs, toMs;
  };

  void step() {
    bool raw[2] = {false, false};
    for (const Pulse& p : pulses_) {
      if (elapsed() >= p.fromMs && elapsed() < p.toMs) raw[uint8_t(p.end)] = true;
    }
    sensors_[0].update(raw[0], nowMs_);
    sensors_[1].update(raw[1], nowMs_);
    walk_.update(nowMs_,
                 {sensors_[0].active(), sensors_[0].triggered(), stillMoving[0]},
                 {sensors_[1].active(), sensors_[1].triggered(), stillMoving[1]}, armed);
    for (uint8_t i = 0; i < walk_.newEventCount(); ++i) events_.push_back(walk_.newEvent(i));
    nowMs_ += kTickMs;
  }

  uint32_t nowMs_;
  uint32_t originMs_;
  MotionSensor sensors_[2];
  WalkController walk_;
  std::vector<Pulse> pulses_;
  std::vector<WalkEvent> events_;
  char picture_[kMaxSteps + 1] = {};
};

// ---------------------------------------------------------------- sensor filter

void test_sensor_reports_one_trigger_per_pulse() {
  MotionSensor sensor;
  uint32_t now = 0;
  int triggers = 0;
  auto run = [&](bool level, uint32_t forMs) {
    for (uint32_t end = now + forMs; now < end; now += 5) {
      sensor.update(level, now);
      triggers += sensor.triggered() ? 1 : 0;
    }
  };

  run(false, 500);
  TEST_ASSERT_EQUAL(0, triggers);
  TEST_ASSERT_FALSE(sensor.active());

  run(true, 3000);
  TEST_ASSERT_EQUAL(1, triggers);
  TEST_ASSERT_TRUE(sensor.active());

  run(false, 1000);
  TEST_ASSERT_FALSE(sensor.active());
  run(true, 3000);
  TEST_ASSERT_EQUAL(2, triggers);
  TEST_ASSERT_EQUAL_UINT32(2, sensor.triggerCount());
}

void test_sensor_ignores_spikes_and_dropouts() {
  MotionSensor sensor;
  uint32_t now = 0;
  int triggers = 0;
  auto run = [&](bool level, uint32_t forMs) {
    for (uint32_t end = now + forMs; now < end; now += 5) {
      sensor.update(level, now);
      triggers += sensor.triggered() ? 1 : 0;
    }
  };

  run(false, 200);
  for (int i = 0; i < 20; ++i) {  // electrical noise: 20 ms spikes
    run(true, 20);
    run(false, 100);
  }
  TEST_ASSERT_EQUAL(0, triggers);
  for (int i = 0; i < 5; ++i) {  // longer blips, as the LED strip switching nearby can cause
    run(true, kSensorOnMs - 20);
    run(false, 300);
  }
  TEST_ASSERT_EQUAL(0, triggers);

  run(true, 1000);
  TEST_ASSERT_EQUAL(1, triggers);
  for (int i = 0; i < 5; ++i) {  // short dropouts must not look like new movement
    run(false, 50);
    run(true, 500);
  }
  TEST_ASSERT_EQUAL(1, triggers);
  TEST_ASSERT_TRUE(sensor.active());
}

void test_sensor_high_at_power_up_is_not_a_trigger() {
  MotionSensor sensor;
  int triggers = 0;
  for (uint32_t now = 0; now < 5000; now += 5) {
    sensor.update(true, now);
    triggers += sensor.triggered() ? 1 : 0;
  }
  TEST_ASSERT_EQUAL(0, triggers);
  TEST_ASSERT_TRUE(sensor.active());
  TEST_ASSERT_EQUAL_UINT32(0, sensor.activeForMs(5000));  // nor does it count as movement that goes on
  // Nor does it tell how long the sensor holds its signal.
  for (uint32_t now = 5000; now < 10000; now += 5) sensor.update(now < 9000, now);
  TEST_ASSERT_FALSE(sensor.active());
  TEST_ASSERT_EQUAL_UINT32(kUsualHoldMs, sensor.holdMs());
}

// How long a sensor has been reporting movement, and how long it does for a single movement:
// the shortest of its latest pulses, because whoever stays in view makes longer ones, but
// never less than usual, because interference can cut a pulse short.
void test_sensor_finds_out_its_hold_time() {
  MotionSensor sensor;
  uint32_t now = 0;
  auto run = [&](bool level, uint32_t forMs) {
    for (uint32_t end = now + forMs; now < end; now += 5) sensor.update(level, now);
  };

  run(false, 500);
  TEST_ASSERT_EQUAL_UINT32(0, sensor.activeForMs(now));
  TEST_ASSERT_EQUAL_UINT32(kUsualHoldMs, sensor.holdMs());  // nothing to go by yet
  run(true, 4000);
  TEST_ASSERT_UINT32_WITHIN(10, 4000, sensor.activeForMs(now));
  run(false, 1000);
  TEST_ASSERT_EQUAL_UINT32(0, sensor.activeForMs(now));
  TEST_ASSERT_EQUAL_UINT32(kUsualHoldMs, sensor.holdMs());

  // The knob is turned up: known after eight pulses, however long most of them are.
  for (uint32_t pulseMs : {9000, 8000, 12000, 5600, 7000, 9000, 6000, 20000}) {
    run(true, pulseMs);
    run(false, 1000);
  }
  TEST_ASSERT_UINT32_WITHIN(10, 5600, sensor.holdMs());
  // Interference, shorter than any module's pulse, tells nothing.
  for (uint32_t pulseMs : {300, 1200, 400, 2000, 300, 300, 1500, 400, 200, 2300}) {
    run(true, pulseMs);
    run(false, 1000);
  }
  TEST_ASSERT_UINT32_WITHIN(10, 5600, sensor.holdMs());
  // Turned down again: known at once.
  run(true, 3000);
  run(false, 1000);
  TEST_ASSERT_EQUAL_UINT32(kUsualHoldMs, sensor.holdMs());
}

// While the stairs are dark and still the filter is short; otherwise the same blip is
// interference and ignored.
void test_sensor_believes_sooner_when_quiet() {
  const uint32_t blipMs = kSensorQuietOnMs + 10;
  for (bool quiet : {true, false}) {
    MotionSensor sensor;
    int triggers = 0;
    for (uint32_t now = 0; now < 1000; now += 1) {
      sensor.update(now >= 500 && now < 500 + blipMs, now, quiet);
      triggers += sensor.triggered() ? 1 : 0;
    }
    TEST_ASSERT_EQUAL(quiet ? 1 : 0, triggers);
  }
  // Shorter than even the quiet filter: a glitch.
  MotionSensor sensor;
  int triggers = 0;
  for (uint32_t now = 0; now < 1000; now += 1) {
    sensor.update(now >= 500 && now < 500 + kSensorQuietOnMs - 5, now, true);
    triggers += sensor.triggered() ? 1 : 0;
  }
  TEST_ASSERT_EQUAL(0, triggers);
}

void test_sensor_stuck_high_goes_quiet_and_recovers() {
  MotionSensor::Timing timing;
  timing.stuckMs = 10000;
  MotionSensor sensor(timing);
  uint32_t now = 0;
  auto run = [&](bool level, uint32_t forMs) {
    for (uint32_t end = now + forMs; now < end; now += 5) sensor.update(level, now);
  };

  run(false, 200);
  run(true, 9000);
  TEST_ASSERT_TRUE(sensor.active());
  TEST_ASSERT_FALSE(sensor.stuck());
  run(true, 2000);
  TEST_ASSERT_TRUE(sensor.stuck());
  TEST_ASSERT_FALSE(sensor.active());
  TEST_ASSERT_EQUAL_UINT32(0, sensor.activeForMs(now));

  run(false, 500);
  TEST_ASSERT_FALSE(sensor.stuck());
  run(true, 500);
  TEST_ASSERT_TRUE(sensor.active());
}

void test_sensor_simulated_trigger() {
  MotionSensor sensor;
  sensor.update(false, 0);
  sensor.simulate();
  sensor.update(false, 5);
  TEST_ASSERT_TRUE(sensor.triggered());
  sensor.update(false, 10);
  TEST_ASSERT_FALSE(sensor.triggered());
}

// ---------------------------------------------------------------- the basic walk

// Walk from the first step to the last: on at the first step at once, all on within
// 1.4 s, far sensor at 7 s, lights start going out 3 s later from the first step.
void test_walk_from_first_to_last() {
  Stairs s;
  s.pulse(End::First, 1000);
  s.pulse(End::Last, 8000);

  s.runUntil(1000);
  TEST_ASSERT_EQUAL(0, s.litCount());
  s.runUntil(1000 + kSensorOnMs + 20);  // the sensor filter + a few ticks
  TEST_ASSERT_EQUAL_STRING("#.............", s.picture());
  TEST_ASSERT_EQUAL(int(Phase::Active), int(s.walk().phase()));
  TEST_ASSERT_EQUAL(1, s.walk().direction());

  s.runUntil(1000 + kSensorOnMs + 520);
  TEST_ASSERT_EQUAL_STRING("######........", s.picture());
  const long allOn = s.whenLitCountIs(kSteps, 5000);
  TEST_ASSERT_INT_WITHIN(60, 1000 + kSensorOnMs + 13 * 100, allOn);

  s.runUntil(8100);
  TEST_ASSERT_EQUAL(int(Phase::ExitDelay), int(s.walk().phase()));
  TEST_ASSERT_EQUAL(kSteps, s.litCount());

  // 3 s after the far sensor fired the first step goes dark, then one more every 220 ms.
  const long firstOff = s.whenLitCountIs(kSteps - 1, 20000);
  TEST_ASSERT_INT_WITHIN(30, 8000 + kSensorOnMs + kExitDelayMs, firstOff);
  TEST_ASSERT_EQUAL_STRING(".#############", s.picture());
  TEST_ASSERT_EQUAL(int(Phase::SweepOff), int(s.walk().phase()));

  s.runUntil(uint32_t(firstOff) + 5 * 220 + 20);
  TEST_ASSERT_EQUAL_STRING("......########", s.picture());

  const long allOff = s.whenLitCountIs(0, 20000);
  TEST_ASSERT_INT_WITHIN(40, firstOff + 13 * 220, allOff);
  s.runUntil(uint32_t(allOff) + 50);
  TEST_ASSERT_EQUAL(int(Phase::Idle), int(s.walk().phase()));
  TEST_ASSERT_FALSE(s.walk().timedOut());

  // The far sensor is still high from the walker who just left, and stays quiet after:
  // nothing may light up again.
  s.runUntil(40000);
  TEST_ASSERT_EQUAL(0, s.litCount());
  TEST_ASSERT_EQUAL_UINT32(1, s.walk().walkCount());
}

// The same in the other direction: everything mirrored.
void test_walk_from_last_to_first() {
  Stairs s;
  s.pulse(End::Last, 1000);
  s.pulse(End::First, 7500);

  s.runUntil(1000 + kSensorOnMs + 20);
  TEST_ASSERT_EQUAL_STRING(".............#", s.picture());
  TEST_ASSERT_EQUAL(-1, s.walk().direction());
  s.runUntil(1000 + kSensorOnMs + 520);
  TEST_ASSERT_EQUAL_STRING("........######", s.picture());
  s.runUntil(7400);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());

  const long firstOff = s.whenLitCountIs(kSteps - 1, 20000);
  TEST_ASSERT_INT_WITHIN(30, 7500 + kSensorOnMs + kExitDelayMs, firstOff);
  TEST_ASSERT_EQUAL_STRING("#############.", s.picture());
  s.runUntil(uint32_t(firstOff) + 5 * 220 + 20);
  TEST_ASSERT_EQUAL_STRING("########......", s.picture());
  TEST_ASSERT_TRUE(s.whenLitCountIs(0, 20000) > 0);
}

void test_exit_delay_setting_is_respected() {
  Stairs s;
  s.timing.exitDelayMs = 500;
  s.applyTiming();
  s.pulse(End::First, 1000);
  s.pulse(End::Last, 8000);
  s.runUntil(8000);
  const long firstOff = s.whenLitCountIs(kSteps - 1, 20000);
  TEST_ASSERT_INT_WITHIN(30, 8000 + kSensorOnMs + 500, firstOff);
}

// ---------------------------------------------------------------- when things are less simple

// Somebody passes a sensor but never takes the stairs: off after the idle timeout, all
// steps together, marked as a timeout so the picture fades slowly.
void test_nobody_arrives_at_the_far_end() {
  Stairs s;
  s.pulse(End::First, 1000, 3000);  // sensor quiet again at 4000
  s.runUntil(4000 + kIdleTimeoutMs - 500);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  const long off = s.whenLitCountIs(0, 60000);
  // 10 s after the sensor went quiet (4000 + 150 ms release filter).
  TEST_ASSERT_INT_WITHIN(60, 4000 + 150 + kIdleTimeoutMs, off);
  TEST_ASSERT_TRUE(s.walk().timedOut());
  TEST_ASSERT_EQUAL(int(Phase::Idle), int(s.walk().phase()));
}

// Somebody who goes on moving in front of a sensor on dark stairs gets light from there, as if
// it had fired. While the stairs rest, and once a walk is on, that changes nothing.
void test_movement_that_goes_on_begins_a_walk() {
  Stairs s;
  s.armed = false;
  s.stillMoving[1] = true;
  s.runUntil(1000);
  TEST_ASSERT_EQUAL_STRING("", s.story().c_str());
  s.armed = true;
  s.runUntil(1000 + kTickMs);
  TEST_ASSERT_EQUAL_STRING(".............#", s.picture());
  s.runUntil(5000);
  TEST_ASSERT_EQUAL_STRING("still@last+1", s.story().c_str());

  // At both ends at the same moment: light from both, and until all is quiet.
  Stairs both;
  both.stillMoving[0] = both.stillMoving[1] = true;
  both.runUntil(2 * kTickMs);
  TEST_ASSERT_EQUAL_STRING("#............#", both.picture());
  TEST_ASSERT_EQUAL_STRING("still@first+1 both@last+1", both.story().c_str());
}

// A second person steps on six seconds after the first. The lights must stay until the
// second one has left as well.
void test_follower_keeps_the_lights_on() {
  Stairs s;
  s.pulse(End::First, 1000, 2500);
  s.pulse(End::First, 7000, 2500);   // second person
  s.pulse(End::Last, 8000, 2500);    // first person leaves
  s.pulse(End::Last, 14000, 2500);   // second person leaves

  s.runUntil(7100);
  TEST_ASSERT_EQUAL(2, s.walk().occupants());
  s.runUntil(8100);
  TEST_ASSERT_EQUAL(1, s.walk().occupants());
  TEST_ASSERT_EQUAL(int(Phase::Active), int(s.walk().phase()));
  s.runUntil(13900);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());

  const long firstOff = s.whenLitCountIs(kSteps - 1, 40000);
  TEST_ASSERT_INT_WITHIN(30, 14000 + kSensorOnMs + kExitDelayMs, firstOff);
}

// The walker turns round half-way and leaves where they came in. The entry sensor fires
// twice, the far sensor never: the lights wait for quiet and then fade.
void test_walker_turns_back() {
  Stairs s;
  s.pulse(End::First, 1000, 2500);
  s.pulse(End::First, 9000, 2500);
  s.runUntil(11500 + kIdleTimeoutMs - 500);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  const long off = s.whenLitCountIs(0, 60000);
  TEST_ASSERT_INT_WITHIN(60, 11500 + 150 + kIdleTimeoutMs, off);
  TEST_ASSERT_TRUE(s.walk().timedOut());
}

// Two people start from opposite ends within a second of each other. The far sensor
// firing that early cannot be the first walker: light from both ends, and do not switch
// off when one of them arrives.
void test_two_people_walking_towards_each_other() {
  Stairs s;
  s.pulse(End::First, 1000, 2500);
  s.pulse(End::Last, 1800, 2500);
  s.pulse(End::Last, 8000, 2500);    // the one who came from First arrives
  s.pulse(End::First, 8800, 2500);   // the one who came from Last arrives

  s.runUntil(2000);
  TEST_ASSERT_TRUE(s.walk().twoWay());
  TEST_ASSERT_TRUE(s.lit(0));
  TEST_ASSERT_TRUE(s.lit(kSteps - 1));  // lit from the far end too, straight away
  TEST_ASSERT_FALSE(s.lit(11));         // the two waves have not met yet

  s.runUntil(12000);
  TEST_ASSERT_EQUAL(int(Phase::Active), int(s.walk().phase()));
  TEST_ASSERT_EQUAL(kSteps, s.litCount());

  const long off = s.whenLitCountIs(0, 60000);
  TEST_ASSERT_INT_WITHIN(60, 11300 + 150 + kIdleTimeoutMs, off);
  // Once both ends are lit nobody is counted any more: the arrivals change nothing.
  TEST_ASSERT_EQUAL_STRING("start@first+1 both@last+1 noted@last+1 noted@first+1 timeout@first",
                           s.story().c_str());
}

// Someone steps on at the entry end while the lights are already going out there.
void test_new_walker_during_switch_off() {
  Stairs s;
  s.pulse(End::First, 1000, 2500);
  s.pulse(End::Last, 8000, 2500);
  // A new walker appears 0.96 s after the switch-off started, when five steps are dark.
  const uint32_t offMs = 8000 + kSensorOnMs + kExitDelayMs;
  s.pulse(End::First, offMs + 960, 2500);

  s.runUntil(offMs + 960);
  TEST_ASSERT_EQUAL_STRING(".....#########", s.picture());
  s.runUntil(offMs + 960 + kSensorOnMs + 20);
  TEST_ASSERT_EQUAL(int(Phase::Active), int(s.walk().phase()));
  TEST_ASSERT_EQUAL_STRING("#....#########", s.picture());
  s.runUntil(offMs + 960 + kSensorOnMs + 560);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  TEST_ASSERT_EQUAL_UINT32(2, s.walk().walkCount());
}

// Someone arrives at the far end while the lights are going out, wanting to come back.
void test_new_walker_from_the_far_end_during_switch_off() {
  Stairs s;
  s.pulse(End::First, 1000, 2500);
  s.pulse(End::Last, 8000, 2000);    // quiet again at 10000
  // A fresh trigger, believed 1.5 s after the switch-off started, while 7 steps are dark.
  const uint32_t againMs = 8000 + kSensorOnMs + kExitDelayMs + 1500 - kSensorOnMs;
  s.pulse(End::Last, againMs, 2500);

  s.runUntil(againMs);
  TEST_ASSERT_EQUAL_STRING(".......#######", s.picture());
  // The steps at their end are still lit, so the light grows back from the edge of the
  // dark part straight away: one step once the sensor is believed, then one more every 100 ms.
  s.runUntil(againMs + kSensorOnMs + 20);
  TEST_ASSERT_EQUAL(-1, s.walk().direction());
  TEST_ASSERT_EQUAL_STRING("......########", s.picture());
  s.runUntil(againMs + kSensorOnMs + 360);
  TEST_ASSERT_EQUAL_STRING("...###########", s.picture());
  s.runUntil(againMs + kSensorOnMs + 660);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
}

// More movement at the exit during the wait restarts the wait.
void test_exit_delay_restarts_on_more_movement() {
  Stairs s;
  s.pulse(End::First, 1000, 2000);
  s.pulse(End::Last, 8000, 800);
  s.pulse(End::Last, 9500, 800);
  s.runUntil(9400);
  const long firstOff = s.whenLitCountIs(kSteps - 1, 40000);
  TEST_ASSERT_INT_WITHIN(30, 9500 + kSensorOnMs + kExitDelayMs, firstOff);
}

// A sensor that never goes low again must not keep the lights on for ever.
void test_stuck_entry_sensor_cannot_hold_the_lights() {
  Stairs s;
  s.pulse(End::First, 1000, 3600000);  // high for an hour
  s.runUntil(60000);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  // Marked stuck after 3 minutes, then the normal timeout.
  const long off = s.whenLitCountIs(0, 600000);
  TEST_ASSERT_INT_WITHIN(100, 1000 + kSensorOnMs + 180000 + kIdleTimeoutMs, off);
  TEST_ASSERT_TRUE(s.sensor(End::First).stuck());

  // The other sensor still works while this one is stuck.
  s.pulse(End::Last, 300000, 2500);
  s.runUntil(300100);
  TEST_ASSERT_TRUE(s.lit(kSteps - 1));
}

void test_nothing_happens_when_not_armed() {
  Stairs s;
  s.armed = false;
  s.pulse(End::First, 1000);
  s.pulse(End::Last, 8000);
  s.runUntil(20000);
  TEST_ASSERT_EQUAL(0, s.litCount());
  TEST_ASSERT_EQUAL_UINT32(0, s.walk().walkCount());
}

// Sunrise in the middle of a walk: the walk still runs to its normal end.
void test_walk_finishes_after_disarming() {
  Stairs s;
  s.pulse(End::First, 1000);
  s.pulse(End::Last, 8000);
  s.runUntil(3000);
  s.armed = false;
  s.runUntil(9000);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  TEST_ASSERT_TRUE(s.whenLitCountIs(0, 20000) > 0);
  TEST_ASSERT_FALSE(s.walk().timedOut());
}

// With quick switch-off turned off the far sensor never ends a walk.
void test_quick_off_disabled() {
  Stairs s;
  s.timing.quickOff = false;
  s.applyTiming();
  s.pulse(End::First, 1000, 2500);
  s.pulse(End::Last, 8000, 2500);
  s.runUntil(10500 + kIdleTimeoutMs - 500);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  const long off = s.whenLitCountIs(0, 60000);
  TEST_ASSERT_INT_WITHIN(60, 10500 + 150 + kIdleTimeoutMs, off);
}

// The millisecond counter wraps to zero after 49.7 days. A walk across that moment must
// look like any other.
void test_walk_across_clock_wrap() {
  Stairs s(0xFFFFFFFFu - 4000u);  // the counter wraps 4 s into the test
  s.pulse(End::First, 1000);
  s.pulse(End::Last, 8000);
  s.runUntil(1000 + kSensorOnMs + 520);
  TEST_ASSERT_EQUAL_STRING("######........", s.picture());
  s.runUntil(8100);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  const long firstOff = s.whenLitCountIs(kSteps - 1, 20000);
  TEST_ASSERT_INT_WITHIN(30, 8000 + kSensorOnMs + kExitDelayMs, firstOff);
  const long allOff = s.whenLitCountIs(0, 20000);
  TEST_ASSERT_INT_WITHIN(40, firstOff + 13 * 220, allOff);
}

void test_reset_switches_everything_off() {
  Stairs s;
  s.pulse(End::First, 1000);
  s.runUntil(3000);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  WalkController& walk = const_cast<WalkController&>(s.walk());
  walk.reset();
  TEST_ASSERT_EQUAL(0, s.litCount());
  TEST_ASSERT_EQUAL(int(Phase::Idle), int(walk.phase()));
}

// The stairs were lit for another reason (the Christmas hours) and that reason has ended:
// every step stays lit, no sensor can end it, only quiet can.
void test_hold_until_quiet() {
  Stairs s;
  s.runUntil(1000);
  s.holdUntilQuiet();
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  TEST_ASSERT_EQUAL(int(Phase::Active), int(s.walk().phase()));
  s.pulse(End::Last, 3000, 2000);  // on a plain walk this would be the walker arriving
  s.runUntil(6000);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  TEST_ASSERT_EQUAL_STRING("noted@last", s.story().c_str());
  // Quiet from 5.15 s: all steps go dark together 10 s later.
  s.runUntil(15100);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  s.runUntil(15300);
  TEST_ASSERT_EQUAL(0, s.litCount());
  TEST_ASSERT_TRUE(s.walk().timedOut());
}

// ---------------------------------------------------------------- the list of decisions

void test_sensor_measures_its_pulse() {
  Stairs s;
  TEST_ASSERT_EQUAL_UINT32(0, s.sensor(End::First).lastPulseMs());
  s.pulse(End::First, 1000, 3600);
  s.runUntil(4000);
  TEST_ASSERT_EQUAL_UINT32(0, s.sensor(End::First).lastPulseMs());  // still going on
  s.runUntil(6000);
  TEST_ASSERT_UINT32_WITHIN(10, 3600, s.sensor(End::First).lastPulseMs());
  s.pulse(End::First, 7000, 500);
  s.runUntil(9000);
  TEST_ASSERT_UINT32_WITHIN(10, 500, s.sensor(End::First).lastPulseMs());
}

void test_story_of_a_plain_walk() {
  Stairs s;
  s.pulse(End::First, 1000);
  s.pulse(End::Last, 7000);
  s.runUntil(20000);
  TEST_ASSERT_EQUAL_STRING("start@first+1 arrived@last dark@first", s.story().c_str());

  Stairs down;
  down.pulse(End::Last, 1000);
  down.pulse(End::First, 7000);
  down.runUntil(20000);
  TEST_ASSERT_EQUAL_STRING("start@last+1 arrived@first dark@last", down.story().c_str());
}

void test_story_of_a_follower() {
  Stairs s;
  s.pulse(End::First, 1000);   // first person steps on
  s.pulse(End::First, 7000);   // second person steps on
  s.pulse(End::Last, 8000);    // first arrives
  s.pulse(End::Last, 14000);   // second arrives
  s.runUntil(30000);
  TEST_ASSERT_EQUAL_STRING("start@first+1 joined@first+2 arrived@last+1 arrived@last dark@first",
                           s.story().c_str());
}

void test_story_of_changes_of_mind() {
  // Somebody else steps on during the wait, and never arrives.
  Stairs back;
  back.pulse(End::First, 1000);
  back.pulse(End::Last, 7000);
  back.pulse(End::First, 8500, 1000);
  back.runUntil(40000);
  TEST_ASSERT_EQUAL_STRING("start@first+1 arrived@last back@first+1 timeout@first", back.story().c_str());

  // The walker lingers at the top: the wait starts again, then the lights go out.
  Stairs again;
  again.pulse(End::First, 1000);
  again.pulse(End::Last, 7000, 1000);
  again.pulse(End::Last, 9000, 1000);
  again.runUntil(40000);
  TEST_ASSERT_EQUAL_STRING("start@first+1 arrived@last again@last dark@first", again.story().c_str());

  // Nobody is let in by day.
  Stairs day;
  day.armed = false;
  day.pulse(End::First, 1000);
  day.pulse(End::Last, 7000);
  day.runUntil(20000);
  TEST_ASSERT_EQUAL_STRING("ignored@first ignored@last", day.story().c_str());
}

// What the two sensors of the real staircase did when they were first tried out, lying
// next to each other on a table (times in seconds, read off the controller). Both see the
// same hand, so they fire almost together. The controller cannot tell a direction from
// that and must not pretend to: it lights the stairs from both ends and waits for quiet.
void test_story_of_two_sensors_that_see_the_same_thing() {
  Stairs s;
  s.pulse(End::Last, 62200, 5100);   // 62.2 s to 67.3 s
  s.pulse(End::First, 62700, 4200);  // 62.7 s to 66.9 s
  s.pulse(End::Last, 89600, 4000);   // 89.6 s ...
  s.pulse(End::First, 91000, 3000);  // 91.0 s ...
  s.runUntil(62500);
  TEST_ASSERT_EQUAL_STRING("...........###", s.picture());
  s.runUntil(62900);
  TEST_ASSERT_EQUAL_STRING("##.....#######", s.picture());  // closing in from both ends
  s.runUntil(64000);
  TEST_ASSERT_EQUAL(kSteps, s.litCount());
  TEST_ASSERT_TRUE(s.walk().twoWay());
  // Quiet from 67.3 s; the timeout ends the walk.
  const long off = s.whenLitCountIs(0, 89000);
  TEST_ASSERT_INT_WITHIN(250, 67300 + kIdleTimeoutMs, off);
  TEST_ASSERT_TRUE(s.walk().timedOut());
  s.runUntil(120000);
  TEST_ASSERT_EQUAL_STRING("start@last+1 both@first+1 timeout@last start@last+1 both@first+1 timeout@last",
                           s.story().c_str());
}

// The same sensors where they belong, one at each end, each seeing only its own end:
// a pulse of about four seconds at the bottom, then one at the top as the walker arrives.
void test_story_of_the_same_sensors_on_the_stairs() {
  Stairs s;
  s.pulse(End::First, 1000, 3600);
  s.pulse(End::Last, 7200, 4700);
  s.runUntil(30000);
  TEST_ASSERT_EQUAL_STRING("start@first+1 arrived@last dark@first", s.story().c_str());
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_sensor_reports_one_trigger_per_pulse);
  RUN_TEST(test_sensor_ignores_spikes_and_dropouts);
  RUN_TEST(test_sensor_high_at_power_up_is_not_a_trigger);
  RUN_TEST(test_sensor_finds_out_its_hold_time);
  RUN_TEST(test_sensor_believes_sooner_when_quiet);
  RUN_TEST(test_sensor_stuck_high_goes_quiet_and_recovers);
  RUN_TEST(test_sensor_simulated_trigger);
  RUN_TEST(test_walk_from_first_to_last);
  RUN_TEST(test_walk_from_last_to_first);
  RUN_TEST(test_exit_delay_setting_is_respected);
  RUN_TEST(test_nobody_arrives_at_the_far_end);
  RUN_TEST(test_movement_that_goes_on_begins_a_walk);
  RUN_TEST(test_follower_keeps_the_lights_on);
  RUN_TEST(test_walker_turns_back);
  RUN_TEST(test_two_people_walking_towards_each_other);
  RUN_TEST(test_new_walker_during_switch_off);
  RUN_TEST(test_new_walker_from_the_far_end_during_switch_off);
  RUN_TEST(test_exit_delay_restarts_on_more_movement);
  RUN_TEST(test_stuck_entry_sensor_cannot_hold_the_lights);
  RUN_TEST(test_nothing_happens_when_not_armed);
  RUN_TEST(test_walk_finishes_after_disarming);
  RUN_TEST(test_quick_off_disabled);
  RUN_TEST(test_walk_across_clock_wrap);
  RUN_TEST(test_reset_switches_everything_off);
  RUN_TEST(test_hold_until_quiet);
  RUN_TEST(test_sensor_measures_its_pulse);
  RUN_TEST(test_story_of_a_plain_walk);
  RUN_TEST(test_story_of_a_follower);
  RUN_TEST(test_story_of_changes_of_mind);
  RUN_TEST(test_story_of_two_sensors_that_see_the_same_thing);
  RUN_TEST(test_story_of_the_same_sensors_on_the_stairs);
  return UNITY_END();
}
