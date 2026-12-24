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
  Christmas,        // Christmas hours: every step lit with the Christmas looks
};

// Somebody is moving in front of a sensor that still reports movement this much longer than
// its hold time (MotionSensor::holdMs()) after it is believed again, see Engine::stillMoving().
// It makes up for hold times that differ a little from one pulse to the next.
constexpr uint32_t kStillMovingMs = 1000;

// A Christmas look somebody asks for on the page blends in this quickly: they are waiting to
// see it.
constexpr uint16_t kLookByHandMs = 300;

// The fixed facts about one staircase: its shape, its power supply, how it fades.
struct EngineConfig {
  Layout layout;
  PowerModel power;  // power.supplyMa is replaced by the "supplyMa" setting
  uint16_t frameMs = 20;            // time between two pictures
  uint16_t fadeInMs = 150;          // a step coming on
  uint16_t fadeOutMs = 700;         // a step going off behind a walker
  uint16_t timeoutFadeMs = 2500;    // steps going off together: after a timeout, or when nobody is under the stairs any more
  uint16_t christmasBlendMs = 3000; // one Christmas look blending into the next
  // Until the clock is set nobody knows whether it is night. In Auto mode movement is
  // ignored for this long after start-up to give the clock a chance; if it is still not
  // set after that, every hour counts as night so the stairs work without internet.
  uint32_t clockGraceMs = 20000;
  // The top of the stairs. The steps lit for the sensor under the stairs are counted from
  // this end, because the space under a staircase is under its top steps.
  End top = End::Last;
};

// Everything the engine is told about the outside world.
struct EngineInput {
  uint32_t nowMs = 0;        // milliseconds since start-up; may wrap round
  bool pinFirst = false;     // level of the sensor input wired for the first step
  bool pinLast = false;      // level of the sensor input wired for the last step
  bool pinUnder = false;     // level of the input of the sensor under the stairs
  bool testFirst = false;    // true once: act as if the first-step sensor had fired
  bool testLast = false;     // true once: act as if the last-step sensor had fired
  bool testUnder = false;    // true once: act as if the sensor under the stairs had fired
  int32_t christmasStep = 0; // once: Christmas looks to move on by, or back if negative; 0 for none
  bool clockSet = false;     // whether utcNow and localMinute can be trusted
  int64_t utcNow = 0;        // seconds since 1970-01-01 00:00 UTC
  int16_t localMinute = -1;  // minutes since midnight in local time, 0..1439
};

// The motion sensors, in the order of EngineState::sensor.
enum class SensorId : uint8_t { First = 0, Last = 1, Under = 2 };
constexpr uint8_t kSensorCount = 3;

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
  uint8_t steps = 0;        // the staircase the engine was set up for
  uint16_t leds = 0;
  Phase phase = Phase::Idle;
  int8_t direction = 1;
  uint8_t occupants = 0;
  bool twoWay = false;
  uint32_t walks = 0;
  uint32_t litMask = 0;     // bit n set: step n should be lit
  bool glowing = false;     // at least one LED is on or still fading
  EffectId effect = EffectId::WarmWhite;  // the look shown, or shown last
  float currentMa = 0.0f;
  bool powerLimited = false;   // the picture is dimmer than the brightness setting asks for
  float brightnessShown = 0.0f;  // 0..1: the brightness actually used
  SensorState sensor[kSensorCount];  // see SensorId
  bool underEnabled = false;  // the sensor under the stairs is switched on
  bool underLit = false;      // the steps above it are lit for somebody under the stairs
  bool christmas = false;     // within the Christmas hours
  int16_t localMinute = -1;   // local time as the engine last saw it, -1 if not known
  int16_t christmasStart = -1;  // when the Christmas hours begin today, local minutes; -1 if not known
  bool armed = false;
  ArmReason reason = ArmReason::WaitingForClock;
  bool clockSet = false;
  SunState sun;
  uint64_t uptimeMs = 0;    // time the engine has been running; unlike nowMs it never wraps
  EventRecord events[kMaxEventRecords];  // the most recent decisions, newest first
  uint8_t eventCount = 0;
};

// True if `minute` (since midnight) lies within the daily hours from `start` up to `end`.
// Hours may run over midnight (22:00 to 02:00); a start equal to the end means all day.
bool withinHours(int32_t minute, int32_t start, int32_t end);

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
  void updateNight(const EngineInput& input, bool settingsChanged);
  void decideArming(const EngineInput& input);
  void updateUnderStairs(uint32_t nowMs, bool mayStart, bool afterDark, bool testing);
  bool underStep(uint8_t step) const;
  bool stillMoving(const MotionSensor& sensor, uint32_t nowMs) const;
  void beginChristmas(uint32_t nowMs);
  void endChristmas(uint32_t nowMs, bool byHand);
  void leaveChristmas(uint32_t nowMs);
  void blendFromWhatShows(uint32_t nowMs);
  void advanceChristmas(uint32_t nowMs, int32_t byHand);
  float christmasBlend(uint32_t nowMs) const;
  void drawChristmas(uint32_t nowMs, const FrameInfo& frame, uint8_t* rgb);
  float christmasBrightness() const;
  float everydayBrightness() const;
  void updateShare(const FrameInfo& frame);
  void chooseLook(uint32_t nowMs);
  bool justWentDark(uint32_t nowMs) const;
  void record(WalkEvent event, bool afterDark);

  EngineConfig config_;
  Settings settings_;
  MotionSensor sensors_[kSensorCount];
  WalkController walk_;
  Renderer renderer_;
  bool lit_[kMaxSteps] = {};
  uint16_t fadeOut_[kMaxSteps] = {};
  // Steps that go dark slowly, all together, rather than one by one behind a walker.
  bool slowFade_[kMaxSteps] = {};

  bool graceOver_ = false;
  uint32_t lastNightCheckMs_ = 0;
  bool nightCheckDue_ = true;
  bool armed_ = false;
  ArmReason reason_ = ArmReason::WaitingForClock;
  bool clockSet_ = false;
  SunState sun_;
  bool sunKnown_ = false;
  int16_t localMinute_ = -1;
  int16_t sunsetMinute_ = -1;      // today's sunset in local minutes, for Christmas hours from sunset
  bool sunsetMinuteDue_ = true;    // work it out again: new day, new place or new settings
  int16_t christmasStart_ = -1;    // when the Christmas hours begin today

  // Somebody under the stairs, and when the sensor there last saw movement.
  bool underActive_ = false;
  uint32_t underLastMs_ = 0;

  // The look of the current lit period. Fixed while any LED is on, so that a second
  // walker arriving does not make the picture jump.
  EffectId effect_ = EffectId::WarmWhite;
  int8_t direction_ = 1;
  uint32_t seed_ = 0;
  uint32_t lastWalkCount_ = 0;

  // Christmas hours. The looks change every few seconds, each blending into the next.
  bool christmasNow_ = false;    // within the hours
  bool christmasShown_ = false;  // the picture shows them: within the hours, and until dark after
  bool christmasLeaving_ = false;  // ... or until they have blended into the everyday look
  EffectId christmasLook_ = EffectId::WarmWhite;  // not a Christmas look yet: the first comes next
  EffectId christmasFrom_ = EffectId::WarmWhite;  // the look it is blending from
  float fromBrightness_ = 0.0f;                   // ... and the brightness that look had
  uint32_t christmasLookMs_ = 0;                  // when the current look began
  bool christmasBlending_ = false;
  uint16_t christmasBlendMs_ = 0;                 // ... and how long it takes to come in
  float christmasShare_ = 1.0f;  // share of the brightness the supply allows the current look
  bool christmasShareDue_ = true;

  // The engine's own clock: counts on where the millisecond counter it is given wraps.
  bool clockStarted_ = false;
  uint32_t lastNowMs_ = 0;
  uint64_t uptimeMs_ = 0;

  EventRecord events_[kMaxEventRecords];  // a ring; the newest is at (eventsLogged_ - 1) % size
  uint32_t eventsLogged_ = 0;

  // When the picture last went completely dark after being lit; see justWentDark().
  bool wentDark_ = false;
  uint32_t darkSinceMs_ = 0;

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
