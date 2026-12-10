#pragma once

#include <cstdint>

#include "stairs/effects.h"
#include "stairs/renderer.h"
#include "stairs/sensor.h"
#include "stairs/settings.h"
#include "stairs/sun.h"
#include "stairs/walk.h"

namespace stairs {

// Why the stairs do, or do not, react to movement right now.
enum class ArmReason : uint8_t {
  Night,            // Auto mode, the sun is down
  Day,              // Auto mode, the sun is up
  WaitingForClock,  // Auto mode, just started, clock not set yet
  NoClock,          // Auto mode, clock never set: every hour counts as night
  AnyTime,          // Motion mode
  AlwaysOn,         // On mode
  SwitchedOff,      // Off mode
};

// The fixed facts about one staircase: its shape, its power supply, how it fades.
struct EngineConfig {
  Layout layout;
  PowerModel power;
  uint16_t frameMs = 20;          // time between two pictures
  uint16_t fadeInMs = 400;        // a step coming on
  uint16_t fadeOutMs = 700;       // a step going off behind a walker
  uint16_t timeoutFadeMs = 2500;  // all steps going off together after a timeout
  // Until the clock is set nobody knows whether it is night. In Auto mode movement is
  // ignored for this long after start-up to give the clock a chance; if it is still not
  // set after that, every hour counts as night so the stairs work without internet.
  uint32_t clockGraceMs = 20000;
};

// Everything the engine is told about the outside world.
struct EngineInput {
  uint32_t nowMs = 0;        // milliseconds since start-up; may wrap round
  bool pinFirst = false;     // level of the sensor input wired for the first step
  bool pinLast = false;      // level of the sensor input wired for the last step
  bool testFirst = false;    // true once: act as if the first-step sensor had fired
  bool testLast = false;     // true once: act as if the last-step sensor had fired
  bool clockSet = false;     // whether utcNow can be trusted
  int64_t utcNow = 0;        // seconds since 1970-01-01 00:00 UTC
};

struct SensorState {
  bool active = false;         // reporting movement (filtered)
  bool raw = false;            // level of its pin right now
  bool stuck = false;
  uint32_t triggers = 0;
  int32_t sinceTriggerS = -1;  // seconds since it last fired, -1 if it never did
  uint32_t lastPulseMs = 0;    // how long it last reported movement, 0 if not known yet
};

// One line of the list of recent decisions.
struct EventRecord {
  uint64_t atMs = 0;      // on the engine's own clock, see EngineState::uptimeMs
  WalkEventType type = WalkEventType::Started;
  End end = End::First;
  uint16_t count = 0;     // Ignored: how many times in a row; otherwise arrivals still expected
};

constexpr uint8_t kMaxEventRecords = 24;

// What the engine is doing, for display.
struct EngineState {
  Phase phase = Phase::Idle;
  int8_t direction = 1;
  uint8_t occupants = 0;
  bool twoWay = false;
  uint32_t walks = 0;
  uint32_t litMask = 0;     // bit n set: step n should be lit
  bool glowing = false;     // at least one LED is on or still fading
  EffectId effect = EffectId::WarmWhite;
  float currentMa = 0.0f;
  bool powerLimited = false;   // the picture is dimmer than the brightness setting asks for
  float brightnessShown = 0.0f;  // 0..1: the brightness actually used
  SensorState sensor[2];    // [0] at the first step, [1] at the last step
  bool armed = false;
  ArmReason reason = ArmReason::WaitingForClock;
  bool clockSet = false;
  SunState sun;
  uint64_t uptimeMs = 0;    // time the engine has been running; unlike nowMs it never wraps
  EventRecord events[kMaxEventRecords];  // the most recent decisions, newest first
  uint8_t eventCount = 0;
};

// The whole staircase in one object: sensors in, pictures out.
//
// It contains no hardware access at all. The firmware feeds it pin levels and the time
// and sends the pictures it produces to the LED strip; the tests do the same with made-up
// pin levels and look at the pictures.
class Engine {
 public:
  explicit Engine(const EngineConfig& config);

  void applySettings(const Settings& settings);

  // Read the sensors and decide which steps should be lit. Call every millisecond or so.
  void update(const EngineInput& input);

  // True when it is time for the next picture.
  bool frameDue(uint32_t nowMs) const;

  // Advance the fades and draw the next picture into `rgb` (3 bytes per LED: red, green,
  // blue). `effectClockS` is a clock in seconds that never jumps, used to animate the
  // effects. Returns false when the strip is dark and stays dark, in which case nothing
  // was drawn and nothing needs to be sent.
  bool draw(uint32_t nowMs, double effectClockS, uint8_t* rgb);

  EngineState state(uint32_t nowMs) const;
  const Layout& layout() const { return config_.layout; }

 private:
  void updateNight(const EngineInput& input);
  void chooseLook(uint32_t nowMs);
  void record(const WalkEvent& event);

  EngineConfig config_;
  Settings settings_;
  MotionSensor sensors_[2];
  WalkController walk_;
  Renderer renderer_;
  bool lit_[kMaxSteps] = {};
  uint16_t fadeOutMs_;

  bool graceOver_ = false;
  uint32_t lastNightCheckMs_ = 0;
  bool nightCheckDue_ = true;
  bool armed_ = false;
  ArmReason reason_ = ArmReason::WaitingForClock;
  bool clockSet_ = false;
  SunState sun_;
  bool sunKnown_ = false;

  // The look of the current lit period. Fixed while any LED is on, so that a second
  // walker arriving does not make the picture jump.
  EffectId effect_ = EffectId::WarmWhite;
  int8_t direction_ = 1;
  uint32_t seed_ = 0;
  uint32_t lastWalkCount_ = 0;

  // The engine's own clock: counts on where the millisecond counter it is given wraps.
  bool clockStarted_ = false;
  uint32_t lastNowMs_ = 0;
  uint64_t uptimeMs_ = 0;

  EventRecord events_[kMaxEventRecords];  // a ring; the newest is at (eventsLogged_ - 1) % size
  uint32_t eventsLogged_ = 0;

  bool drawnOnce_ = false;
  uint32_t lastFrameMs_ = 0;
  uint32_t lastSentMs_ = 0;
  bool stripIsDark_ = true;
  PowerResult power_;
  // Share of the brightness setting the power supply can sustain, see sustainableShare().
  float share_ = 1.0f;
  bool shareDue_ = true;
};

}  // namespace stairs
