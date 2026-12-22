// The looks of shows.cpp and redrawn.cpp for the simulator's page, compiled to a WebAssembly module of its own
// beside the engine's. The page hands over how far each LED has come on (all the way, or as the
// engine lights the steps on a walk); brightness and the power limit work as in the engine.

#include <cmath>
#include <cstdint>

#include "config.h"
#include "shows.h"
#include "stairs/renderer.h"
#include "stairs/shape.h"

#define SIM_EXPORT extern "C" __attribute__((visibility("default")))

namespace {

float gains[stairs::kMaxLeds];
stairs::Color colors[stairs::kMaxLeds];
uint8_t picture[stairs::kMaxLeds * 3];

// As toByte() in renderer.cpp: neighbouring LEDs round at different thresholds.
uint8_t toByte(float value, uint32_t led) {
  if (value < 1.0f) return value >= 0.5f ? 1 : 0;
  const float rounded = value + float((led * 2654435769U) >> 8) * (1.0f / 16777216.0f);
  return rounded >= 255.0f ? 255 : uint8_t(rounded);
}

}  // namespace

SIM_EXPORT int show_count() { return shows::showCount(); }
SIM_EXPORT const char* show_name(int id) { return shows::showAt(id).name; }
SIM_EXPORT const char* show_note(int id) { return shows::showAt(id).note; }
SIM_EXPORT int show_group(int id) { return int(shows::showAt(id).group); }
// The look of the controller that this one could replace, -1 for a new idea.
SIM_EXPORT int show_redraws(int id) {
  const stairs::EffectId look = shows::showAt(id).redraws;
  return look == stairs::EffectId::Count ? -1 : int(look);
}
SIM_EXPORT float* show_gains() { return gains; }  // 0..1 for each LED, filled in by the page
SIM_EXPORT uint8_t* show_picture() { return picture; }

// Draws one look into show_picture() and returns the current it draws, in mA. `direction` is the
// walker's, +1 up or -1 down; `warmth` the setting, for Warm white.
SIM_EXPORT double show_draw(int id, double seconds, int steps, int ledsPerStep, int brightnessPercent, int supplyMa,
                            int direction, int warmth) {
  if (id < 0 || id >= shows::showCount() || steps < 1 || steps > stairs::kMaxSteps || ledsPerStep < 1 ||
      steps * ledsPerStep > stairs::kMaxLeds) {
    return 0.0;
  }
  const int leds = steps * ledsPerStep;
  stairs::FrameInfo frame;
  frame.t = float(std::fmod(seconds, stairs::kEffectClockWrapS));
  frame.steps = uint8_t(steps);
  frame.direction = direction < 0 ? -1 : 1;
  frame.warmth = float(warmth) / 100.0f;
  stairs::PowerModel power;
  power.supplyMa = float(supplyMa);
  power.controllerMa = config::kControllerMa;
  power.ledIdleMa = config::kLedIdleMa;
  power.ledFullMa = config::kLedFullMa;

  float units = 0.0f;
  for (int i = 0; i < leds; ++i) {
    const float across = ledsPerStep > 1 ? 2.0f * float(i % ledsPerStep) / float(ledsPerStep - 1) - 1.0f : 0.0f;
    colors[i] = shows::showAt(id).color(frame, uint8_t(i / ledsPerStep), across);
    units += colors[i].r + colors[i].g + colors[i].b;
  }
  // As sustainableShare(): the brightness the supply can keep up with every step lit.
  float brightness = float(brightnessPercent) / 100.0f;
  const float budgetMa = std::fmax(0.0f, power.supplyMa - power.controllerMa - float(leds) * power.ledIdleMa) * 0.97f;
  const float lightMa = units * brightness * power.ledFullMa / (3.0f * 255.0f);
  if (lightMa > budgetMa) brightness *= budgetMa / lightMa;

  for (int i = 0; i < leds; ++i) {
    const stairs::Color c = stairs::scale(colors[i], brightness * stairs::clamp01(gains[i]));
    picture[i * 3] = toByte(c.r, uint32_t(i));
    picture[i * 3 + 1] = toByte(c.g, uint32_t(i));
    picture[i * 3 + 2] = toByte(c.b, uint32_t(i));
  }
  return stairs::limitPower(picture, size_t(leds), power).estimatedMa;
}
