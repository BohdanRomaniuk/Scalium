#pragma once

#include <cstdint>

#include "stairs/renderer.h"

namespace stairs {

// The two ends of the staircase, named after the LED strip: First is the step where the
// strip starts, Last is the step where it ends.
enum class End : uint8_t { First = 0, Last = 1 };

inline End opposite(End end) { return end == End::First ? End::Last : End::First; }

// What the staircase is doing.
enum class Phase : uint8_t {
  Idle,       // nobody on the stairs, lights off (or still fading out)
  Active,     // somebody is on the stairs, lights on (or still sweeping on)
  ExitDelay,  // the last person has reached the far sensor; short wait before switching off
  SweepOff,   // the lights are going out one step at a time, following the walker
};

struct WalkTiming {
  uint8_t steps = 14;
  uint16_t onStepMs = 100;         // delay between one step coming on and the next
  uint16_t offStepMs = 220;        // delay between one step going off and the next
  uint32_t exitDelayMs = 3000;     // wait after the far sensor fires before the lights go out
  uint32_t idleTimeoutMs = 10000;  // lights go out this long after the last movement if nobody reached the far sensor
  uint32_t minTraverseMs = 2000;   // nobody can walk the stairs faster than this
  bool quickOff = true;            // false: ignore the far sensor and always wait for idleTimeoutMs
};

// A decision the controller took. The firmware keeps a list of the most recent ones for
// the web page, so that a look at it explains why the lights did what they did.
enum class WalkEventType : uint8_t {
  Started,       // a sensor fired and a walk began at that end
  StillMoving,   // a sensor went on reporting movement on dark stairs: a walk began at that end
  Ignored,       // a sensor fired while the stairs do not react to movement (by day)
  Joined,        // the entry sensor fired again during a walk: one more arrival to wait for
  BothEnds,      // the far sensor fired too soon to be the same person: wait for quiet
  Arrived,       // somebody reached the far sensor
  ArrivedAgain,  // more movement at the far sensor during the wait: the wait starts again
  CameBack,      // the entry sensor fired during the wait: the walk goes on
  Noted,         // a sensor fired during a walk without changing anything
  GoingDark,     // the switch-off began, at the end where the walk had started
  TimedOut,      // nobody arrived in time: all steps fade out together
  // Decided by the engine rather than the walk logic, listed with the rest:
  UnderLit,        // the sensor under the stairs fired: the steps above it light up
  UnderDark,       // no movement under the stairs for a while: those steps go dark
  ChristmasBegan,  // Christmas hours began: every step lit, movement does not matter
  ChristmasEnded,  // Christmas hours are over
  AfterDark,       // a sensor fired just after the stairs went dark: taken for interference, ignored
};

struct WalkEvent {
  WalkEventType type = WalkEventType::Started;
  End end = End::First;  // the sensor that fired, or the end a switch-off starts from
  uint8_t waitingFor = 0;  // arrivals still expected after this event
};

// What one sensor reports at this moment, see MotionSensor.
struct SensorReading {
  bool active = false;
  bool triggered = false;
  // Somebody goes on moving in front of it on dark stairs, see Engine::stillMoving(). Such a
  // sensor does not fire again, and still has to light the stairs.
  bool stillMoving = false;
};

// Decides which steps should be lit, from what the two motion sensors report.
//
// The basic walk: the sensor at one end fires, the steps come on one after another
// starting at that end, the walker reaches the sensor at the other end, and a moment
// later the steps go off one after another in the same direction, behind the walker.
//
// On top of that it keeps count. Each time the entry sensor fires again somebody else has
// stepped on (or the walker turned round); each time the far sensor fires somebody has
// left. The lights only go off when the count reaches zero.
//
// Whenever the sensors do not add up to that simple story, the controller stops guessing
// and falls back to the safe rule: keep everything lit until both sensors have been
// quiet for idleTimeoutMs, then fade out. That covers people who turn back, people who
// only pass a sensor without using the stairs, and two people walking towards each other.
class WalkController {
 public:
  static constexpr uint8_t kMaxOccupants = 4;

  void configure(const WalkTiming& timing);

  // Call often with the time and the state of both sensors. `armed` says whether a
  // trigger may start a new walk right now (it is night, the mode allows it). A walk
  // that is already under way always runs to its end.
  void update(uint32_t nowMs, SensorReading first, SensorReading last, bool armed);

  // Everything off at once and back to Idle.
  void reset();

  // Every step on at once, then wait until both sensors have been quiet for
  // idleTimeoutMs, as after two people from both ends. For stairs that were lit for
  // another reason (Christmas hours) when that reason ends: whoever is on them is not
  // left in the dark.
  void holdUntilQuiet(uint32_t nowMs);

  // One flag per step: should it be lit right now?
  const bool* lit() const { return lit_; }

  Phase phase() const { return phase_; }
  End entry() const { return entry_; }
  // +1 when the walk runs from the first step to the last, -1 the other way.
  int8_t direction() const { return entry_ == End::First ? 1 : -1; }
  uint8_t occupants() const { return occupants_; }
  // True while the current walk is in "wait until quiet" mode because the far sensor fired
  // too early to be the same person.
  bool twoWay() const { return twoWay_; }
  // True when the lights were last switched off by the idle timeout rather than by a
  // walker leaving. The picture should then fade out slowly, all steps together.
  bool timedOut() const { return timedOut_; }
  // Number of walks started so far.
  uint32_t walkCount() const { return walkCount_; }

  // What was decided during the most recent update(), in the order it happened.
  uint8_t newEventCount() const { return newEvents_; }
  const WalkEvent& newEvent(uint8_t index) const { return events_[index]; }

 private:
  // A change that runs along the stairs one step at a time.
  struct Wave {
    bool running = false;
    End from = End::First;
    uint8_t next = 0;      // how many steps it has already covered
    uint32_t dueMs = 0;    // when the next step is due
  };

  void note(WalkEventType type, End end);
  void onTrigger(End end, SensorReading sensor, uint32_t nowMs, bool armed);
  void startWalk(End end, uint32_t nowMs);
  void startSweepOff(uint32_t nowMs);
  void fadeOutAll();
  void startWave(Wave& wave, End from, uint32_t nowMs);
  void startOnWave(End from, uint32_t nowMs);
  uint8_t stepIndex(const Wave& wave) const;
  void runWave(Wave& wave, uint32_t nowMs, uint16_t intervalMs, bool value);

  WalkTiming timing_;
  bool lit_[kMaxSteps] = {};
  Phase phase_ = Phase::Idle;
  End entry_ = End::First;
  uint8_t occupants_ = 0;
  bool twoWay_ = false;
  bool timedOut_ = false;
  uint32_t walkCount_ = 0;
  uint32_t walkStartMs_ = 0;
  uint32_t lastActivityMs_ = 0;
  uint32_t exitMs_ = 0;
  Wave onWave_[2];  // one per end: steps coming on, starting at that end
  Wave offWave_;    // steps going off

  // One update() can decide at most this much: both sensors fire and a wait runs out.
  static constexpr uint8_t kMaxNewEvents = 4;
  WalkEvent events_[kMaxNewEvents];
  uint8_t newEvents_ = 0;
};

}  // namespace stairs
