// The simulator's side of the firmware: the real staircase engine (lib/stairs), compiled to
// WebAssembly and driven by the page (index.html) the way src/main.cpp drives it on the
// ESP32, with the sensors, the clock and the LED strip simulated.
//
// Every function here is called from the page. Nothing else in the firmware is changed for
// the simulator: the looks, the walks and the Christmas hours are the code the controller runs.

#include <cstdint>
#include <cstring>

#include "config.h"
#include "stairs/engine.h"
#include "stairs/shape.h"

#define SIM_EXPORT extern "C" __attribute__((visibility("default")))

namespace {

stairs::Settings settings;
stairs::Engine* engine = nullptr;
uint8_t picture[stairs::kMaxLeds * 3];

uint32_t nowMs = 0;
bool pins[stairs::kSensorCount] = {};
bool tests[stairs::kSensorCount] = {};
bool clockSet = false;
int64_t utcNow = 0;
int16_t localMinute = -1;

stairs::EngineState state;

// The same as engineConfig() in src/main.cpp.
stairs::EngineConfig engineConfig() {
  stairs::EngineConfig c;
  c.layout = stairs::layoutOf(settings);
  c.power.controllerMa = config::kControllerMa;
  c.power.ledIdleMa = config::kLedIdleMa;
  c.power.ledFullMa = config::kLedFullMa;
  c.frameMs = config::kFrameMs;
  c.fadeInMs = config::kFadeInMs;
  c.fadeOutMs = config::kFadeOutMs;
  c.timeoutFadeMs = config::kTimeoutFadeMs;
  c.christmasBlendMs = config::kChristmasBlendMs;
  c.clockGraceMs = config::kClockGraceMs;
  c.top = config::kLastStepIsTop ? stairs::End::Last : stairs::End::First;
  return c;
}

}  // namespace

// ---- Settings: the table in stairs/settings.h ----

SIM_EXPORT int sim_setting_count() { return stairs::kSettingCount; }
SIM_EXPORT const char* sim_setting_key(int i) { return stairs::settingInfo(stairs::Setting(i)).key; }
SIM_EXPORT int sim_setting_lowest(int i) { return stairs::settingInfo(stairs::Setting(i)).lowest; }
SIM_EXPORT int sim_setting_highest(int i) { return stairs::settingInfo(stairs::Setting(i)).highest; }
SIM_EXPORT int sim_setting_default(int i) { return stairs::settingInfo(stairs::Setting(i)).initial; }
SIM_EXPORT int sim_get(int i) { return settings.get(stairs::Setting(i)); }

// Like a change on the page: takes effect at once. The number of steps and of LEDs per step
// take effect at the next sim_start(), as on the controller after its restart.
SIM_EXPORT void sim_set(int i, int value) {
  settings.set(stairs::Setting(i), value);
  stairs::repairShape(settings);
  if (engine) engine->applySettings(settings);
}

// ---- Running ----

// Starts the controller: a new engine for the staircase the settings describe, time 0.
SIM_EXPORT void sim_start() {
  delete engine;
  stairs::repairShape(settings);
  engine = new stairs::Engine(engineConfig());
  engine->applySettings(settings);
  nowMs = 0;
  std::memset(picture, 0, sizeof picture);
  std::memset(tests, 0, sizeof tests);
  state = engine->state(nowMs);
}

// The clock as the controller would read it from the internet: `set` 0 for not set yet.
SIM_EXPORT void sim_clock(int set, double utcSeconds, int minuteOfDay) {
  clockSet = set != 0;
  utcNow = int64_t(utcSeconds);
  localMinute = clockSet ? int16_t(minuteOfDay) : int16_t(-1);
}

// The level of a sensor's input: 0 first step, 1 last step, 2 under the stairs.
SIM_EXPORT void sim_pin(int sensor, int high) {
  if (sensor >= 0 && sensor < stairs::kSensorCount) pins[sensor] = high != 0;
}

// A "Try it" button on the page: as if that sensor had fired.
SIM_EXPORT void sim_test(int sensor) {
  if (sensor >= 0 && sensor < stairs::kSensorCount) tests[sensor] = true;
}

// Runs the controller for `ms` milliseconds, reading the sensors every millisecond like the
// lights task. Returns 1 if the strip was sent a new picture.
SIM_EXPORT int sim_run(int ms) {
  if (!engine) sim_start();
  int sent = 0;
  for (int i = 0; i < ms; ++i) {
    ++nowMs;
    stairs::EngineInput input;
    input.nowMs = nowMs;
    input.pinFirst = pins[0];
    input.pinLast = pins[1];
    input.pinUnder = pins[2];
    input.testFirst = tests[0];
    input.testLast = tests[1];
    input.testUnder = tests[2];
    tests[0] = tests[1] = tests[2] = false;
    input.clockSet = clockSet;
    input.utcNow = utcNow;
    input.localMinute = localMinute;
    engine->update(input);
    if (engine->frameDue(nowMs) && engine->draw(nowMs, nowMs / 1000.0, picture)) sent = 1;
  }
  state = engine->state(nowMs);
  return sent;
}

// ---- What the page shows ----

SIM_EXPORT uint8_t* sim_picture() { return picture; }
SIM_EXPORT int sim_steps() { return engine ? engine->layout().steps : 0; }
SIM_EXPORT int sim_leds() { return engine ? engine->layout().leds : 0; }
SIM_EXPORT double sim_now() { return nowMs; }

SIM_EXPORT int sim_phase() { return int(state.phase); }
SIM_EXPORT int sim_effect() { return int(state.effect); }
SIM_EXPORT int sim_christmas() { return state.christmas ? 1 : 0; }
SIM_EXPORT int sim_christmas_start() { return state.christmasStart; }
SIM_EXPORT int sim_reason() { return int(state.reason); }
SIM_EXPORT int sim_armed() { return state.armed ? 1 : 0; }
SIM_EXPORT int sim_sun_down() { return state.sun.down ? 1 : 0; }
SIM_EXPORT double sim_current_ma() { return state.currentMa; }
SIM_EXPORT int sim_power_limited() { return state.powerLimited ? 1 : 0; }
SIM_EXPORT double sim_brightness_shown() { return state.brightnessShown; }
SIM_EXPORT int sim_sensor_active(int i) { return i >= 0 && i < stairs::kSensorCount && state.sensor[i].active; }
SIM_EXPORT int sim_event_count() { return state.eventCount; }
SIM_EXPORT double sim_event_at(int i) { return double(state.events[i].atMs); }
SIM_EXPORT int sim_event_type(int i) { return int(state.events[i].type); }
SIM_EXPORT int sim_event_end(int i) { return int(state.events[i].end); }

// The same names as eventName() in src/web.cpp. An event added to the firmware later comes
// out as "" until it is named here too; the page then says so instead of breaking.
SIM_EXPORT const char* sim_event_name(int type) {
  switch (stairs::WalkEventType(type)) {
    case stairs::WalkEventType::Started:        return "started";
    case stairs::WalkEventType::StillMoving:    return "still_moving";
    case stairs::WalkEventType::Ignored:        return "ignored";
    case stairs::WalkEventType::Joined:         return "joined";
    case stairs::WalkEventType::BothEnds:       return "both_ends";
    case stairs::WalkEventType::Arrived:        return "arrived";
    case stairs::WalkEventType::ArrivedAgain:   return "arrived_again";
    case stairs::WalkEventType::CameBack:       return "came_back";
    case stairs::WalkEventType::Noted:          return "noted";
    case stairs::WalkEventType::GoingDark:      return "going_dark";
    case stairs::WalkEventType::TimedOut:       return "timed_out";
    case stairs::WalkEventType::UnderLit:       return "under_lit";
    case stairs::WalkEventType::UnderDark:      return "under_dark";
    case stairs::WalkEventType::ChristmasBegan: return "christmas_began";
    case stairs::WalkEventType::ChristmasEnded: return "christmas_ended";
    case stairs::WalkEventType::AfterDark:      return "after_dark";
    default: break;
  }
  return "";
}

SIM_EXPORT int sim_effect_count() { return stairs::kEffectCount; }
SIM_EXPORT int sim_warm_look_count() { return stairs::kWarmLookCount; }
SIM_EXPORT const char* sim_effect_name(int id) { return stairs::effectName(stairs::EffectId(id)); }

// One look on its own, every step lit, for picking looks without waiting for them to come
// round: the picture is drawn with the controller's renderer and power limit.
SIM_EXPORT void sim_draw_look(int effect, double seconds, int brightnessPercent, int direction) {
  if (!engine) sim_start();
  const stairs::Layout& layout = engine->layout();
  stairs::Renderer renderer(layout);
  bool lit[stairs::kMaxSteps];
  for (bool& step : lit) step = true;
  renderer.advance(lit, 0, 0, 0);
  stairs::FrameInfo frame;
  frame.t = float(seconds - stairs::kEffectClockWrapS * int64_t(seconds / stairs::kEffectClockWrapS));
  frame.steps = layout.steps;
  frame.direction = direction < 0 ? -1 : 1;
  frame.warmth = float(settings.get(stairs::Setting::Warmth)) / 100.0f;
  frame.seed = 12345;
  stairs::PowerModel power = engineConfig().power;
  power.supplyMa = float(settings.get(stairs::Setting::SupplyMa));
  const float brightness = float(brightnessPercent) / 100.0f;
  const stairs::EffectId id = stairs::EffectId(effect);
  const float share = stairs::sustainableShare(layout, id, frame, brightness, power);
  renderer.render(id, frame, brightness * share, picture);
  const stairs::PowerResult result = stairs::limitPower(picture, layout.leds, power);
  state.currentMa = result.estimatedMa;
  state.powerLimited = result.limited || share < 1.0f;
}
