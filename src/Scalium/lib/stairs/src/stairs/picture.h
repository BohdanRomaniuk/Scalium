#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "stairs/effects.h"
#include "stairs/noise.h"

// What the looks that make one picture of the whole staircase are drawn with: the pictures in
// christmas_pictures.cpp and the shows in shows.cpp.
//
// They keep the rules at the top of effects.cpp: the restart of the effect clock must not show,
// so a wave makes a whole number of turns in 4096 s and a noise coordinate moves by a multiple
// of 1/16 a second.
//
// Colours are drive levels, not screen colours: an LED yellow is about 255, 150, 0.

namespace stairs {

constexpr uint32_t kEffectClockS = uint32_t(kEffectClockWrapS);

// ---- Curves. The ESP32 works out roots, sines and powers in software; these are five to ten
// times as quick, and so close that no colour is off by more than one step of 255.

STAIRS_INLINE float squared(float v) { return v * v; }

// The square root.
STAIRS_INLINE float root(float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, sizeof bits);
  bits = 0x5f1ffff9u - (bits >> 1);
  float inverse;
  std::memcpy(&inverse, &bits, sizeof inverse);
  inverse *= 0.703952253f * (2.38924456f - v * inverse * inverse);
  return v * inverse;
}
STAIRS_INLINE float length(float x, float y) { return root(x * x + y * y); }

// The direction of a point seen from the middle, in turns: 0 to the right, 1/4 up, -1/4 down.
STAIRS_INLINE float direction(float x, float y) {
  const float ax = std::fabs(x), ay = std::fabs(y);
  const bool steep = ay > ax;
  const float ratio = (steep ? ax : ay) / ((steep ? ay : ax) + 1e-9f);
  float turns = ratio * (0.125f + (1.0f - ratio) * (0.03895f + 0.01055f * ratio));
  if (steep) turns = 0.25f - turns;
  if (x < 0.0f) turns = 0.5f - turns;
  return y < 0.0f ? -turns : turns;
}

// A sine that makes one turn from one whole number to the next, and the same between 0 and 1.
STAIRS_INLINE float turn(float cycles) {
  const float v = 2.0f * wrap01(cycles) - 1.0f;
  const float bow = 4.0f * v * (std::fabs(v) - 1.0f);
  return bow * (0.775f + 0.225f * std::fabs(bow));
}
STAIRS_INLINE float wave(float cycles) { return 0.5f + 0.5f * turn(cycles); }

// e to the power of -v, for v from -4 up.
STAIRS_INLINE float fade(float v) {
  if (v > 16.0f) return 0.0f;
  const float part = v * (1.0f / 64.0f);
  float left = 1.0f - part + 0.5f * part * part;
  for (int i = 0; i < 6; ++i) left *= left;
  return left;
}
// A soft hill around 0, `size` wide to each side: like a bell, or one that really ends there.
STAIRS_INLINE float bell(float d, float size) { return fade(squared(d * (1.0f / size))); }
STAIRS_INLINE float bump(float d, float size) { return squared(clamp01(1.0f - squared(d * (1.0f / size)))); }

// 0 below `from`, 1 above `to`, soft in between.
STAIRS_INLINE float ramp(float from, float to, float v) { return smoothstep((v - from) * (1.0f / (to - from))); }
// 0 for v below nought, 1 above, soft over a stretch of this width around it.
STAIRS_INLINE float edge(float v, float width) { return smoothstep(v * (1.0f / width) + 0.5f); }

STAIRS_INLINE float larger(float a, float b) { return a > b ? a : b; }

// ---- Colours

STAIRS_INLINE Color add(Color a, Color b) {
  const float r = a.r + b.r, g = a.g + b.g, blue = a.b + b.b;
  return {r < 255.0f ? r : 255.0f, g < 255.0f ? g : 255.0f, blue < 255.0f ? blue : 255.0f};
}

// Colours at even distances, the last blending back into the first: `at` may go round for ever.
template <size_t N>
STAIRS_INLINE Color loop(const Color (&colors)[N], float at) {
  const float p = wrap01(at) * float(N);
  const size_t whole = size_t(p), i = whole < N ? whole : 0;
  return mix(colors[i], colors[i + 1 < N ? i + 1 : 0], smoothstep(p - float(whole)));
}

// Colours at even distances from 0 to 1.
template <size_t N>
STAIRS_INLINE Color blend(const Color (&colors)[N], float at) {
  const float p = clamp01(at) * float(N - 1);
  const size_t i = size_t(p) < N - 1 ? size_t(p) : N - 2;
  return mix(colors[i], colors[i + 1], p - float(i));
}

constexpr Color kNeon[] = {{255, 0, 90}, {255, 90, 0}, {190, 160, 0}, {0, 220, 60}, {0, 130, 255}, {130, 0, 255}};

// ---- Dice

STAIRS_INLINE float random01(uint32_t n) { return float(hash32(n) >> 8) * (1.0f / 16777216.0f); }

// A number for each LED of a step, by its place.
STAIRS_INLINE uint32_t bulbAt(float across, float scale) { return uint32_t((across + 1.0f) * scale + 0.5f); }

// ---- Places

// Where a step is on the staircase. y runs from 0 to 1 up the stairs. X (that of an LED is
// kHalfWidth times its place along the step) and Y are metres from the middle of the staircase
// seen from the front, so circles come out round.
struct Place {
  float y, Y;
  float half;  // half the height of the stairs, in metres
  float tall;  // 1, or more on stairs higher than 14 steps: what flies over them grows with it
};
constexpr float kHalfWidth = 0.5f;

STAIRS_INLINE Place placeOf(const FrameInfo& f, uint8_t step) {
  constexpr float kRise = 0.17f;
  const float last = f.steps > 1 ? float(f.steps - 1) : 1.0f;
  const float half = last * 0.5f * kRise + 1e-3f;
  return {float(step) / last, (float(step) - last * 0.5f) * kRise, half, half > 1.15f ? half / 1.15f : 1.0f};
}

}  // namespace stairs
