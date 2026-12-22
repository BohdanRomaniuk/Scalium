#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "shows.h"
#include "stairs/noise.h"

// What the looks in shows.cpp and redrawn.cpp are drawn with.
//
// The effect clock restarts every 4096 s and the restart must not show (see effects.cpp), so
// here too a wave makes a whole number of turns in 4096 s, and a noise coordinate moves by a
// multiple of 1/16 a second.
//
// Colours are drive levels, not screen colours: an LED yellow is about 255, 150, 0.

namespace shows {

using stairs::Color;
using stairs::FrameInfo;
using stairs::clamp01;
using stairs::hash32;
using stairs::mix;
using stairs::noise2;
using stairs::scale;
using stairs::smoothstep;

constexpr float kTau = 6.28318530718f;
constexpr uint32_t kClockS = uint32_t(stairs::kEffectClockWrapS);

constexpr Color kFlagBlue{0, 48, 255};
constexpr Color kFlagYellow{255, 150, 0};

// Where an LED is. x runs from -1 to 1 across the step and y from 0 to 1 up the stairs; X and
// Y are metres from the middle of the staircase seen from the front, so circles come out round.
struct Place {
  float x, y, X, Y;
  float half;  // half the height of the stairs, in metres
  float tall;  // 1, or more on stairs higher than 14 steps: what flies over them grows with it
};

inline Place placeOf(const FrameInfo& f, uint8_t step, float across) {
  constexpr float kRise = 0.17f, kHalfWidth = 0.5f;
  const float last = f.steps > 1 ? float(f.steps - 1) : 1.0f;
  const float half = last * 0.5f * kRise + 1e-3f;
  return {across, float(step) / last, across * kHalfWidth, (float(step) - last * 0.5f) * kRise, half,
          std::fmax(1.0f, half / 1.15f)};
}

inline float wrap01(float v) { return v - std::floor(v); }
inline float turn(float cycles) { return std::sin(kTau * wrap01(cycles)); }
inline float wave(float cycles) { return 0.5f + 0.5f * turn(cycles); }
inline float bell(float d) { return std::exp(-d * d); }
// 0 below `from`, 1 above `to`, soft in between.
inline float ramp(float from, float to, float v) { return smoothstep((v - from) / (to - from)); }

inline Color add(Color a, Color b) {
  return {std::fmin(a.r + b.r, 255.0f), std::fmin(a.g + b.g, 255.0f), std::fmin(a.b + b.b, 255.0f)};
}

// Colours at even distances, the last blending back into the first: `at` may go round for ever.
template <size_t N>
Color loop(const Color (&colors)[N], float at) {
  const float p = wrap01(at) * float(N);
  const size_t i = size_t(p) % N;
  return mix(colors[i], colors[(i + 1) % N], smoothstep(p - std::floor(p)));
}

// Colours at even distances from 0 to 1.
template <size_t N>
Color blend(const Color (&colors)[N], float at) {
  const float p = clamp01(at) * float(N - 1);
  const size_t i = size_t(p) < N - 1 ? size_t(p) : N - 2;
  return mix(colors[i], colors[i + 1], p - float(i));
}

constexpr Color kNeon[] = {{255, 0, 90}, {255, 90, 0}, {190, 160, 0}, {0, 220, 60}, {0, 130, 255}, {130, 0, 255}};

// A drawing that is alike on the left and the right: 14 rows from the top down, each with ten
// characters from the wall to the middle. 1 on a '#', 0 beside it, soft along the step.
inline float stencil(const char* const (&rows)[14], const Place& p) {
  const char* row = rows[int((1.0f - p.y) * 13.0f + 0.5f)];
  const float at = (1.0f - std::fabs(p.x)) * 9.0f;
  const int i = at < 8.0f ? int(at) : 8;
  const float here = row[i] == '#' ? 1.0f : 0.0f, next = row[i + 1] == '#' ? 1.0f : 0.0f;
  return here + (next - here) * smoothstep(at - float(i));
}

inline float random01(uint32_t n) { return float(hash32(n) >> 8) * (1.0f / 16777216.0f); }

}  // namespace shows
