#include "stairs/renderer.h"

#include <cmath>
#include <cstring>

namespace stairs {

namespace {

// Share of a step's fade that has passed before its two ends start to follow the middle.
constexpr float kEndLag = 0.35f;

// Spread of rounding over neighbouring LEDs. A wanted value of 19.5 cannot be sent to the
// strip, but half of the LEDs at 19 and half at 20 looks the same from a step away. Each
// LED gets a fixed threshold in 0..1, well mixed along the strip, so nothing flickers.
float roundingThreshold(uint32_t led) {
  return float((led * 2654435769U) >> 8) * (1.0f / 16777216.0f);
}

uint8_t toByte(float value, float threshold) {
  if (value < 1.0f) return value >= 0.5f ? 1 : 0;  // no lone lit LEDs at the tail of a fade
  if (value >= 255.0f) return 255;
  return uint8_t(value + threshold);
}

}  // namespace

Layout Layout::uniform(uint8_t steps, uint16_t ledsPerStep) {
  Layout layout;
  layout.steps = steps < kMaxSteps ? steps : kMaxSteps;
  for (uint8_t i = 0; i < layout.steps; ++i) {
    layout.first[i] = uint16_t(i * ledsPerStep);
    layout.count[i] = ledsPerStep;
  }
  layout.leds = uint16_t(layout.steps * ledsPerStep);
  return layout;
}

Renderer::Renderer(const Layout& layout) : layout_(layout) {}

void Renderer::advance(const bool* lit, uint32_t elapsedMs, uint16_t fadeInMs, uint16_t fadeOutMs) {
  uint16_t fadeOut[kMaxSteps];
  for (uint16_t& ms : fadeOut) ms = fadeOutMs;
  advanceEach(lit, elapsedMs, fadeInMs, fadeOut);
}

void Renderer::advanceEach(const bool* lit, uint32_t elapsedMs, uint16_t fadeInMs, const uint16_t* fadeOutMs) {
  for (uint8_t i = 0; i < layout_.steps; ++i) {
    float level = level_[i];
    if (lit[i]) {
      level = fadeInMs == 0 ? 1.0f : level + float(elapsedMs) / float(fadeInMs);
    } else {
      level = fadeOutMs[i] == 0 ? 0.0f : level - float(elapsedMs) / float(fadeOutMs[i]);
    }
    level_[i] = clamp01(level);
  }
}

bool Renderer::dark() const {
  for (uint8_t i = 0; i < layout_.steps; ++i) {
    if (level_[i] > 0.0f) return false;
  }
  return true;
}

void Renderer::render(EffectId effect, const FrameInfo& frame, float brightness, uint8_t* rgb) const {
  render({effect, brightness}, {effect, brightness}, 0.0f, frame, rgb);
}

void Renderer::render(Look from, Look to, float blend, const FrameInfo& frame, uint8_t* rgb) const {
  blend = clamp01(blend);
  from.brightness = blend < 1.0f ? clamp01(from.brightness) : 0.0f;
  to.brightness = blend > 0.0f ? clamp01(to.brightness) : 0.0f;
  for (uint8_t step = 0; step < layout_.steps; ++step) {
    const uint16_t count = layout_.count[step];
    const uint16_t first = layout_.first[step];
    uint8_t* out = rgb + size_t(first) * 3;
    const float level = level_[step];
    if (level <= 0.0f || (from.brightness <= 0.0f && to.brightness <= 0.0f)) {
      std::memset(out, 0, size_t(count) * 3);
      continue;
    }

    for (uint16_t i = 0; i < count; ++i, out += 3) {
      const float across = count > 1 ? 2.0f * float(i) / float(count - 1) - 1.0f : 0.0f;

      // The middle of the step starts fading first, the ends join in later; all of them
      // arrive at full level together.
      const float local = (level - kEndLag * std::fabs(across)) / (1.0f - kEndLag);
      // Squaring makes the fade look even to the eye, which is far more sensitive to
      // changes at the dark end than at the bright end.
      float gain = smoothstep(local);
      gain = gain * gain;
      if (gain <= 0.0f) {
        out[0] = out[1] = out[2] = 0;
        continue;
      }

      Color color;
      if (blend <= 0.0f) {
        color = scale(effectColor(from.effect, frame, step, across), gain * from.brightness);
      } else if (blend >= 1.0f) {
        color = scale(effectColor(to.effect, frame, step, across), gain * to.brightness);
      } else {
        color = scale(mix(scale(effectColor(from.effect, frame, step, across), from.brightness),
                          scale(effectColor(to.effect, frame, step, across), to.brightness), blend),
                      gain);
      }
      const float threshold = roundingThreshold(uint32_t(first) + i);
      out[0] = toByte(color.r, threshold);
      out[1] = toByte(color.g, threshold);
      out[2] = toByte(color.b, threshold);
    }
  }
}

PowerResult limitPower(uint8_t* rgb, size_t leds, const PowerModel& model) {
  const size_t bytes = leds * 3;
  const float maPerUnit = model.ledFullMa / (3.0f * 255.0f);
  const float fixedMa = model.controllerMa + float(leds) * model.ledIdleMa;

  uint32_t sum = 0;
  for (size_t i = 0; i < bytes; ++i) sum += rgb[i];

  PowerResult result;
  const float lightMa = float(sum) * maPerUnit;
  const float budgetMa = model.supplyMa > fixedMa ? model.supplyMa - fixedMa : 0.0f;
  if (lightMa <= budgetMa) {
    result.estimatedMa = fixedMa + lightMa;
    return result;
  }

  // Scale in 16-bit fixed point and round down, so the result can only be under budget.
  const uint32_t factor = uint32_t(budgetMa / lightMa * 65536.0f);
  sum = 0;
  for (size_t i = 0; i < bytes; ++i) {
    rgb[i] = uint8_t((uint32_t(rgb[i]) * factor) >> 16);
    sum += rgb[i];
  }
  result.estimatedMa = fixedMa + float(sum) * maPerUnit;
  result.limited = true;
  return result;
}

float fullPictureMa(const Layout& layout, EffectId effect, const FrameInfo& frame, float brightness,
                    const PowerModel& model) {
  brightness = clamp01(brightness);
  float units = 0.0f;  // all colour values added up, each 0..255
  for (uint8_t step = 0; step < layout.steps; ++step) {
    const uint16_t count = layout.count[step];
    for (uint16_t i = 0; i < count; ++i) {
      const float across = count > 1 ? 2.0f * float(i) / float(count - 1) - 1.0f : 0.0f;
      const Color color = scale(effectColor(effect, frame, step, across), brightness);
      units += (color.r < 255.0f ? color.r : 255.0f) + (color.g < 255.0f ? color.g : 255.0f) +
               (color.b < 255.0f ? color.b : 255.0f);
    }
  }
  return model.controllerMa + float(layout.leds) * model.ledIdleMa +
         units * model.ledFullMa / (3.0f * 255.0f);
}

float sustainableShare(const Layout& layout, EffectId effect, const FrameInfo& frame, float brightness,
                       const PowerModel& model) {
  // A little is held back because the moving looks draw a bit more at some moments than
  // at others; limitPower() still catches whatever goes over.
  constexpr float kHeadroom = 0.97f;
  const float fixedMa = model.controllerMa + float(layout.leds) * model.ledIdleMa;
  const float lightMa = fullPictureMa(layout, effect, frame, brightness, model) - fixedMa;
  const float budgetMa = model.supplyMa > fixedMa ? model.supplyMa - fixedMa : 0.0f;
  if (lightMa <= budgetMa * kHeadroom) return 1.0f;
  return budgetMa * kHeadroom / lightMa;
}

}  // namespace stairs
