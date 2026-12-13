#pragma once

#include <cstddef>
#include <cstdint>

#include "stairs/effects.h"

namespace stairs {

constexpr uint8_t kMaxSteps = 32;

// Where each step sits on the LED strip. Steps may have different lengths.
struct Layout {
  uint8_t steps = 0;
  uint16_t first[kMaxSteps] = {};  // index of the step's first LED
  uint16_t count[kMaxSteps] = {};  // number of LEDs on the step
  uint16_t leds = 0;               // LEDs in total

  // Every step has the same number of LEDs, one step after another along the strip.
  static Layout uniform(uint8_t steps, uint16_t ledsPerStep);
};

// Turns "which steps should be lit" into the colour of every LED.
//
// Each step has a level between 0 (dark) and 1 (fully lit) that glides towards its
// target, so steps never snap on or off. While a step comes on, its middle leads and
// its two ends follow, which makes the step open like a soft pool of light.
class Renderer {
 public:
  explicit Renderer(const Layout& layout);

  // Move every step's level towards its target. A fade time of 0 switches at once.
  void advance(const bool* lit, uint32_t elapsedMs, uint16_t fadeInMs, uint16_t fadeOutMs);
  // The same with a fade-out time of its own for every step.
  void advanceEach(const bool* lit, uint32_t elapsedMs, uint16_t fadeInMs, const uint16_t* fadeOutMs);

  // True when every step has reached level 0.
  bool dark() const;

  float level(uint8_t step) const { return step < layout_.steps ? level_[step] : 0.0f; }
  const Layout& layout() const { return layout_; }

  // Write the picture into `rgb`: 3 bytes (red, green, blue) for each of layout().leds LEDs.
  // `brightness` is 0..1.
  void render(EffectId effect, const FrameInfo& frame, float brightness, uint8_t* rgb) const;

  // One look blending into another: `blend` 0 shows only `from`, 1 only `to`. Each look
  // has its own brightness (0..1).
  struct Look {
    EffectId effect;
    float brightness;
  };
  void render(Look from, Look to, float blend, const FrameInfo& frame, uint8_t* rgb) const;

 private:
  Layout layout_;
  float level_[kMaxSteps] = {};
};

// How much current the strip draws, for keeping it inside what the power supply can give.
struct PowerModel {
  float supplyMa = 3000.0f;     // what the power supply may deliver in total
  float controllerMa = 150.0f;  // share of that used by the ESP32 itself
  float ledIdleMa = 1.0f;       // one LED showing black
  float ledFullMa = 55.0f;      // extra draw of one LED showing full white
};

struct PowerResult {
  float estimatedMa = 0.0f;  // total draw of the picture as it will be shown
  bool limited = false;      // true if the picture had to be dimmed to fit
};

// Estimate the current the picture needs and, if it is more than the supply allows, dim
// every LED by the same factor until it fits.
PowerResult limitPower(uint8_t* rgb, size_t leds, const PowerModel& model);

// The current the staircase would draw with every step fully lit, in mA.
float fullPictureMa(const Layout& layout, EffectId effect, const FrameInfo& frame, float brightness,
                    const PowerModel& model);

// The share of `brightness` (0..1) the supply can keep up with every step lit. Showing the
// picture at that share from the start keeps the brightness steady during a walk;
// otherwise the first steps would come on bright and dim as the others join them.
float sustainableShare(const Layout& layout, EffectId effect, const FrameInfo& frame, float brightness,
                       const PowerModel& model);

}  // namespace stairs
