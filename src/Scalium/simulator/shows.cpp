#include "shows.h"

#include <cmath>
#include <cstddef>

#include "stairs/noise.h"

// The effect clock restarts every 4096 s and the restart must not show (see effects.cpp), so
// here too a wave makes a whole number of turns in 4096 s, and a noise coordinate moves by a
// multiple of 1/16 a second.
//
// Colours are drive levels, not screen colours: an LED yellow is about 255, 150, 0.

namespace shows {

namespace {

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

Place placeOf(const FrameInfo& f, uint8_t step, float across) {
  constexpr float kRise = 0.17f, kHalfWidth = 0.5f;
  const float last = f.steps > 1 ? float(f.steps - 1) : 1.0f;
  const float half = last * 0.5f * kRise + 1e-3f;
  return {across, float(step) / last, across * kHalfWidth, (float(step) - last * 0.5f) * kRise, half,
          std::fmax(1.0f, half / 1.15f)};
}

float wrap01(float v) { return v - std::floor(v); }
float turn(float cycles) { return std::sin(kTau * wrap01(cycles)); }
float wave(float cycles) { return 0.5f + 0.5f * turn(cycles); }
float bell(float d) { return std::exp(-d * d); }
// 0 below `from`, 1 above `to`, soft in between.
float ramp(float from, float to, float v) { return smoothstep((v - from) / (to - from)); }

Color add(Color a, Color b) {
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

float random01(uint32_t n) { return float(hash32(n) >> 8) * (1.0f / 16777216.0f); }

// ---------------------------------------------------------------- Ukraine

Color ukrainianFlag(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float seam = 0.5f + 0.035f * turn(p.x * 0.4f - f.t / 8.0f);
  const float fold = turn(p.x * 0.55f + p.y * 0.6f - f.t / 8.0f);
  const float small = turn(p.x * 1.1f - p.y * 0.4f - f.t * 3.0f / 16.0f);
  return scale(mix(kFlagYellow, kFlagBlue, ramp(-0.05f, 0.05f, p.y - seam)), 0.76f + 0.18f * fold + 0.06f * small);
}

Color blueYellowTide(const FrameInfo& f, uint8_t step, float across) {
  static const Color colors[] = {{0, 30, 220}, {0, 48, 255}, {20, 120, 255}, {255, 190, 70},
                                 {255, 150, 0}, {255, 120, 0}, {255, 190, 70}, {20, 120, 255}};
  const Place p = placeOf(f, step, across);
  return loop(colors, p.y * 0.85f + 0.05f * turn(p.x * 0.3f + f.t / 16.0f) - f.t / 32.0f);
}

Color wheatAndSky(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float sway = 0.12f * turn(f.t / 8.0f + p.y * 0.7f);
  const float ears = noise2((p.x + sway * p.y * 2.0f) * 7.0f, float(step) * 0.9f, 31);
  const float gust = wave(p.x * 0.35f + p.y * 0.8f - f.t / 8.0f);
  const Color wheat = scale(mix({255, 95, 0}, {255, 175, 30}, 0.65f * ears + 0.35f * gust), 0.62f + 0.38f * gust);
  const Color sky = mix({70, 150, 255}, {0, 40, 230}, ramp(0.45f, 1.0f, p.y));
  const float cloud = noise2(p.x * 1.3f - f.t / 16.0f, float(step) * 0.62f, 32);
  const Color air = mix(sky, {200, 200, 220}, 0.75f * ramp(0.52f, 0.85f, cloud) * ramp(0.5f, 0.65f, p.y));
  return mix(wheat, air, ramp(0.40f, 0.52f, p.y + 0.02f * turn(p.x * 0.5f - f.t / 8.0f)));
}

Color carpathians(const FrameInfo& f, uint8_t step, float across) {
  static const Color dawn[] = {{255, 130, 20}, {255, 70, 50}, {190, 30, 130}, {50, 30, 210}, {10, 30, 170}};
  const Place p = placeOf(f, step, across);
  const float glow = 0.08f * turn(f.t / 64.0f);
  Color color = blend(dawn, (p.y - 0.42f) / 0.58f + glow);
  color = add(color, scale({200, 90, 10}, bell(std::hypot(p.X - 0.18f, p.Y - 0.12f - glow) / 0.2f)));
  struct Ridge { float height, rough, at; Color color; };
  static const Ridge ridges[] = {{0.56f, 0.10f, 0.1f, {70, 30, 190}}, {0.40f, 0.09f, 0.47f, {0, 80, 150}},
                                 {0.24f, 0.08f, 0.8f, {0, 105, 45}}, {0.09f, 0.05f, 0.3f, {6, 70, 8}}};
  for (const Ridge& r : ridges) {
    const float top = r.height + r.rough * (0.65f * turn(p.x * 0.45f + r.at) + 0.35f * turn(p.x * 1.15f + r.at * 3.0f));
    // Mist lies in the valley in front of every ridge and drifts.
    const float mist = noise2(p.x * 1.4f + f.t / 16.0f, r.at * 40.0f + f.t / 16.0f, 33) * ramp(0.02f, 0.20f, top - p.y);
    color = mix(color, mix(r.color, {150, 110, 150}, 0.55f * mist), ramp(-0.035f, 0.035f, top - p.y));
  }
  return color;
}

// An embroidered band. One character is a third of a hand wide and one step high; the pattern
// is mirrored in the middle and climbs the stairs.
Color vyshyvanka(const FrameInfo& f, uint8_t step, float across) {
  static const char* const rows[] = {
      "R..B..R", ".R...R.", "B.R.R.B", "...R...", "..RBR..", ".RB.BR.", "RB.R.BR", ".RB.BR.", "..RBR..", "...R...",
      "B.R.R.B", ".R...R."};
  constexpr int kRows = int(sizeof(rows) / sizeof(rows[0]));
  auto stitch = [&](int row, int column) -> Color {
    const char c = rows[((row % kRows) + kRows) % kRows][column < 0 ? 0 : (column > 6 ? 6 : column)];
    return c == 'R' ? Color{255, 0, 6} : c == 'B' ? Color{20, 10, 95} : Color{205, 150, 92};
  };
  const float at = std::fabs(across) * 6.49f;
  const int column = int(at);
  const float side = ramp(0.36f, 0.64f, at - float(column));
  const float climb = float(step) + 24.0f - wrap01(f.t / 64.0f) * 12.0f;
  const int row = int(climb);
  const float up = smoothstep(climb - float(row));
  return mix(mix(stitch(row, column), stitch(row, column + 1), side),
             mix(stitch(row + 1, column), stitch(row + 1, column + 1), side), up);
}

Color sunflower(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({30, 110, 255}, {0, 40, 220}, p.y);
  const float nod = 0.035f * turn(f.t / 16.0f);
  const float cy = p.half * 0.32f, below = cy - p.Y;
  const Color green{10, 130, 10};
  color = mix(color, green, ramp(0.085f, 0.025f, std::fabs(p.X - nod * clamp01(1.0f - below))) * ramp(0.0f, 0.1f, below));
  for (int side = -1; side <= 1; side += 2) {
    const float leafY = -p.half * (side < 0 ? 0.42f : 0.66f);
    const float a = (p.X * float(side) - 0.20f) / 0.19f, b = (p.Y - leafY - 0.4f * (p.X * float(side) - 0.2f)) / 0.12f;
    color = mix(color, {25, 170, 12}, ramp(1.25f, 0.75f, std::sqrt(a * a + b * b)));
  }
  const float dx = p.X - nod, dy = p.Y - cy, r = std::hypot(dx, dy), angle = std::atan2(dy, dx) / kTau;
  const float petal = wave(angle * 11.0f + f.t / 16.0f);
  const Color yellow = mix({255, 95, 0}, {255, 170, 0}, petal);
  color = mix(color, yellow, ramp(0.05f, -0.05f, r - (0.36f + 0.10f * petal)));
  const Color seeds = mix({80, 20, 0}, {170, 60, 0}, wave(r * 14.0f) * 0.6f + 0.4f * wave(angle * 9.0f) * ramp(0.02f, 0.14f, r));
  return mix(color, seeds, ramp(0.23f, 0.16f, r));
}

Color blueGoldBraid(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({12, 8, 100}, {100, 14, 50}, wave(p.y * 0.5f + f.t / 32.0f));
  const float at = p.y * 1.4f - f.t / 32.0f;
  // Two ribbons winding round each other: whichever is in front is drawn last.
  const float depth = turn(at + 0.25f);
  for (int n = 0; n < 2; ++n) {
    const bool blue = (n == 0) == (depth < 0.0f);
    const float sign = blue ? 1.0f : -1.0f;
    const float off = p.x - sign * 0.58f * turn(at);
    const float shine = 0.72f + 0.28f * sign * depth;
    const float gleam = bell(off / 0.16f);
    const Color ribbon = blue ? mix(kFlagBlue, {60, 140, 255}, gleam) : mix({255, 125, 0}, {255, 185, 50}, gleam);
    color = mix(color, scale(ribbon, shine), ramp(0.44f, 0.10f, std::fabs(off)));
  }
  return color;
}

// ---------------------------------------------------------------- gradients over all the stairs

// The sun climbs over the stairs, sets, and the moon follows: a day in 128 s.
Color dayAndNight(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  static const Color low[] = {{255, 90, 20}, {90, 170, 255}, {70, 160, 255}, {255, 80, 10}, {70, 10, 110}, {30, 10, 90}};
  static const Color high[] = {{60, 40, 190}, {0, 80, 255}, {0, 70, 255}, {110, 20, 150}, {6, 6, 85}, {4, 10, 80}};
  const float day = wrap01(f.t / 128.0f);
  Color color = mix(loop(low, day), loop(high, day), smoothstep(p.y));
  const float night = ramp(0.15f, 0.7f, -turn(day + 0.04f));
  if (random01(uint32_t(step) * 977u + uint32_t(std::lround((across + 1.0f) * 300.0f))) > 0.93f) {
    color = mix(color, {190, 190, 255}, night * (0.35f + 0.35f * wave(f.t / 8.0f + across * 3.7f)));
  }
  for (int moon = 0; moon < 2; ++moon) {
    const float a = kTau * wrap01(day + (moon ? 0.5f : 0.0f));
    const float r = std::hypot(p.X + 0.27f * std::cos(a), p.Y - (p.half + 0.35f) * (1.45f * std::sin(a) - 0.75f)) / p.tall;
    const Color body = moon ? Color{190, 200, 255} : Color{255, 175, 40};
    color = mix(color, body, 0.45f * bell(r / 0.42f));
    color = mix(color, body, ramp(0.36f, 0.08f, r));
  }
  return color;
}

Color cottonCandy(const FrameInfo& f, uint8_t step, float across) {
  static const Color colors[] = {{255, 50, 110}, {255, 110, 60}, {255, 60, 150}, {130, 60, 255}, {30, 130, 255}, {120, 80, 255}};
  const Place p = placeOf(f, step, across);
  const float puff = noise2(p.x * 0.9f + f.t / 16.0f, float(step) * 0.4f, 41) - 0.5f;
  return loop(colors, p.y * 0.7f + p.x * 0.12f + 0.35f * puff - f.t / 32.0f);
}

Color peacock(const FrameInfo& f, uint8_t step, float across) {
  static const Color colors[] = {{0, 130, 140}, {0, 190, 60}, {190, 150, 0}, {0, 150, 90}, {0, 60, 230}, {90, 0, 210}};
  const Place p = placeOf(f, step, across);
  const float eye = wave(p.y * 3.0f - std::fabs(p.x) * 0.6f - f.t / 16.0f);
  return scale(loop(colors, p.y * 0.8f - std::fabs(p.x) * 0.22f - f.t / 32.0f), 0.62f + 0.38f * eye);
}

Color oceanDepth(const FrameInfo& f, uint8_t step, float across) {
  static const Color water[] = {{4, 0, 80}, {0, 24, 150}, {0, 80, 190}, {0, 160, 170}, {60, 230, 170}};
  const Place p = placeOf(f, step, across);
  const float bend = noise2(p.x * 1.1f + f.t / 16.0f, float(step) * 0.5f, 42);
  const float net = noise2(p.x * 2.4f + bend * 1.5f - f.t / 16.0f, float(step) * 0.75f + f.t * 0.125f, 43);
  const float light = 1.0f - ramp(0.0f, 0.22f, std::fabs(net - 0.5f));
  const float ray = wave(p.x * 0.8f + p.y * 0.35f + 0.15f * turn(f.t / 32.0f));
  return add(blend(water, p.y + 0.04f * turn(f.t / 16.0f + p.x * 0.4f)),
             scale({60, 170, 150}, p.y * (0.5f * light + 0.35f * ray * ray)));
}

Color fireAndIce(const FrameInfo& f, uint8_t step, float across) {
  static const Color fire[] = {{255, 140, 20}, {255, 70, 0}, {225, 14, 0}};
  static const Color ice[] = {{120, 190, 255}, {0, 110, 255}, {0, 30, 190}};
  const Place p = placeOf(f, step, across);
  const float flicker = noise2(p.x * 1.6f, float(step) * 0.55f - f.t * 0.25f, 44);
  const float frost = noise2(p.x * 2.2f + f.t / 16.0f, float(step) * 0.8f, 45);
  const float front = 0.5f + 0.14f * turn(f.t / 32.0f) + 0.16f * (noise2(p.x * 1.4f + 9.0f, f.t * 0.0625f, 46) - 0.5f);
  const Color warm = blend(fire, p.y / 0.55f + 0.7f * (flicker - 0.5f));
  const Color cold = blend(ice, (1.0f - p.y) / -0.6f + 1.15f + 0.6f * (frost - 0.5f));
  const Color both = mix(warm, cold, ramp(-0.08f, 0.08f, p.y - front));
  return add(both, scale({120, 60, 130}, bell((p.y - front) / 0.07f)));
}

Color soapBubble(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float a = noise2(p.x * 0.8f + f.t / 16.0f, float(step) * 0.33f, 47);
  const float b = noise2(p.x * 1.1f + a * 1.6f, float(step) * 0.45f - f.t / 16.0f, 48);
  const float film = 0.8f * b + 0.35f * a + p.y * 0.45f - f.t / 128.0f;
  auto band = [&](float shift) { const float w = wave(film + shift); return 18.0f + 232.0f * w * w; };
  return {band(0.0f), 0.75f * band(0.33f), band(0.62f)};
}

// One colour pours up over the one before it, a new one every 16 s.
Color colourPour(const FrameInfo& f, uint8_t step, float across) {
  static const Color colors[] = {{0, 48, 255}, {255, 140, 0}, {220, 0, 90}, {0, 190, 120},
                                 {130, 0, 255}, {255, 60, 0}, {0, 170, 220}, {190, 0, 200}};
  constexpr uint32_t kColors = sizeof(colors) / sizeof(colors[0]);  // 256 pours a clock: must divide it
  static_assert(kClockS / 16 % kColors == 0, "the colours must come out even when the clock restarts");
  const Place p = placeOf(f, step, across);
  const float pour = f.t / 16.0f;
  const uint32_t n = uint32_t(pour);
  const float front = -0.2f + 1.4f * wrap01(pour) + 0.06f * turn(p.x * 0.5f);
  return mix(colors[(n + 1) % kColors], colors[n % kColors], ramp(front - 0.14f, front + 0.14f, p.y));
}

// A rainbow ribbon wound round the stairs like a garland round a tree.
Color rainbowGarland(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float along = p.y * 1.1f + p.x * 0.16f;
  const float wind = wave(p.y * 4.0f + p.x * 0.45f - f.t / 16.0f);
  return scale(loop(kNeon, along - f.t / 32.0f), 0.42f + 0.58f * smoothstep(wind));
}

Color retroSun(const FrameInfo& f, uint8_t step, float across) {
  static const Color sky[] = {{255, 0, 80}, {190, 0, 150}, {70, 0, 190}, {20, 0, 120}};
  const Place p = placeOf(f, step, across);
  const float horizon = -p.half * 0.30f, up = p.Y - horizon;
  Color color = blend(sky, up / (p.half - horizon));
  const float cy = 0.50f, r = std::hypot(p.X, up - cy);
  const Color sun = mix({255, 0, 90}, {255, 170, 0}, ramp(0.0f, 0.95f, up));
  // Dark bars sink through the lower half of the sun.
  const float bars = ramp(0.45f, 0.9f, wave(up / 0.36f + f.t / 16.0f)) * ramp(0.75f, 0.25f, up);
  color = mix(color, mix(sun, {90, 0, 130}, 0.85f * bars), ramp(0.04f, -0.04f, r - 0.44f));
  // The neon floor in front: lines that come towards the foot of the stairs.
  const float depth = clamp01(-up / (p.half + horizon));
  const float lines = wave(2.6f * std::sqrt(depth) - f.t / 16.0f);
  const float rays = wave(p.x * 2.2f / (0.45f + depth) + 0.25f);
  const Color ground = mix({40, 0, 110}, {0, 170, 255}, clamp01(0.75f * ramp(0.55f, 1.0f, lines) + 0.6f * ramp(0.75f, 1.0f, rays)));
  return mix(color, ground, ramp(0.04f, -0.06f, up));
}

// ---------------------------------------------------------------- light shows

Color plasma(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float cx = p.X + 0.3f * turn(f.t / 64.0f), cy = p.Y + 0.6f * turn(f.t / 128.0f + 0.25f);
  const float v = turn(p.X * 0.9f + f.t / 64.0f) + turn(p.Y * 0.6f - f.t / 32.0f) + turn((p.X + p.Y) * 0.45f + f.t / 64.0f) +
                  turn(std::sqrt(cx * cx + cy * cy + 0.05f) * 0.9f - f.t / 64.0f);
  return loop(kNeon, v * 0.125f + f.t / 128.0f);
}

Color neonTunnel(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // Frames of the staircase's own shape, coming out of its middle.
  const float a = p.x * p.x, b = (p.Y / p.half) * (p.Y / p.half);
  const float d = std::sqrt(std::sqrt(a * a + b * b));
  const float frame = wave(d * 3.2f - f.t / 8.0f);
  return scale(loop(kNeon, d * 0.7f - f.t / 32.0f), 0.40f + 0.60f * frame * frame);
}

Color kaleidoscope(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float r = std::sqrt(p.X * p.X + p.Y * p.Y + 0.004f);
  const float angle = std::atan2(p.Y, p.X) / kTau + f.t / 128.0f;
  const float mirror = std::fabs(wrap01(angle * 6.0f) - 0.5f) * 2.0f;  // six mirrored wedges
  const float glass = wave(r * 1.6f + mirror * 0.45f - f.t / 16.0f), cut = wave(r * 2.3f - mirror * 0.8f + f.t / 32.0f);
  return scale(loop(kNeon, r * 0.55f + mirror * 0.28f - f.t / 64.0f), 0.38f + 0.62f * smoothstep(0.55f * glass + 0.45f * cut));
}

Color galaxy(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float X = p.X * 1.5f, r = std::sqrt(X * X + p.Y * p.Y + 0.003f);  // seen a little from the side
  const float arm = wave(2.0f * std::atan2(p.Y, X) / kTau - 0.75f * std::log(r) + f.t / 32.0f);
  Color color = mix({10, 0, 62}, {0, 14, 80}, wave(p.y * 0.7f + f.t / 64.0f));
  color = mix(color, mix({255, 40, 150}, {40, 60, 255}, ramp(0.15f, 0.95f, r)), arm * arm * ramp(1.35f, 0.35f, r));
  color = mix(color, {255, 185, 105}, bell(r / 0.24f));
  const uint32_t star = uint32_t(step) * 1319u + uint32_t(std::lround((across + 1.0f) * 300.0f));
  if (random01(star) > 0.94f) color = mix(color, {210, 215, 255}, 0.6f * wave(f.t / 8.0f + random01(star + 7u)));
  return color;
}

Color comets(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({30, 0, 85}, {0, 10, 70}, p.y);
  constexpr uint32_t kComets = 5, kPasses = 200;  // passes in one round of the effect clock, 20.48 s each
  for (uint32_t n = 0; n < kComets; ++n) {
    const float pass = f.t * (float(kPasses) / float(kClockS)) + float(n) / float(kComets);
    const uint32_t dice = hash32(n * 131u + uint32_t(pass) % kPasses * 7919u);
    const float head = 1.4f - 2.2f * wrap01(pass), above = p.y - head;
    const float lane = float(dice & 255u) / 255.0f * 1.5f - 0.55f;
    const float off = (p.x - lane + above * 0.5f) / 0.24f;
    const float tail = (above < 0.0f ? ramp(-0.36f, 0.0f, above) : std::exp(-above * 3.2f)) * ramp(1.0f, 0.82f, wrap01(pass));
    const Color hue = loop(kNeon, float(dice >> 24) / 255.0f);
    color = add(color, scale(mix(hue, {235, 190, 150}, bell(above / 0.22f) * 0.45f), 0.82f * tail * bell(off)));
  }
  return color;
}

Color slowFireworks(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({40, 0, 70}, {0, 6, 75}, p.y);
  constexpr uint32_t kBursts = 4, kLifeS = 16;
  for (uint32_t n = 0; n < kBursts; ++n) {
    const float life = f.t / float(kLifeS) + float(n) / float(kBursts);
    const float age = wrap01(life);
    const uint32_t dice = hash32(n * 577u + uint32_t(life) % (kClockS / kLifeS) * 6151u);
    const float cx = (float(dice & 255u) / 255.0f - 0.5f) * 0.7f;
    const float cy = p.half * (float((dice >> 8) & 255u) / 255.0f * 1.5f - 0.6f);
    const float dy = p.Y - cy + 0.18f * age * age, dx = p.X - cx, r = std::sqrt(dx * dx + dy * dy + 1e-4f);
    const float size = 0.05f + 0.55f * age, rays = 0.65f + 0.35f * turn(std::atan2(dy, dx) / kTau * 10.0f) * ramp(0.05f, 0.25f, r);
    const float shine = ramp(0.0f, 0.22f, age) * ramp(1.0f, 0.45f, age);
    const Color hue = loop(kNeon, float(dice >> 24) / 255.0f);
    color = add(color, scale(hue, shine * rays * bell((r - size) / 0.19f)));
    color = add(color, scale({230, 170, 110}, 0.45f * shine * bell(r / 0.18f) * ramp(0.6f, 0.2f, age)));
  }
  return color;
}

Color fireflies(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float leaves = noise2(p.x * 1.8f, float(step) * 0.7f + f.t / 16.0f, 51);
  Color color = mix(mix({0, 62, 16}, {0, 52, 62}, p.y), {10, 95, 20}, 0.6f * leaves);
  for (uint32_t n = 0; n < 12; ++n) {
    const float own = random01(n + 90u);
    const float X = 0.43f * turn(f.t * float(1 + n % 2) / 256.0f + own * 7.0f);
    const float Y = p.half * (0.75f * turn(f.t / 128.0f + own * 13.0f) + 0.25f * turn(f.t / 64.0f + own * 29.0f));
    const float glow = ramp(0.25f, 0.95f, wave(f.t * (n % 2 ? 1.0f / 16.0f : 5.0f / 64.0f) + own));
    color = mix(color, {225, 205, 30}, glow * bell((p.X - X) / 0.10f) * bell((p.Y - Y) / (0.18f * p.tall)));
  }
  return color;
}

// The tree's fairy lights, each bulb in the colour of its place in a gradient.
Color jewelSparkle(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float at = p.y * 0.8f + p.x * 0.1f - f.t / 64.0f;
  const uint32_t bulb = hash32(uint32_t(step) * 4099u + uint32_t(std::lround((across + 1.0f) * 512.0f)));
  constexpr uint32_t kGlows = 640;  // glows of 6.4 s in one round of the effect clock
  const float phase = f.t * (float(kGlows) / float(kClockS)) + float(bulb >> 8) * (1.0f / 16777216.0f);
  const uint32_t dice = hash32(bulb ^ (uint32_t(phase) % kGlows * 0x9E3779B9u));
  const float rise = std::sin(0.5f * kTau * wrap01(phase));
  const Color color = loop(kNeon, at);
  return mix(scale(color, 0.40f), dice % 5u < 2u ? mix(color, {255, 200, 140}, 0.55f) : color, dice % 5u < 3u ? rise * rise : 0.0f);
}

Color snowfall(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({30, 60, 190}, {12, 6, 105}, p.y);
  constexpr uint32_t kFlakes = 22, kFalls = 160;  // falls in one round of the effect clock, 25.6 s each
  for (uint32_t n = 0; n < kFlakes; ++n) {
    const float fall = f.t * (float(kFalls) / float(kClockS)) + float(n) / float(kFlakes);
    const uint32_t dice = hash32(n * 251u + uint32_t(fall) % kFalls * 9173u);
    const float x = float(dice & 1023u) / 512.0f - 1.0f + 0.10f * turn(f.t / 16.0f + float(dice >> 20) / 4096.0f);
    const float size = 0.8f + 0.5f * float((dice >> 10) & 255u) / 255.0f;
    color = mix(color, {215, 215, 225}, bell((p.x - x) / (0.13f * size)) * bell((p.y - 1.2f + 1.4f * wrap01(fall)) / 0.08f));
  }
  const float drift = 0.13f + 0.04f * turn(p.x * 0.4f + 0.1f);
  return mix(color, {185, 195, 215}, 0.85f * ramp(0.05f, -0.05f, p.y - drift));
}

Color equaliser(const FrameInfo& f, uint8_t step, float across) {
  static const Color levels[] = {{0, 90, 255}, {0, 210, 90}, {170, 170, 0}, {255, 60, 0}, {255, 0, 80}};
  const Place p = placeOf(f, step, across);
  constexpr float kBars = 6.0f;
  const float at = (p.x + 1.0f) * 0.4999f * kBars, bar = std::floor(at), inside = std::fabs(at - bar - 0.5f) * 2.0f;
  const float height = 0.12f + 0.95f * noise2(f.t * 0.0625f, bar * 1.37f + 0.5f, 54);
  const float lit = ramp(0.13f, -0.13f, p.y - height) * ramp(1.0f, 0.72f, inside);
  return mix({10, 0, 68}, blend(levels, p.y), lit);
}

Color waterfall(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float wide = noise2(p.x * 3.0f, float(step) * 0.42f + f.t * 0.25f, 55);
  const float thin = noise2(p.x * 8.0f, float(step) * 0.30f + f.t * 0.375f, 56);
  const float foam = ramp(0.25f, 0.0f, p.y) * (0.45f + 0.55f * noise2(p.x * 2.5f + f.t * 0.25f, float(step) - f.t * 0.125f, 57));
  const Color water = mix({0, 40, 170}, {70, 190, 240}, ramp(0.2f, 0.85f, 0.6f * wide + 0.4f * thin));
  return mix(water, {200, 215, 230}, 0.85f * foam);
}

Color beatingHeart(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float beat = 0.5f * wave(f.t * 0.25f) + 0.5f * wave(f.t * 0.5f - 0.1f);
  const float size = 0.40f + 0.020f * beat;
  const float x = std::fabs(p.X) / size, y = (p.Y - p.half * 0.08f) / size;
  // The curve (x^2 + y^2 - 1)^3 = x^2 y^3, turned into roughly the distance from it.
  const float lobe = y - 0.62f * std::sqrt(x + 0.02f) + 0.10f;
  const float d = std::sqrt(x * x + lobe * lobe * 0.95f) - 0.98f;
  const float ring = wave(d * 0.9f - f.t / 8.0f);
  const Color around = scale(mix({150, 0, 110}, {60, 0, 170}, ramp(0.0f, 2.2f, d)), 0.45f + 0.55f * ring);
  const Color inside = mix({255, 0, 20}, {255, 60, 70}, 0.35f * beat + 0.65f * ramp(-0.2f, -1.0f, d));
  return mix(around, inside, ramp(0.13f, -0.13f, d));
}

}  // namespace

const Show kShows[] = {
    {"Ukrainian flag", "The flag over the whole staircase, blue above yellow, rippling in a light wind.", Group::Ukraine, ukrainianFlag},
    {"Blue and yellow tide", "Blue melts into yellow and back, and the whole gradient slides up the stairs.", Group::Ukraine, blueYellowTide},
    {"Wheat and sky", "A field of wheat sways under a blue sky with drifting clouds.", Group::Ukraine, wheatAndSky},
    {"Carpathians", "Ridge behind ridge at dawn, with mist moving through the valleys.", Group::Ukraine, carpathians},
    {"Vyshyvanka", "Red and dark blue embroidery on linen climbs slowly from step to step.", Group::Ukraine, vyshyvanka},
    {"Sunflower", "A tall sunflower nods against the sky while its petals turn.", Group::Ukraine, sunflower},
    {"Blue and gold braid", "A blue and a golden ribbon wind round each other all the way up.", Group::Ukraine, blueGoldBraid},

    {"Day and night", "Sunrise, noon, sunset, then the moon and stars: a whole day in two minutes.", Group::Gradients, dayAndNight},
    {"Cotton candy", "Pink, peach, lavender and baby blue slide past in soft puffs.", Group::Gradients, cottonCandy},
    {"Peacock", "Teal, emerald, gold and violet flow up in feathered arcs.", Group::Gradients, peacock},
    {"Ocean depth", "Bright turquoise at the top, deep blue at the bottom, sunlight playing in the water.", Group::Gradients, oceanDepth},
    {"Fire and ice", "Fire climbs from below, ice comes down from above, and they push each other back and forth.", Group::Gradients, fireAndIce},
    {"Soap bubble", "The shifting colours of a soap film, never the same twice.", Group::Gradients, soapBubble},
    {"Colour pour", "One colour pours up over the last, and every pour brings a new one.", Group::Gradients, colourPour},
    {"Rainbow garland", "A rainbow ribbon wound round the stairs like a garland round a tree.", Group::Gradients, rainbowGarland},
    {"Retro sun", "An eighties sunset: a striped sun over a neon floor that rolls towards you.", Group::Gradients, retroSun},

    {"Plasma", "Neon colours swirl through each other like in an old computer demo.", Group::Shows, plasma},
    {"Neon tunnel", "Glowing frames fly out of the middle of the stairs, one after another.", Group::Shows, neonTunnel},
    {"Kaleidoscope", "Six mirrored wedges of coloured glass turn and change.", Group::Shows, kaleidoscope},
    {"Galaxy", "A spiral galaxy turns slowly among twinkling stars.", Group::Shows, galaxy},
    {"Comets", "Comets with long coloured tails fall across a violet night.", Group::Shows, comets},
    {"Slow fireworks", "Fireworks open like flowers over the stairs and fade.", Group::Shows, slowFireworks},
    {"Jewel sparkle", "Hundreds of small bulbs twinkle, each in the colour of a gradient that slides behind them.", Group::Shows, jewelSparkle},
    {"Snowfall", "Soft snowflakes sink through a blue evening onto a white drift.", Group::Shows, snowfall},
    {"Fireflies", "Fireflies wander through a dark green wood, glowing on and off.", Group::Shows, fireflies},
    {"Equaliser", "Six columns rise and fall as if they were listening to slow music.", Group::Shows, equaliser},
    {"Waterfall", "Water streams down the stairs in long strands and ends in white foam.", Group::Shows, waterfall},
    {"Beating heart", "A big red heart beats, and each beat sends a wave of colour outwards.", Group::Shows, beatingHeart},
};
const int kShowCount = int(sizeof(kShows) / sizeof(kShows[0]));

}  // namespace shows
