#include "stairs/sensor.h"

namespace stairs {

void MotionSensor::update(bool rawHigh, uint32_t nowMs, bool quiet) {
  triggered_ = false;
  raw_ = rawHigh;

  if (!started_) {
    // Whatever the pin shows at power-up is the starting point, not an event. A sensor
    // that is already high (it is still warming up, or someone is standing there) must
    // not light the stairs the moment the controller boots.
    started_ = true;
    fromStart_ = rawHigh;
    high_ = rawHigh;
    stableSinceMs_ = nowMs;
    highSinceMs_ = nowMs;
  }

  // stableSinceMs_ marks the last moment the pin agreed with the filtered level. Once the
  // pin has disagreed for long enough, the filtered level follows it.
  if (rawHigh == high_) {
    stableSinceMs_ = nowMs;
  } else if (nowMs - stableSinceMs_ >= (rawHigh ? (quiet ? timing_.quietOnMs : timing_.onMs) : timing_.offMs)) {
    high_ = rawHigh;
    if (high_) {
      highSinceMs_ = nowMs;
      believedAfterMs_ = uint16_t(nowMs - stableSinceMs_);
      triggered_ = true;
    } else {
      // From when the pin really went high (believedAfterMs_ before it was believed) to
      // when it really went low (stableSinceMs_).
      lastPulseMs_ = stableSinceMs_ - highSinceMs_ + believedAfterMs_;
      // Interference does not tell the hold time, nor does a pulse that began before start-up.
      if (!fromStart_ && lastPulseMs_ >= kShortestHoldMs) {
        pulses_[nextPulse_] = lastPulseMs_;
        nextPulse_ = uint8_t((nextPulse_ + 1) % kPulsesKept);
      }
      fromStart_ = false;
      stuck_ = false;
    }
    stableSinceMs_ = nowMs;
  }

  if (high_ && !stuck_ && nowMs - highSinceMs_ >= timing_.stuckMs) stuck_ = true;

  if (simulated_) {
    simulated_ = false;
    triggered_ = true;
  }

  if (triggered_) {
    lastTriggerMs_ = nowMs;
    ++triggerCount_;
  }
}

uint32_t MotionSensor::holdMs() const {
  uint32_t shortest = 0;
  for (uint32_t pulse : pulses_) {
    if (pulse != 0 && (shortest == 0 || pulse < shortest)) shortest = pulse;
  }
  return shortest > kUsualHoldMs ? shortest : kUsualHoldMs;
}

}  // namespace stairs
