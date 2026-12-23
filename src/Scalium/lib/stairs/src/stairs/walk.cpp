#include "stairs/walk.h"

namespace stairs {

void WalkController::configure(const WalkTiming& timing) {
  timing_ = timing;
  if (timing_.steps > kMaxSteps) timing_.steps = kMaxSteps;
  if (timing_.steps == 0) timing_.steps = 1;
}

void WalkController::reset() {
  for (bool& step : lit_) step = false;
  onWave_[0].running = false;
  onWave_[1].running = false;
  offWave_.running = false;
  phase_ = Phase::Idle;
  occupants_ = 0;
  twoWay_ = false;
  timedOut_ = false;
}

void WalkController::holdUntilQuiet(uint32_t nowMs) {
  for (uint8_t i = 0; i < timing_.steps; ++i) lit_[i] = true;
  onWave_[0].running = false;
  onWave_[1].running = false;
  offWave_.running = false;
  phase_ = Phase::Active;
  occupants_ = 0;
  twoWay_ = true;  // no sensor can end it: only quiet can
  timedOut_ = false;
  walkStartMs_ = nowMs;
  lastActivityMs_ = nowMs;
}

void WalkController::note(WalkEventType type, End end) {
  if (newEvents_ < kMaxNewEvents) events_[newEvents_++] = {type, end, occupants_};
}

void WalkController::update(uint32_t nowMs, SensorReading first, SensorReading last, bool armed) {
  newEvents_ = 0;
  // Movement that goes on begins a walk just as a sensor that fires does, and nothing else.
  const bool mayBegin = armed && phase_ == Phase::Idle;
  if (first.triggered || (mayBegin && first.stillMoving)) onTrigger(End::First, first, nowMs, armed);
  if (last.triggered || (mayBegin && last.stillMoving)) onTrigger(End::Last, last, nowMs, armed);

  // All time comparisons are written as "now - then >= duration". With unsigned numbers
  // that stays correct when the millisecond counter wraps round after 49 days.
  switch (phase_) {
    case Phase::Active:
      if (first.active || last.active) lastActivityMs_ = nowMs;
      if (nowMs - lastActivityMs_ >= timing_.idleTimeoutMs) fadeOutAll();
      break;
    case Phase::ExitDelay:
      if (nowMs - exitMs_ >= timing_.exitDelayMs) startSweepOff(nowMs);
      break;
    case Phase::Idle:
    case Phase::SweepOff:
      break;
  }

  runWave(onWave_[0], nowMs, timing_.onStepMs, true);
  runWave(onWave_[1], nowMs, timing_.onStepMs, true);
  runWave(offWave_, nowMs, timing_.offStepMs, false);

  if (phase_ == Phase::SweepOff && !offWave_.running) phase_ = Phase::Idle;
}

void WalkController::onTrigger(End end, SensorReading sensor, uint32_t nowMs, bool armed) {
  switch (phase_) {
    case Phase::Idle:
    case Phase::SweepOff:
      // SweepOff: somebody arrives while the lights are going out. Light up again from
      // their end; the steps that are still lit simply stay lit.
      if (armed) {
        startWalk(end, nowMs);
        note(sensor.triggered ? WalkEventType::Started : WalkEventType::StillMoving, end);
      } else {
        note(WalkEventType::Ignored, end);
      }
      break;

    case Phase::Active:
      lastActivityMs_ = nowMs;
      if (twoWay_) {
        // Already waiting for quiet: neither sensor can end this walk, and counting
        // people no longer matters. Should any step at this end still be dark, it comes
        // on now.
        startOnWave(end, nowMs);
        note(WalkEventType::Noted, end);
      } else if (end == entry_) {
        // The entry sensor fired again: somebody else stepped on behind the first
        // walker, or the walker turned round. Either way, one more exit is needed.
        if (occupants_ < kMaxOccupants) ++occupants_;
        note(WalkEventType::Joined, end);
      } else if (nowMs - walkStartMs_ < timing_.minTraverseMs) {
        // Too soon to be the person who started this walk: somebody is coming the other
        // way, or this sensor can see the far end of the stairs. Light the stairs from
        // this end as well and wait for quiet.
        twoWay_ = true;
        startOnWave(end, nowMs);
        note(WalkEventType::BothEnds, end);
      } else if (timing_.quickOff) {
        // Somebody has reached the far end.
        if (occupants_ > 0) --occupants_;
        if (occupants_ == 0) {
          phase_ = Phase::ExitDelay;
          exitMs_ = nowMs;
        }
        note(WalkEventType::Arrived, end);
      } else {
        // Quick switch-off is turned off: the far sensor does not end the walk. Should
        // any step at its end still be dark, it comes on now.
        startOnWave(end, nowMs);
        note(WalkEventType::Noted, end);
      }
      break;

    case Phase::ExitDelay:
      if (end == entry_) {
        // A new walker steps on while everything is still lit: treat it as a fresh walk.
        phase_ = Phase::Active;
        occupants_ = 1;
        walkStartMs_ = nowMs;
        lastActivityMs_ = nowMs;
        note(WalkEventType::CameBack, end);
      } else {
        // More movement at the exit: the wait starts again.
        exitMs_ = nowMs;
        note(WalkEventType::ArrivedAgain, end);
      }
      break;
  }
}

void WalkController::startWalk(End end, uint32_t nowMs) {
  phase_ = Phase::Active;
  entry_ = end;
  occupants_ = 1;
  twoWay_ = false;
  timedOut_ = false;
  walkStartMs_ = nowMs;
  lastActivityMs_ = nowMs;
  ++walkCount_;
  offWave_.running = false;
  onWave_[uint8_t(opposite(end))].running = false;
  startOnWave(end, nowMs);
}

void WalkController::startSweepOff(uint32_t nowMs) {
  phase_ = Phase::SweepOff;
  onWave_[0].running = false;
  onWave_[1].running = false;
  // Start at the end where the walk began, so the dark follows the walker.
  startWave(offWave_, entry_, nowMs);
  note(WalkEventType::GoingDark, entry_);
}

void WalkController::fadeOutAll() {
  for (bool& step : lit_) step = false;
  onWave_[0].running = false;
  onWave_[1].running = false;
  offWave_.running = false;
  phase_ = Phase::Idle;
  occupants_ = 0;
  twoWay_ = false;
  timedOut_ = true;
  note(WalkEventType::TimedOut, entry_);
}

void WalkController::startWave(Wave& wave, End from, uint32_t nowMs) {
  wave.running = true;
  wave.from = from;
  wave.next = 0;
  wave.dueMs = nowMs;  // the first step changes at once
}

void WalkController::startOnWave(End from, uint32_t nowMs) {
  Wave& wave = onWave_[uint8_t(from)];
  startWave(wave, from, nowMs);
  // Steps at this end that are already lit need no time: begin at the first dark one, so
  // somebody arriving while the lights are going out sees them come back at once.
  while (wave.next < timing_.steps && lit_[stepIndex(wave)]) ++wave.next;
  if (wave.next >= timing_.steps) wave.running = false;
}

uint8_t WalkController::stepIndex(const Wave& wave) const {
  return wave.from == End::First ? wave.next : uint8_t(timing_.steps - 1 - wave.next);
}

void WalkController::runWave(Wave& wave, uint32_t nowMs, uint16_t intervalMs, bool value) {
  // The signed difference is "how far past the due time we are", valid across the wrap.
  while (wave.running && int32_t(nowMs - wave.dueMs) >= 0) {
    lit_[stepIndex(wave)] = value;
    wave.dueMs += intervalMs;
    if (++wave.next >= timing_.steps) wave.running = false;
  }
}

}  // namespace stairs
