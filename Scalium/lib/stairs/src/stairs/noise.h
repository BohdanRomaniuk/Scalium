#pragma once

#include <cstdint>

namespace stairs {

// The noise pattern repeats after this many units along either axis.
constexpr int kNoisePeriod = 256;

// Mixes the bits of a number: neighbouring inputs give unrelated outputs.
uint32_t hash32(uint32_t x);

// Smooth random value in 0..1 that changes gradually with x and y. Neighbouring whole
// numbers get unrelated values; everything in between is blended. `seed` selects a
// different pattern.
float noise2(float x, float y, uint32_t seed);

}  // namespace stairs
