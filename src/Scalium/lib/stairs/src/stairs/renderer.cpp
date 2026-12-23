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

// The LEDs of a step are drawn a stretch at a time: a step of the usual length in one go, a
// longer one in a few. `Stretch` knows where on the step each LED of one is. Steps are mostly
// alike, so what was worked out for the last one is used again.
class Stretch {
 public:
  static constexpr uint16_t kLongest = 40;

  // The stretch that begins at LED `start` of a step with `count` LEDs.
  void moveTo(uint16_t start, uint16_t count) {
    if (start == start_ && count == count_) return;
    start_ = start;
    count_ = count;
    leds_ = count - start < kLongest ? uint16_t(count - start) : kLongest;
    for (uint16_t i = 0; i < leds_; ++i) {
      across_[i] = count > 1 ? 2.0f * float(start + i) / float(count - 1) - 1.0f : 0.0f;
    }
  }
  uint16_t leds() const { return leds_; }
  float across(uint16_t i) const { return across_[i]; }
  void draw(EffectId effect, const FrameInfo& frame, uint8_t step, Color* colors) const {
    drawStep(effect, frame, step, {across_, leds_, colors});
  }

 private:
  uint16_t start_ = 0, count_ = 0, leds_ = 0;
  float across_[kLongest];
};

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
  const bool both = blend > 0.0f && blend < 1.0f;
  const Look& main = blend < 1.0f ? from : to;
  Stretch stretch;
  Color colors[Stretch::kLongest], others[Stretch::kLongest];
  for (uint8_t step = 0; step < layout_.steps; ++step) {
    const uint16_t count = layout_.count[step];
    const uint16_t first = layout_.first[step];
    uint8_t* out = rgb + size_t(first) * 3;
    const float level = level_[step];
    if (level <= 0.0f || (from.brightness <= 0.0f && to.brightness <= 0.0f)) {
      std::memset(out, 0, size_t(count) * 3);
      continue;
    }

    for (uint16_t start = 0; start < count; start += Stretch::kLongest) {
      stretch.moveTo(start, count);
      stretch.draw(main.effect, frame, step, colors);
      if (both) stretch.draw(to.effect, frame, step, others);

      for (uint16_t i = 0; i < stretch.leds(); ++i, out += 3) {
        float gain = 1.0f;
        if (level < 1.0f) {
          // The middle of the step starts fading first, the ends join in later; all of them
          // arrive at full level together.
          const float local = (level - kEndLag * std::fabs(stretch.across(i))) / (1.0f - kEndLag);
          // Squaring makes the fade look even to the eye, which is far more sensitive to
          // changes at the dark end than at the bright end.
          gain = smoothstep(local);
          gain = gain * gain;
          if (gain <= 0.0f) {
            out[0] = out[1] = out[2] = 0;
            continue;
          }
        }

        const Color color = both ? scale(mix(scale(colors[i], from.brightness), scale(others[i], to.brightness), blend), gain)
                                 : scale(colors[i], gain * main.brightness);
        const float threshold = roundingThreshold(uint32_t(first) + start + i);
        out[0] = toByte(color.r, threshold);
        out[1] = toByte(color.g, threshold);
        out[2] = toByte(color.b, threshold);
      }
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
  Stretch stretch;
  Color colors[Stretch::kLongest];
  for (uint8_t step = 0; step < layout.steps; ++step) {
    for (uint16_t start = 0; start < layout.count[step]; start += Stretch::kLongest) {
      stretch.moveTo(start, layout.count[step]);
      stretch.draw(effect, frame, step, colors);
      for (uint16_t i = 0; i < stretch.leds(); ++i) {
        const Color color = scale(colors[i], brightness);
        units += (color.r < 255.0f ? color.r : 255.0f) + (color.g < 255.0f ? color.g : 255.0f) +
                 (color.b < 255.0f ? color.b : 255.0f);
      }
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
