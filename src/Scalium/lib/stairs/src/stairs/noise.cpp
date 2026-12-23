#include "stairs/noise.h"

namespace stairs {

// Integer mixing function: every input bit affects every output bit.
uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

void NoiseRow::moveTo(int32_t ix, int32_t iy) {
  const uint32_t pattern = hash32(seed_ + 0x9e3779b9U);
  // Random value in 0..1 for one grid point. The coordinates wrap at kNoisePeriod.
  auto gridValue = [pattern](int32_t x, int32_t y) {
    const uint32_t wrap = kNoisePeriod - 1;
    const uint32_t cell = (uint32_t(x) & wrap) | ((uint32_t(y) & wrap) << 8);
    return float(hash32(cell ^ pattern) >> 8) * (1.0f / 16777216.0f);
  };
  a_ = gridValue(ix, iy);
  b_ = gridValue(ix + 1, iy);
  c_ = gridValue(ix, iy + 1);
  d_ = gridValue(ix + 1, iy + 1);
  ix_ = ix;
  iy_ = iy;
  known_ = true;
}

float noise2(float x, float y, uint32_t seed) { return NoiseRow(seed).at(x, y); }

}  // namespace stairs
