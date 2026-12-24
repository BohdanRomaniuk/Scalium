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

bool withinHours(int32_t minute, int32_t start, int32_t end) {
  if (start == end) return true;
  if (start < end) return minute >= start && minute < end;
  return minute >= start || minute < end;  // over midnight
}

Engine::Engine(const EngineConfig& config) : config_(config), renderer_(config.layout) {
  for (uint16_t& ms : fadeOut_) ms = config.fadeOutMs;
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

  config_.power.supplyMa = float(settings.get(Setting::SupplyMa));

  if (settings.get(Setting::RotateEffects) == 0) effect_ = EffectId(settings.get(Setting::Effect));
  // Mode, place, shifts or the Christmas hours may have changed.
  nightCheckDue_ = true;
  sunKnown_ = false;
  sunsetMinuteDue_ = true;
  // Brightness, look, warmth or the power supply may have changed.
  shareDue_ = true;
  christmasShareDue_ = true;
}

void Engine::update(const EngineInput& input) {
  const uint32_t nowMs = input.nowMs;

  if (clockStarted_) uptimeMs_ += uint32_t(nowMs - lastNowMs_);
  clockStarted_ = true;
  lastNowMs_ = nowMs;

  if (nightCheckDue_ || nowMs - lastNightCheckMs_ >= kNightCheckEveryMs) {
    const bool settingsChanged = nightCheckDue_;
    nightCheckDue_ = false;
    lastNightCheckMs_ = nowMs;
    updateNight(input, settingsChanged);
  }

  // A test trigger works by day as well: the point of it is to see something happen.
  const bool testing = input.testFirst || input.testLast;
  if (input.testFirst) sensors_[uint8_t(SensorId::First)].simulate();
  if (input.testLast) sensors_[uint8_t(SensorId::Last)].simulate();
  if (input.testUnder) sensors_[uint8_t(SensorId::Under)].simulate();

  // While the stairs are dark and still the strip makes no interference, so the sensors
  // are believed sooner: that is when somebody waits for the first light.
  const bool quiet = renderer_.dark() && !justWentDark(nowMs);
  const bool swap = settings_.get(Setting::SwapSensors) != 0;
  sensors_[uint8_t(SensorId::First)].update(swap ? input.pinLast : input.pinFirst, nowMs, quiet);
  sensors_[uint8_t(SensorId::Last)].update(swap ? input.pinFirst : input.pinLast, nowMs, quiet);
  sensors_[uint8_t(SensorId::Under)].update(input.pinUnder, nowMs, quiet);

  const Mode mode = settings_.mode();
  const uint8_t steps = config_.layout.steps;
  if (christmasNow_ || mode == Mode::On || mode == Mode::Off) {
    // Lit all the time, or never: no walk to follow, nobody to light the way for.
    walk_.reset();
    underActive_ = false;
    for (uint8_t i = 0; i < steps; ++i) {
      lit_[i] = christmasNow_ || mode == Mode::On;
      if (lit_[i]) slowFade_[i] = false;
      fadeOut_[i] = slowFade_[i] ? config_.timeoutFadeMs : config_.fadeOutMs;
    }
    if (christmasNow_) advanceChristmas(nowMs, input.christmasStep);
    return;
  }

  // Right after the stairs have gone dark a sensor may not light them again: the strip's
  // current switching off can make a sensor wire report movement that was never there,
  // and the stairs would light up again and again on their own.
  const bool afterDark = armed_ && justWentDark(nowMs);
  const bool mayStart = armed_ && !afterDark;
  const auto reading = [&](SensorId id) {
    const MotionSensor& sensor = sensors_[uint8_t(id)];
    return SensorReading{sensor.active(), sensor.triggered(), mayStart && stillMoving(sensor, nowMs)};
  };
  walk_.update(nowMs, reading(SensorId::First), reading(SensorId::Last), mayStart || testing);
  for (uint8_t i = 0; i < walk_.newEventCount(); ++i) record(walk_.newEvent(i), afterDark);
  updateUnderStairs(nowMs, mayStart, afterDark, input.testUnder);

  for (uint8_t i = 0; i < steps; ++i) {
    const bool byWalk = walk_.lit()[i];
    const bool byUnder = underActive_ && underStep(i);
    // A walk switches its steps off one by one behind the walker. Steps that were lit only
    // for somebody under the stairs (or by the Christmas hours) fade out slowly together.
    if (byWalk) {
      slowFade_[i] = false;
    } else if (byUnder) {
      slowFade_[i] = true;
    }
    lit_[i] = byWalk || byUnder;
    fadeOut_[i] = walk_.timedOut() || slowFade_[i] ? config_.timeoutFadeMs : config_.fadeOutMs;
  }
}

// The sensor under the stairs lights the steps above it, the top ones, for as long as it
// sees movement and a while after. Walks over the stairs are not affected: a step that
// either of them wants lit is lit.
void Engine::updateUnderStairs(uint32_t nowMs, bool mayStart, bool afterDark, bool testing) {
  if (settings_.get(Setting::UnderSensor) == 0) {
    underActive_ = false;
    return;
  }
  const MotionSensor& sensor = sensors_[uint8_t(SensorId::Under)];
  if (sensor.triggered() || (mayStart && stillMoving(sensor, nowMs))) {
    if (mayStart || testing) {
      if (!underActive_) record({WalkEventType::UnderLit, config_.top, 0}, false);
      underActive_ = true;
      underLastMs_ = nowMs;
    } else {
      record({WalkEventType::Ignored, config_.top, 0}, afterDark);
    }
  }
  if (!underActive_) return;
  if (sensor.active()) underLastMs_ = nowMs;
  if (nowMs - underLastMs_ >= uint32_t(settings_.get(Setting::UnderTimeoutS)) * 1000u) {
    underActive_ = false;
    record({WalkEventType::UnderDark, config_.top, 0}, false);
  }
}

bool Engine::underStep(uint8_t step) const {
  const int32_t steps = config_.layout.steps;
  int32_t count = settings_.get(Setting::UnderSteps);
  if (count > steps) count = steps;
  return config_.top == End::Last ? int32_t(step) >= steps - count : int32_t(step) < count;
}

// True if somebody goes on moving in front of a sensor on dark stairs.
//
// A sensor fires once and then holds its output high for as long as it sees movement. If that
// once did not count (just after the stairs went dark, or by day) or was for the last walk,
// it cannot fire again while somebody keeps moving there: they would stay in the dark,
// however long they wave.
//
// That the output is high proves only that something set the sensor off within its hold time.
// So it has to stay high for a hold time after the sensors are believed again: whatever set it
// off last came after that, too late for interference from the strip going dark. How long the
// signal is altogether proves nothing, because interference can set a sensor off several times
// in a row, which makes one pulse, seconds longer than a single movement does.
bool Engine::stillMoving(const MotionSensor& sensor, uint32_t nowMs) const {
  if (!renderer_.dark()) return false;
  uint32_t forMs = sensor.activeForMs(nowMs);
  if (wentDark_) {
    const uint32_t lockMs = uint32_t(settings_.get(Setting::DarkLockMs));
    const uint32_t darkMs = nowMs - darkSinceMs_;
    const uint32_t believedMs = darkMs > lockMs ? darkMs - lockMs : 0;
    if (believedMs < forMs) forMs = believedMs;
  }
  return forMs >= sensor.holdMs() + kStillMovingMs;
}

// True for a short while (the darkLockMs setting) after the picture went completely dark.
bool Engine::justWentDark(uint32_t nowMs) const {
  const uint32_t lockMs = uint32_t(settings_.get(Setting::DarkLockMs));
  return wentDark_ && renderer_.dark() && nowMs - darkSinceMs_ < lockMs;
}

// Add a decision to the list for the web page. `afterDark`: movement it ignores was ignored
// because the stairs had only just gone dark, not because they rest.
void Engine::record(WalkEvent event, bool afterDark) {
  if (afterDark && event.type == WalkEventType::Ignored) event.type = WalkEventType::AfterDark;
  const bool counted = event.type == WalkEventType::Ignored || event.type == WalkEventType::AfterDark;
  if (counted && eventsLogged_ > 0) {
    // By day the sensors fire all the time. One line that counts them is enough, and it
    // leaves the lines of the night before in the list.
    EventRecord& newest = events_[(eventsLogged_ - 1) % kMaxEventRecords];
    if (newest.type == event.type) {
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
  slot.count = counted ? 1 : event.waitingFor;
  ++eventsLogged_;
}

// Decide whether movement may light the stairs right now, and whether it is Christmas time.
// `settingsChanged`: called because of new settings, not because time has passed.
void Engine::updateNight(const EngineInput& input, bool settingsChanged) {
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
  decideArming(input);

  // Christmas hours are local time, every day. They need the clock, and Off means off.
  const int16_t minute = clockSet_ && input.localMinute >= 0 ? input.localMinute : -1;
  if (minute < localMinute_) sunsetMinuteDue_ = true;  // past midnight: a new day, a new sunset
  localMinute_ = minute;
  christmasStart_ = int16_t(settings_.get(Setting::ChristmasStart));
  if (settings_.get(Setting::ChristmasSunset) != 0) {
    if (localMinute_ < 0) {
      sunsetMinuteDue_ = true;
    } else if (sunsetMinuteDue_) {
      sunsetMinute_ = localSunsetMinute(input.utcNow, localMinute_, settings_.latitude(), settings_.longitude());
      sunsetMinuteDue_ = false;
    }
    // Far north the sun may not set at all: then the time set on the page counts.
    if (localMinute_ >= 0 && sunsetMinute_ >= 0) christmasStart_ = sunsetMinute_;
  }
  const bool christmas = settings_.get(Setting::Christmas) != 0 && settings_.mode() != Mode::Off &&
                         localMinute_ >= 0 &&
                         withinHours(localMinute_, christmasStart_, settings_.get(Setting::ChristmasEnd));
  if (christmas && !christmasNow_) beginChristmas(input.nowMs);
  if (!christmas && christmasNow_) {
    endChristmas(input.nowMs, settingsChanged);
  } else if (settings_.get(Setting::Christmas) == 0 && christmasShown_ && !christmasLeaving_) {
    // Switched off while the steps were still lit after the end of the hours.
    leaveChristmas(input.nowMs);
  }
  christmasNow_ = christmas;
  if (christmasNow_) {
    armed_ = false;
    reason_ = ArmReason::Christmas;
  }
}

void Engine::decideArming(const EngineInput& input) {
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

void Engine::beginChristmas(uint32_t nowMs) {
  // Whatever is lit right now blends into the first look; from dark the steps simply
  // fade in with it.
  if (christmasShown_) {
    blendFromWhatShows(nowMs);
  } else {
    christmasFrom_ = effect_;
    fromBrightness_ = everydayBrightness();
  }
  christmasLeaving_ = false;
  christmasBlending_ = !renderer_.dark();
  christmasBlendMs_ = config_.christmasBlendMs;
  christmasShown_ = true;
  christmasLook_ = nextChristmasLook(christmasLook_);
  christmasLookMs_ = nowMs;
  christmasShareDue_ = true;
  walk_.reset();
  underActive_ = false;
  record({WalkEventType::ChristmasBegan, End::First, 0}, false);
}

// `byHand`: somebody has just switched it off or moved the hours, and waits to see it end.
void Engine::endChristmas(uint32_t nowMs, bool byHand) {
  record({WalkEventType::ChristmasEnded, End::First, 0}, false);
  if (armed_ && !byHand) {
    // At night the steps first stay lit until nobody has moved for a while: there may be
    // somebody on the stairs at the very minute. Then they go dark slowly, all together.
    walk_.holdUntilQuiet(nowMs);
  } else {
    leaveChristmas(nowMs);
  }
}

// The steps go dark slowly, all together, and at once. On the way the picture blends into the
// everyday look, for whatever lights the stairs before they are dark: a walk, or Always on.
void Engine::leaveChristmas(uint32_t nowMs) {
  for (bool& slow : slowFade_) slow = true;
  walk_.reset();
  blendFromWhatShows(nowMs);
  christmasLeaving_ = true;
  christmasLookMs_ = nowMs;
  christmasBlending_ = true;
  christmasBlendMs_ = config_.christmasBlendMs;
  shareDue_ = true;
}

// The next blend starts from the look that shows more now, also in the middle of a blend.
void Engine::blendFromWhatShows(uint32_t nowMs) {
  if (christmasBlend(nowMs) < 0.5f) return;
  christmasFrom_ = christmasLeaving_ ? effect_ : christmasLook_;
  fromBrightness_ = christmasLeaving_ ? everydayBrightness() : christmasBrightness();
}

// On to the next look when the current one has had its time; at once, and as far on or back as
// asked, when somebody presses a button on the page (`byHand`, 0 for nothing).
void Engine::advanceChristmas(uint32_t nowMs, int32_t byHand) {
  const uint32_t everyMs = uint32_t(settings_.get(Setting::ChristmasEveryS)) * 1000u;
  if (byHand == 0 && nowMs - christmasLookMs_ < everyMs) return;
  blendFromWhatShows(nowMs);  // a button may be pressed while a look is still coming in
  christmasLook_ = nextChristmasLook(christmasLook_, byHand != 0 ? byHand : 1);
  christmasLookMs_ = nowMs;
  christmasBlending_ = true;
  christmasBlendMs_ = byHand != 0 ? kLookByHandMs : config_.christmasBlendMs;
  christmasShareDue_ = true;
}

// How far the current look has come in: 0 not yet, 1 all there.
float Engine::christmasBlend(uint32_t nowMs) const {
  const uint32_t forMs = nowMs - christmasLookMs_;
  return christmasBlending_ && forMs < christmasBlendMs_ ? float(forMs) / float(christmasBlendMs_) : 1.0f;
}

float Engine::christmasBrightness() const {
  return float(settings_.get(Setting::ChristmasBright)) / 100.0f * christmasShare_;
}

float Engine::everydayBrightness() const {
  return float(settings_.get(Setting::Brightness)) / 100.0f * share_;
}

// How bright can the whole staircase be with the everyday look?
void Engine::updateShare(const FrameInfo& frame) {
  share_ = sustainableShare(config_.layout, effect_, frame, float(settings_.get(Setting::Brightness)) / 100.0f,
                            config_.power);
  shareDue_ = false;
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
  if (!drawnOnce_ || nowMs - lastFrameMs_ >= config_.frameMs) return true;
  // Dark stairs told to light: the first picture goes out at once, not at the next tick.
  if (renderer_.dark()) {
    for (uint8_t i = 0; i < config_.layout.steps; ++i) {
      if (lit_[i]) return true;
    }
  }
  return false;
}

bool Engine::draw(uint32_t nowMs, double effectClockS, uint8_t* rgb) {
  uint32_t elapsed = drawnOnce_ ? nowMs - lastFrameMs_ : 0;
  if (elapsed > kLongestFrameMs) elapsed = kLongestFrameMs;
  lastFrameMs_ = nowMs;

  const bool wasDark = renderer_.dark();
  chooseLook(nowMs);
  renderer_.advanceEach(lit_, elapsed, config_.fadeInMs, fadeOut_);

  const bool dark = renderer_.dark();
  if (dark && !wasDark) {
    wentDark_ = true;
    darkSinceMs_ = nowMs;
  }
  // The Christmas picture has faded out, or the everyday look has taken its place.
  if (!christmasNow_ && (dark || (christmasLeaving_ && christmasBlend(nowMs) >= 1.0f))) {
    christmasShown_ = christmasLeaving_ = false;
  }
  const bool refreshDue = !drawnOnce_ || nowMs - lastSentMs_ >= kDarkRefreshEveryMs;
  drawnOnce_ = true;
  if (dark && stripIsDark_ && !refreshDue) return false;

  FrameInfo frame;
  frame.t = float(std::fmod(effectClockS, kEffectClockWrapS));
  frame.steps = config_.layout.steps;
  frame.direction = direction_;
  frame.warmth = float(settings_.get(Setting::Warmth)) / 100.0f;
  frame.seed = seed_;

  if (christmasShown_) {
    drawChristmas(nowMs, frame, rgb);
  } else {
    // Once per lit period, and when a setting changes: decided up front so the brightness
    // does not move during a walk.
    if (shareDue_ || (wasDark && !dark)) updateShare(frame);
    renderer_.render(effect_, frame, everydayBrightness(), rgb);
  }
  power_ = limitPower(rgb, config_.layout.leds, config_.power);
  lastSentMs_ = nowMs;
  stripIsDark_ = dark;
  return true;
}

void Engine::drawChristmas(uint32_t nowMs, const FrameInfo& frame, uint8_t* rgb) {
  if (christmasLeaving_) {
    if (shareDue_) updateShare(frame);
    renderer_.render({christmasFrom_, fromBrightness_}, {effect_, everydayBrightness()},
                     smoothstep(christmasBlend(nowMs)), frame, rgb);
    return;
  }
  if (christmasShareDue_) {
    // For each look as it comes: as bright as the setting asks, or as the supply allows.
    christmasShare_ = sustainableShare(config_.layout, christmasLook_, frame,
                                       float(settings_.get(Setting::ChristmasBright)) / 100.0f, config_.power);
    christmasShareDue_ = false;
  }
  const float blend = christmasBlend(nowMs);
  if (blend >= 1.0f) christmasBlending_ = false;
  renderer_.render({christmasFrom_, fromBrightness_}, {christmasLook_, christmasBrightness()}, smoothstep(blend),
                   frame, rgb);
}

EngineState Engine::state(uint32_t nowMs) const {
  EngineState state;
  state.steps = config_.layout.steps;
  state.leds = config_.layout.leds;
  state.phase = walk_.phase();
  state.direction = walk_.direction();
  state.occupants = walk_.occupants();
  state.twoWay = walk_.twoWay();
  state.walks = walk_.walkCount();
  for (uint8_t i = 0; i < config_.layout.steps; ++i) {
    if (lit_[i]) state.litMask |= 1u << i;
  }
  state.glowing = !renderer_.dark();
  state.currentMa = power_.estimatedMa;
  if (christmasShown_ && !christmasLeaving_) {
    state.effect = christmasLook_;
    state.powerLimited = power_.limited || christmasShare_ < 1.0f;
    state.brightnessShown = christmasBrightness();
  } else {
    state.effect = effect_;
    state.powerLimited = power_.limited || share_ < 1.0f;
    state.brightnessShown = everydayBrightness();
  }
  for (uint8_t i = 0; i < kSensorCount; ++i) {
    SensorState& out = state.sensor[i];
    out.active = sensors_[i].active();
    out.raw = sensors_[i].raw();
    out.stuck = sensors_[i].stuck();
    out.triggers = sensors_[i].triggerCount();
    out.sinceTriggerS =
        out.triggers > 0 ? int32_t((nowMs - sensors_[i].lastTriggerMs()) / 1000u) : -1;
    out.lastPulseMs = sensors_[i].lastPulseMs();
  }
  state.underEnabled = settings_.get(Setting::UnderSensor) != 0;
  state.underLit = underActive_;
  state.christmas = christmasNow_;
  state.localMinute = localMinute_;
  state.christmasStart = localMinute_ >= 0 ? christmasStart_ : int16_t(-1);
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
