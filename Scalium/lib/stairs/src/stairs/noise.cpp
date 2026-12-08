#include "stairs/noise.h"

#include <cmath>

#include "stairs/color.h"

namespace stairs {

namespace {

// Integer mixing function: every input bit affects every output bit.
uint32_t hash32(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

// Random value in 0..1 for one grid point. The coordinates wrap at kNoisePeriod.
float gridValue(int32_t ix, int32_t iy, uint32_t seed) {
  const uint32_t wrap = kNoisePeriod - 1;
  const uint32_t cell = (uint32_t(ix) & wrap) | ((uint32_t(iy) & wrap) << 8);
  return float(hash32(cell ^ hash32(seed + 0x9e3779b9U)) >> 8) * (1.0f / 16777216.0f);
}

}  // namespace

float noise2(float x, float y, uint32_t seed) {
  const float fx = std::floor(x);
  const float fy = std::floor(y);
  const int32_t ix = int32_t(fx);
  const int32_t iy = int32_t(fy);
  const float tx = smoothstep(x - fx);
  const float ty = smoothstep(y - fy);

  const float a = gridValue(ix, iy, seed);
  const float b = gridValue(ix + 1, iy, seed);
  const float c = gridValue(ix, iy + 1, seed);
  const float d = gridValue(ix + 1, iy + 1, seed);

  const float top = a + (b - a) * tx;
  const float bottom = c + (d - c) * tx;
  return top + (bottom - top) * ty;
}

}  // namespace stairs
