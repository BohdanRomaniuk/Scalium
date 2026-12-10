#include "stairs/engine.h"

#include <cmath>

namespace stairs {

namespace {

constexpr uint32_t kNightCheckEveryMs = 1000;
// A black picture is still sent this often while the stairs are dark, in case a glitch on
// the data line has left a stray LED on.
constexpr uint32_t kDarkRefreshEveryMs = 3000;
// After a hiccup in the main loop a fade continues from where it was instead of jumping.
constexpr uint32_t kLongestFrameMs = 100;

}  // namespace

Engine::Engine(const EngineConfig& config)
    : config_(config), renderer_(config.layout), fadeOutMs_(config.fadeOutMs) {
  applySettings(settings_);
}

void Engine::applySettings(const Settings& settings) {
  settings_ = settings;

  WalkTiming timing;
  timing.steps = config_.layout.steps;
  timing.onStepMs = uint16_t(settings.get(Setting::OnStepMs));
  timing.offStepMs = uint16_t(settings.get(Setting::OffStepMs));
  timing.exitDelayMs = uint32_t(settings.get(Setting::ExitDelayMs));
  timing.idleTimeoutMs = uint32_t(settings.get(Setting::IdleTimeoutS)) * 1000u;
  timing.minTraverseMs = uint32_t(settings.get(Setting::MinTraverseMs));
  timing.quickOff = settings.get(Setting::QuickOff) != 0;
  walk_.configure(timing);

  if (settings.get(Setting::RotateEffects) == 0) effect_ = EffectId(settings.get(Setting::Effect));
  // Mode, place or shifts may have changed.
  nightCheckDue_ = true;
  sunKnown_ = false;
  // Brightness, look or warmth may have changed.
  shareDue_ = true;
}

void Engine::update(const EngineInput& input) {
  const uint32_t nowMs = input.nowMs;

  if (clockStarted_) uptimeMs_ += uint32_t(nowMs - lastNowMs_);
  clockStarted_ = true;
  lastNowMs_ = nowMs;

  if (nightCheckDue_ || nowMs - lastNightCheckMs_ >= kNightCheckEveryMs) {
    nightCheckDue_ = false;
    lastNightCheckMs_ = nowMs;
    updateNight(input);
  }

  // A test trigger works by day as well: the point of it is to see something happen.
  const bool testing = input.testFirst || input.testLast;
  if (input.testFirst) sensors_[0].simulate();
  if (input.testLast) sensors_[1].simulate();

  const bool swap = settings_.get(Setting::SwapSensors) != 0;
  sensors_[0].update(swap ? input.pinLast : input.pinFirst, nowMs);
  sensors_[1].update(swap ? input.pinFirst : input.pinLast, nowMs);

  const Mode mode = settings_.mode();
  const uint8_t steps = config_.layout.steps;
  if (mode == Mode::On || mode == Mode::Off) {
    walk_.reset();
    for (uint8_t i = 0; i < steps; ++i) lit_[i] = mode == Mode::On;
    fadeOutMs_ = config_.fadeOutMs;
  } else {
    walk_.update(nowMs,
                 {sensors_[0].active(), sensors_[0].triggered()},
                 {sensors_[1].active(), sensors_[1].triggered()},
                 armed_ || testing);
    for (uint8_t i = 0; i < steps; ++i) lit_[i] = walk_.lit()[i];
    fadeOutMs_ = walk_.timedOut() ? config_.timeoutFadeMs : config_.fadeOutMs;
    for (uint8_t i = 0; i < walk_.newEventCount(); ++i) record(walk_.newEvent(i));
  }
}

// Add a decision to the list for the web page.
void Engine::record(const WalkEvent& event) {
  if (event.type == WalkEventType::Ignored && eventsLogged_ > 0) {
    // By day the sensors fire all the time. One line that counts them is enough, and it
    // leaves the lines of the night before in the list.
    EventRecord& newest = events_[(eventsLogged_ - 1) % kMaxEventRecords];
    if (newest.type == WalkEventType::Ignored) {
      newest.atMs = uptimeMs_;
      newest.end = event.end;
      if (newest.count < UINT16_MAX) ++newest.count;
      return;
    }
  }
  EventRecord& slot = events_[eventsLogged_ % kMaxEventRecords];
  slot.atMs = uptimeMs_;
  slot.type = event.type;
  slot.end = event.end;
  slot.count = event.type == WalkEventType::Ignored ? 1 : event.waitingFor;
  ++eventsLogged_;
}

// Decide whether movement may light the stairs right now.
void Engine::updateNight(const EngineInput& input) {
  clockSet_ = input.clockSet;
  if (!clockSet_) {
    sunKnown_ = false;
  } else if (!sunKnown_ || !sun_.hasPrevious || !sun_.hasNext ||
             input.utcNow < sun_.previousUtc || input.utcNow >= sun_.nextUtc) {
    // Nothing changes between one sunrise or sunset and the next, so the sums are only
    // done again once the coming one has passed (or the clock has been moved).
    sun_ = sunState(input.utcNow, settings_.latitude(), settings_.longitude(),
                    settings_.get(Setting::SunsetShiftMin) * 60,
                    settings_.get(Setting::SunriseShiftMin) * 60);
    sunKnown_ = true;
  }

  switch (settings_.mode()) {
    case Mode::Motion:
      armed_ = true;
      reason_ = ArmReason::AnyTime;
      return;
    case Mode::On:
      armed_ = false;
      reason_ = ArmReason::AlwaysOn;
      return;
    case Mode::Off:
      armed_ = false;
      reason_ = ArmReason::SwitchedOff;
      return;
    case Mode::Auto:
      break;
  }

  if (clockSet_) {
    armed_ = sun_.down;
    reason_ = sun_.down ? ArmReason::Night : ArmReason::Day;
  } else if (input.nowMs < config_.clockGraceMs && !graceOver_) {
    armed_ = false;
    reason_ = ArmReason::WaitingForClock;
  } else {
    graceOver_ = true;  // stays over when the millisecond counter wraps round
    armed_ = true;
    reason_ = ArmReason::NoClock;
  }
}

// Choose effect, direction and pattern for a lit period that starts from darkness.
void Engine::chooseLook(uint32_t nowMs) {
  const bool newWalk = walk_.walkCount() != lastWalkCount_;
  lastWalkCount_ = walk_.walkCount();
  if (!renderer_.dark()) return;

  if (settings_.mode() == Mode::On) {
    direction_ = 1;
    return;
  }
  if (!newWalk) return;
  direction_ = walk_.direction();
  seed_ = walk_.walkCount();
  if (settings_.get(Setting::RotateEffects) != 0) {
    // The moment somebody steps on is as good as a dice: no two evenings run the same.
    effect_ = nextLook(effect_, (walk_.walkCount() * 2654435761u) ^ nowMs);
  }
}

bool Engine::frameDue(uint32_t nowMs) const {
  return !drawnOnce_ || nowMs - lastFrameMs_ >= config_.frameMs;
}

bool Engine::draw(uint32_t nowMs, double effectClockS, uint8_t* rgb) {
  uint32_t elapsed = drawnOnce_ ? nowMs - lastFrameMs_ : 0;
  if (elapsed > kLongestFrameMs) elapsed = kLongestFrameMs;
  lastFrameMs_ = nowMs;

  const bool wasDark = renderer_.dark();
  chooseLook(nowMs);
  renderer_.advance(lit_, elapsed, config_.fadeInMs, fadeOutMs_);

  const bool dark = renderer_.dark();
  const bool refreshDue = !drawnOnce_ || nowMs - lastSentMs_ >= kDarkRefreshEveryMs;
  drawnOnce_ = true;
  if (dark && stripIsDark_ && !refreshDue) return false;

  FrameInfo frame;
  frame.t = float(std::fmod(effectClockS, kEffectClockWrapS));
  frame.steps = config_.layout.steps;
  frame.direction = direction_;
  frame.warmth = float(settings_.get(Setting::Warmth)) / 100.0f;
  frame.seed = seed_;

  const float brightness = float(settings_.get(Setting::Brightness)) / 100.0f;
  if (shareDue_ || (wasDark && !dark)) {
    // Once per lit period, and when a setting changes: how bright can the whole
    // staircase be? Decided up front so the brightness does not move during a walk.
    share_ = sustainableShare(config_.layout, effect_, frame, brightness, config_.power);
    shareDue_ = false;
  }
  renderer_.render(effect_, frame, brightness * share_, rgb);
  power_ = limitPower(rgb, config_.layout.leds, config_.power);
  lastSentMs_ = nowMs;
  stripIsDark_ = dark;
  return true;
}

EngineState Engine::state(uint32_t nowMs) const {
  EngineState state;
  state.phase = walk_.phase();
  state.direction = walk_.direction();
  state.occupants = walk_.occupants();
  state.twoWay = walk_.twoWay();
  state.walks = walk_.walkCount();
  for (uint8_t i = 0; i < config_.layout.steps; ++i) {
    if (lit_[i]) state.litMask |= 1u << i;
  }
  state.glowing = !renderer_.dark();
  state.effect = effect_;
  state.currentMa = power_.estimatedMa;
  state.powerLimited = power_.limited || share_ < 1.0f;
  state.brightnessShown = float(settings_.get(Setting::Brightness)) / 100.0f * share_;
  for (uint8_t i = 0; i < 2; ++i) {
    SensorState& out = state.sensor[i];
    out.active = sensors_[i].active();
    out.raw = sensors_[i].raw();
    out.stuck = sensors_[i].stuck();
    out.triggers = sensors_[i].triggerCount();
    out.sinceTriggerS =
        out.triggers > 0 ? int32_t((nowMs - sensors_[i].lastTriggerMs()) / 1000u) : -1;
    out.lastPulseMs = sensors_[i].lastPulseMs();
  }
  state.armed = armed_;
  state.reason = reason_;
  state.clockSet = clockSet_;
  state.sun = sun_;
  state.uptimeMs = uptimeMs_;
  const uint32_t kept = eventsLogged_ < kMaxEventRecords ? eventsLogged_ : kMaxEventRecords;
  for (uint32_t i = 0; i < kept; ++i) {
    state.events[i] = events_[(eventsLogged_ - 1 - i) % kMaxEventRecords];
  }
  state.eventCount = uint8_t(kept);
  return state;
}

}  // namespace stairs
