#pragma once

#include <cstdint>

#include "stairs/color.h"

namespace stairs {

// The noise pattern repeats after this many units along either axis.
constexpr int kNoisePeriod = 256;

// Mixes the bits of a number: neighbouring inputs give unrelated outputs.
uint32_t hash32(uint32_t x);

// Smooth random value in 0..1 that changes gradually with x and y. Neighbouring whole
// numbers get unrelated values; everything in between is blended. `seed` selects a
// different pattern.
float noise2(float x, float y, uint32_t seed);

// The same noise for many places close together, such as the LEDs of one step: the values at
// the four whole numbers around a place are kept until a place lies outside of them.
class NoiseRow {
 public:
  explicit NoiseRow(uint32_t seed) : seed_(seed) {}

  STAIRS_INLINE float at(float x, float y) {
    const int32_t ix = wholeBelow(x), iy = wholeBelow(y);
    if (!known_ || ix != ix_ || iy != iy_) moveTo(ix, iy);
    const float tx = smoothstep(x - float(ix)), ty = smoothstep(y - float(iy));
    const float top = a_ + (b_ - a_) * tx;
    const float bottom = c_ + (d_ - c_) * tx;
    return top + (bottom - top) * ty;
  }

 private:
  void moveTo(int32_t ix, int32_t iy);

  uint32_t seed_;
  bool known_ = false;
  int32_t ix_ = 0, iy_ = 0;
  float a_ = 0.0f, b_ = 0.0f, c_ = 0.0f, d_ = 0.0f;
};

}  // namespace stairs
