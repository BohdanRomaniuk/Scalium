#pragma once

#include <cstdint>

namespace stairs {

// How long a sensor pin must stay high before it counts as movement. A motion sensor holds
// its output high for seconds; shorter blips are interference picked up by the sensor
// wire, for example from the LED strip's current switching on and off nearby. Any longer
// and the step under a walker's feet would light up late (see the engine tests); longer
// interference needs a fix in the wiring.
constexpr uint16_t kSensorOnMs = 100;
// The same while the stairs are dark and still. Then the strip draws no changing current
// and makes no interference, and this wait is all that stands between somebody stepping
// on and the first light, so it is kept as short as a glitch filter can be.
constexpr uint16_t kSensorQuietOnMs = 20;

// How long a sensor holds its output high after a movement (its hold time, a knob on many
// modules) is measured, see MotionSensor::holdMs(). It is never taken to be shorter than
// this, about the longest that is usual, because interference can cut a pulse short. Taken
// too long, somebody waits a little more for the light; taken too short, interference would
// pass for a person.
constexpr uint32_t kUsualHoldMs = 5000;
// A pulse shorter than this, about what the usual modules do at their minimum, is not
// measured at all: that is interference, or what it has left of a pulse.
constexpr uint32_t kShortestHoldMs = 2500;

// Cleans up the signal of one motion sensor.
//
// A motion sensor holds its output high for a few seconds each time it sees movement, and
// for as long as the movement goes on: whoever keeps moving in front of it makes one long
// pulse, not many. This class turns the raw pin level into what the rest of the program needs:
//   - triggered():   true once, at the moment the sensor starts to see movement;
//   - active():      true for as long as the sensor keeps reporting movement;
//   - activeForMs(): how long that has been, and holdMs(): how long a single movement lasts.
//
// It also protects the lights from a bad signal. Highs shorter than `onMs` are ignored
// (`quietOnMs` while the caller says the stairs are dark and still).
// A sensor that stays high for longer than `stuckMs` (broken, unplugged from ground, or
// its hold-time knob turned far up) is marked as stuck and treated as quiet until it
// goes low again, so it cannot keep the stairs lit for ever.
class MotionSensor {
 public:
  struct Timing {
    uint16_t onMs = kSensorOnMs;  // the pin must be high this long to count as movement
    uint16_t quietOnMs = kSensorQuietOnMs;  // the same while the stairs are dark and still
    uint16_t offMs = 150;         // and low this long to count as quiet again
    uint32_t stuckMs = 180000;    // high for longer than this means something is wrong
  };

  MotionSensor() = default;
  explicit MotionSensor(const Timing& timing) : timing_(timing) {}

  // Call often (every few milliseconds) with the pin level and the current time. `quiet`:
  // the stairs are dark and still, so a high can be believed sooner.
  void update(bool rawHigh, uint32_t nowMs, bool quiet = false);

  // Pretend the sensor has just seen movement. Reported by the next update().
  void simulate() { simulated_ = true; }

  bool triggered() const { return triggered_; }
  bool active() const { return high_ && !stuck_; }
  // How long the sensor has been reporting movement without a break, 0 while it is quiet. 0
  // as well for movement that was there at start-up, which counts for nothing (see update()).
  uint32_t activeForMs(uint32_t nowMs) const {
    return active() && !fromStart_ ? nowMs - highSinceMs_ + believedAfterMs_ : 0;
  }
  bool stuck() const { return stuck_; }
  bool raw() const { return raw_; }

  uint32_t triggerCount() const { return triggerCount_; }
  // Time of the most recent trigger; only meaningful when triggerCount() > 0.
  uint32_t lastTriggerMs() const { return lastTriggerMs_; }
  // How long the sensor reported movement the last time it did; 0 before that has ended
  // once. Shows what the hold-time knob on the sensor is set to.
  uint32_t lastPulseMs() const { return lastPulseMs_; }
  // The sensor's hold time, as far as it is known: how long it reports a single movement. No
  // whole pulse is shorter than that, and every so often somebody only passes by and makes one
  // that is hardly longer. So it is the shortest of the latest ones, or kUsualHoldMs if that
  // is longer.
  uint32_t holdMs() const;

 private:
  Timing timing_;
  bool started_ = false;
  bool fromStart_ = false;  // the pin has been high ever since start-up
  bool raw_ = false;
  bool high_ = false;  // level after spike filtering
  bool stuck_ = false;
  bool triggered_ = false;
  bool simulated_ = false;
  uint32_t stableSinceMs_ = 0;  // last moment the pin agreed with high_
  uint32_t highSinceMs_ = 0;
  uint16_t believedAfterMs_ = 0;  // how long the current high had to last to be believed
  uint32_t lastTriggerMs_ = 0;
  uint32_t lastPulseMs_ = 0;
  uint32_t triggerCount_ = 0;

  // How long the latest pulses were, for holdMs(); 0 where there has been none yet. Enough of
  // them for a short one to be there, few enough to follow when the knob is turned.
  static constexpr uint8_t kPulsesKept = 8;
  uint32_t pulses_[kPulsesKept] = {};
  uint8_t nextPulse_ = 0;
};

}  // namespace stairs
