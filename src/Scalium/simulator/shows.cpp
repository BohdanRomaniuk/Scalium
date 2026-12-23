#include "shows.h"
#include "shows_kit.h"

namespace shows {

namespace {

// ---------------------------------------------------------------- Ukraine

// The small coat of arms, from left to middle: a character is 5 cm wide and one step high.
Color trident(const FrameInfo& f, uint8_t step, float across) {
  static const char* const shape[14] = {
      "#........#", "##......##", "##......##", "##......##", "###.....##", "#.##....##", "#..##...##",
      "#...##.###", "#..##.##.#", "##########", "...##.#..#", "....##..##", ".....#####", "........##"};
  const Place p = placeOf(f, step, across);
  Color color = mix({0, 16, 170}, {0, 36, 235}, p.y);
  color = scale(color, 0.85f + 0.15f * turn(p.x * 0.4f + p.y * 0.6f - f.t / 16.0f));
  const float gleam = bell((wrap01(p.y * 0.6f + p.x * 0.15f - f.t / 16.0f) - 0.5f) / 0.16f);
  return mix(color, mix({255, 118, 0}, {255, 170, 30}, gleam), stencil(shape, p));
}

Color poppies(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float wind = turn(p.x * 0.3f + p.y * 0.5f - f.t / 16.0f);
  Color color = mix({12, 110, 8}, {60, 165, 0}, noise2(p.x * 5.0f + 0.4f * wind, float(step) * 0.8f, 81));
  color = mix(color, mix({110, 180, 255}, {10, 70, 230}, p.y), ramp(0.62f, 0.76f, p.y));
  struct Flower { float x, y, size; };
  static const Flower flowers[] = {{-0.30f, 0.10f, 0.15f}, {0.22f, 0.02f, 0.16f}, {0.02f, 0.25f, 0.14f}, {0.36f, 0.30f, 0.13f},
                                   {-0.36f, 0.38f, 0.13f}, {0.12f, 0.47f, 0.12f}, {-0.15f, 0.56f, 0.11f}, {0.36f, 0.60f, 0.11f}, {-0.40f, 0.68f, 0.10f}};
  for (const Flower& flower : flowers) {
    const float dx = p.X - flower.x - 0.03f * turn(f.t / 16.0f + flower.y - flower.x), dy = p.Y - (flower.y * 2.0f - 1.0f) * p.half;
    const float r = std::hypot(dx, dy) / flower.size;
    const float petals = 1.0f + 0.12f * turn(std::atan2(dy, dx) / kTau * 4.0f);
    color = mix(color, mix({255, 6, 0}, {200, 0, 8}, wave(r * 0.8f)), ramp(1.25f, 0.85f, r / petals));
    color = mix(color, {60, 10, 50}, ramp(0.46f, 0.22f, r));
  }
  return color;
}

// A decorated egg as high as the stairs, turning about its axis.
Color pysanka(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float v = p.Y / (p.half * 0.86f);
  const float wide = 0.49f * std::sqrt(std::fmax(0.0f, 1.0f - v * v)) * (1.0f - 0.14f * v);
  const float q = std::fmax(-1.0f, std::fmin(1.0f, p.X / std::fmax(wide, 0.05f)));
  const float round = std::asin(q) / kTau;  // -1/4 .. 1/4 round the egg
  const float zig = std::fabs(wrap01(round * 7.0f + f.t / 32.0f) - 0.5f) * 2.0f;  // 0..1..0 along a band
  static const Color red{235, 0, 6}, gold{255, 140, 0}, cream{235, 180, 115}, night{70, 0, 120}, green{0, 160, 45};
  Color color;
  switch (int(std::fabs(v) * 5.99f)) {  // alike above and below the middle
    case 0: color = mix(red, cream, ramp(0.75f, 0.25f, zig)); break;
    case 1: color = mix(red, cream, ramp(0.25f, 0.75f, zig)); break;
    case 2: color = gold; break;
    case 3: color = mix(night, gold, ramp(0.80f, 0.25f, zig)); break;
    case 4: color = green; break;
    default: color = red; break;
  }
  color = scale(color, 1.0f - 0.38f * q * q);
  const Color around = mix({0, 70, 190}, {70, 0, 130}, wave(p.y * 0.6f + f.t / 32.0f));
  return mix(around, color, ramp(0.03f, -0.03f, std::fabs(p.X) - wide));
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

// ---------------------------------------------------------------- light shows

// Tiles 25 cm wide and two steps high, each going through the colours in its own time.
Color discoFloor(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float at = (p.x + 1.0f) * 0.49999f * 4.0f;
  const uint32_t tile = hash32(uint32_t(at) * 61u + uint32_t(step / 2) * 977u);
  const float middle = ramp(0.0f, 0.14f, 0.5f - std::fabs(wrap01(at) - 0.5f));
  const float beat = wave(f.t / 8.0f + random01(tile + 5u));
  return scale(loop(kNeon, random01(tile) + f.t / 64.0f), (0.55f + 0.45f * beat) * (0.68f + 0.32f * middle));
}

Color lighthouse(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({30, 10, 110}, {6, 10, 90}, p.y);
  const float lampY = p.half * 0.22f, dx = p.X, dy = p.Y - lampY, r = std::hypot(dx, dy);
  // Two beams opposite each other, a turn in 64 s.
  const float beam = std::fabs(wrap01((std::atan2(dy, dx) / kTau + f.t / 64.0f) * 2.0f) - 0.5f) * 2.0f;
  color = mix(color, {255, 190, 90}, 0.85f * ramp(0.68f, 1.0f, beam) * ramp(0.05f, 0.2f, r) * ramp(2.2f * p.half, 0.3f, r));
  const float sea = ramp(-0.62f, -0.70f, p.Y / p.half + 0.04f * turn(p.x * 0.8f - f.t / 16.0f));
  color = mix(color, mix({0, 40, 150}, {0, 130, 170}, wave(p.x * 0.9f + float(step) * 0.4f + f.t / 16.0f)), sea);
  const float below = lampY - p.Y;
  if (below > 0.05f) {
    const Color stripe = (step / 2) % 2 ? Color{235, 10, 6} : Color{225, 190, 160};
    color = mix(color, stripe, ramp(0.02f, -0.02f, std::fabs(p.X) - 0.09f - 0.05f * below / p.half));
  }
  return mix(color, {255, 220, 150}, bell(r / 0.13f));
}

Color vortex(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float r = std::sqrt(p.X * p.X + p.Y * p.Y * 0.7f + 0.004f), angle = std::atan2(p.Y, p.X) / kTau, depth = std::log(r);
  const float arms = wave(angle * 3.0f + depth * 0.8f + f.t / 16.0f);
  return scale(loop(kNeon, angle + depth * 0.55f + f.t / 32.0f), (0.38f + 0.62f * smoothstep(arms)) * (0.75f + 0.25f * ramp(0.05f, 0.4f, r)));
}

Color dragonScales(const FrameInfo& f, uint8_t step, float across) {
  static const Color hide[] = {{0, 190, 60}, {0, 190, 160}, {30, 80, 255}, {150, 0, 230}, {0, 120, 220}};
  const Place p = placeOf(f, step, across);
  // Rows of pointed scales three steps high, every other row half a scale aside.
  const uint32_t row = step / 3u, up = step % 3u;
  const float u = p.X / 0.333f + 8.0f + (row & 1u ? 0.5f : 0.0f), off = std::fabs(wrap01(u) - 0.5f) * 2.0f;
  const float x = (std::floor(u) - 8.0f) * 0.333f;
  const float wide = up == 0 ? 0.42f : (up == 1 ? 0.80f : 1.0f);
  const float body = ramp(wide + 0.10f, wide - 0.14f, off) * (up == 2 ? 0.62f : 1.0f) * (1.0f - 0.35f * off);
  const float glint = wave(x * 0.5f + float(row) * 0.22f - f.t / 16.0f);
  const Color color = loop(hide, x * 0.12f + float(row) * 0.09f - f.t / 128.0f);
  const Color scaled = mix(color, {245, 225, 150}, 0.6f * ramp(0.55f, 1.0f, glint) * (up == 0 ? 1.0f : 0.5f));
  return mix(mix({34, 0, 70}, {0, 30, 70}, p.y), scaled, body * (0.62f + 0.38f * glint));
}

Color plasma(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float cx = p.X + 0.3f * turn(f.t / 64.0f), cy = p.Y + 0.6f * turn(f.t / 128.0f + 0.25f);
  const float v = turn(p.X * 0.9f + f.t / 64.0f) + turn(p.Y * 0.6f - f.t / 32.0f) + turn((p.X + p.Y) * 0.45f + f.t / 64.0f) +
                  turn(std::sqrt(cx * cx + cy * cy + 0.05f) * 0.9f - f.t / 64.0f);
  return loop(kNeon, v * 0.125f + f.t / 128.0f);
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

// ---------------------------------------------------------------- living pictures

Color jellyfish(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({8, 0, 95}, {0, 70, 170}, p.y);
  struct Jelly { float x, y, size, own; Color color; };
  static const Jelly jellies[] = {{-0.17f, 0.42f, 0.27f, 0.0f, {255, 50, 170}}, {0.22f, -0.42f, 0.21f, 0.4f, {60, 190, 255}}};
  for (const Jelly& j : jellies) {
    const float pulse = turn(f.t / 16.0f + j.own);
    const float cx = j.x + 0.06f * turn(f.t / 64.0f + j.own), cy = j.y * p.half + 0.14f * turn(f.t / 64.0f + j.own);
    const float wide = j.size * (1.0f + 0.05f * pulse), dx = (p.X - cx) / wide, dy = (p.Y - cy) / (j.size * 1.15f);
    if (dy < 0.35f) {  // the tentacles wave below the bell
      const float down = std::fmax(0.0f, -dy), drift = 0.15f * down * turn(down * 0.35f - f.t / 16.0f + j.own);
      const float strand = wave((dx - drift) * 2.0f + 0.25f);
      const float in = ramp(1.0f, 0.65f, std::fabs(dx - drift)) * ramp(4.2f, 0.6f, down) * ramp(0.35f, 0.0f, dy);
      color = mix(color, mix(j.color, {220, 200, 255}, 0.3f), 0.75f * in * strand);
    }
    const float bell2 = std::sqrt(dx * dx + dy * dy);
    const float dome = ramp(1.16f, 0.82f, bell2) * ramp(-0.30f, 0.05f, dy);
    color = mix(color, mix(mix(j.color, {255, 225, 255}, 0.55f), j.color, ramp(0.2f, 0.9f, bell2)), dome * 0.95f);
  }
  return color;
}

Color koiPond(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float light = noise2(p.x * 1.7f + f.t / 16.0f, float(step) * 0.6f - f.t / 16.0f, 85);
  Color color = mix({0, 54, 66}, {0, 120, 110}, light);
  static const Color backs[] = {{255, 60, 0}, {235, 200, 160}, {255, 130, 0}};
  static const Color marks[] = {{240, 200, 160}, {255, 30, 0}, {255, 175, 40}};
  for (uint32_t n = 0; n < 3; ++n) {
    // A fish is a row of discs that follow its head on the same way a little later.
    for (int k = 6; k >= 0; --k) {
      const float t = f.t / 256.0f - 0.0095f * float(k), own = float(n) / 3.0f;
      const float x = 0.36f * turn(t * 2.0f + own * 1.7f), y = 0.84f * p.half * turn(t + own);
      const float size = k == 6 ? 0.105f : (k == 5 ? 0.055f : 0.120f - 0.010f * float(k));
      const float d = std::hypot(p.X - x, (p.Y - y) / p.tall);
      color = mix(color, k == 2 || k == 4 ? marks[n] : backs[n], ramp(size + 0.05f, size - 0.05f, d));
    }
  }
  return color;
}

Color butterfly(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const float haze = noise2(p.x * 1.2f + f.t / 16.0f, float(step) * 0.5f, 86) - 0.5f;
  Color color = mix({40, 150, 20}, {0, 120, 190}, clamp01(p.y + 0.3f * haze));
  const float open = 0.86f + 0.13f * turn(f.t / 16.0f);
  const float x = std::fabs(p.X) / open, y = p.Y / p.tall;
  // Two pairs of wings, the upper one larger, narrowing to the body between them.
  const bool upper = y > -0.03f;
  const float middle = upper ? 0.40f : -0.40f, high = upper ? 0.43f : 0.38f;
  const float bow = std::fmax(0.0f, 1.0f - (y - middle) * (y - middle) / (high * high));
  const float wide = 0.035f + (upper ? 0.48f : 0.36f) * bow * (1.4f - 0.4f * bow);
  const float out = x / wide, inWing = ramp(0.05f, -0.05f, x - wide) * ramp(0.0f, 0.12f, bow);
  Color wing = mix({255, 170, 20}, {255, 45, 0}, ramp(0.1f, 0.8f, out));
  wing = mix(wing, {80, 0, 120}, std::fmax(ramp(0.74f, 0.92f, out), ramp(0.28f, 0.10f, bow)));
  const float eye = std::hypot(x - (upper ? 0.27f : 0.19f), (y - middle) * 0.8f);
  wing = mix(wing, {70, 150, 255}, ramp(0.11f, 0.04f, eye));
  color = mix(color, wing, inWing);
  return mix(color, {90, 20, 50}, ramp(0.045f, 0.015f, std::fabs(p.X)) * ramp(0.66f, 0.56f, std::fabs(y)));
}

Color hotAirBalloon(const FrameInfo& f, uint8_t step, float across) {
  static const Color cloth[] = {{255, 0, 20}, {255, 145, 0}};
  const Place p = placeOf(f, step, across);
  Color color = mix({20, 110, 255}, {0, 30, 200}, p.y);
  const float cloud = noise2(p.x * 1.1f + f.t / 16.0f, float(step) * 0.75f, 87);
  color = mix(color, {150, 180, 235}, 0.6f * ramp(0.60f, 0.88f, cloud));
  const float cx = 0.05f * turn(f.t / 64.0f), cy = p.half * 0.28f + 0.05f * turn(f.t / 64.0f + 0.25f);
  const float dx = p.X - cx, dy = p.Y - cy;
  // Round above, drawn in to the burner below.
  const float wide = dy > 0.0f ? 0.41f * std::pow(std::fmax(0.0f, 1.0f - dy * dy / 0.29f), 0.7f) : 0.41f - 0.90f * dy * dy;
  if (dy > -0.62f && wide > 0.02f) {
    const float q = std::fmax(-1.0f, std::fmin(1.0f, dx / wide));
    const float gore = std::asin(0.93f * q) / kTau * 2.0f + 0.5f + f.t / 128.0f;
    const Color silk = scale(loop(cloth, gore * 4.0f), 1.0f - 0.35f * q * q);
    color = mix(color, silk, ramp(0.04f, -0.04f, std::fabs(dx) - wide) * ramp(-0.62f, -0.48f, dy) * ramp(0.02f, 0.20f, wide));
  }
  color = mix(color, {255, 170, 60}, (0.55f + 0.45f * wave(f.t / 8.0f)) * bell(dx / 0.06f) * bell((dy + 0.68f) / 0.10f));
  return mix(color, {130, 50, 8}, ramp(0.13f, 0.09f, std::fabs(dx)) * bell((dy + 0.90f) / 0.13f));
}

// A glass ball on the tree, its pattern turning, with the tree's lights around it.
Color bauble(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({4, 70, 18}, {16, 115, 30}, noise2(p.x * 3.0f, float(step) * 0.9f + f.t / 16.0f, 88));
  const uint32_t bulb = hash32(uint32_t(step) * 211u + uint32_t(std::lround((across + 1.0f) * 512.0f)));
  if (bulb % 11u == 0u) color = mix(color, {255, 160, 60}, wave(f.t / 8.0f + random01(bulb)));
  const float cy = -p.half * 0.12f, size = 0.47f, dx = p.X / size, dy = (p.Y - cy) / (size * 1.12f), r = std::hypot(dx, dy);
  color = mix(color, {255, 150, 20}, ramp(0.05f, 0.02f, std::fabs(p.X)) * ramp(0.0f, 0.1f, p.Y - cy - size));
  if (r < 1.1f) {
    const float q = dx / std::sqrt(std::fmax(0.05f, 1.0f - std::fmin(dy * dy, 0.95f)));
    const float around = std::asin(std::fmax(-1.0f, std::fmin(1.0f, q))) / kTau * 6.0f + f.t / 32.0f;
    const Color glass = mix({190, 0, 20}, {255, 20, 40}, 0.5f + 0.5f * dy);
    const float band = ramp(0.40f, 0.30f, std::fabs(dy));
    const float star = ramp(0.65f, 0.35f, std::fabs(wrap01(around) - 0.5f) * 2.0f + std::fabs(dy) * 1.6f);
    Color ball = mix(glass, mix({165, 0, 60}, {255, 175, 60}, star), band);
    ball = mix(ball, {255, 170, 60}, bell((std::fabs(dy) - 0.45f) / 0.07f) * 0.9f);
    ball = scale(ball, 1.0f - 0.33f * r * r);
    ball = mix(ball, {255, 235, 215}, 0.9f * bell(std::hypot(dx - 0.38f, dy - 0.50f) / 0.20f));
    color = mix(color, ball, ramp(1.06f, 0.96f, r));
  }
  return mix(color, {255, 180, 70}, ramp(0.10f, 0.07f, std::fabs(p.X)) * bell((p.Y - cy - size * 1.15f) / 0.09f));
}

}  // namespace

const Show kShows[] = {
    {"Trident", "The golden trident on blue, with a gleam running up it.", Group::Ukraine, trident},
    {"Poppies", "Red poppies sway in the grass under a summer sky.", Group::Ukraine, poppies},
    {"Pysanka", "A painted Easter egg as high as the stairs, turning so all its patterns pass by.", Group::Ukraine, pysanka},
    {"Blue and yellow tide", "Blue melts into yellow and back, and the whole gradient slides up the stairs.", Group::Ukraine, blueYellowTide},
    {"Wheat and sky", "A field of wheat sways under a blue sky with drifting clouds.", Group::Ukraine, wheatAndSky},
    {"Vyshyvanka", "Red and dark blue embroidery on linen climbs slowly from step to step.", Group::Ukraine, vyshyvanka},
    {"Sunflower", "A tall sunflower nods against the sky while its petals turn.", Group::Ukraine, sunflower},
    {"Blue and gold braid", "A blue and a golden ribbon wind round each other all the way up.", Group::Ukraine, blueGoldBraid},

    {"Colour pour", "One colour pours up over the last, and every pour brings a new one.", Group::Gradients, colourPour},

    {"Disco floor", "A dance floor of large tiles, each changing colour in its own time.", Group::Shows, discoFloor},
    {"Lighthouse", "A striped lighthouse by the sea sweeps its two beams through the night.", Group::Shows, lighthouse},
    {"Vortex", "A rainbow whirlpool draws everything into the middle of the stairs.", Group::Shows, vortex},
    {"Dragon scales", "Rows of scales shimmer from green to violet as if something breathes.", Group::Shows, dragonScales},
    {"Plasma", "Neon colours swirl through each other like in an old computer demo.", Group::Shows, plasma},
    {"Galaxy", "A spiral galaxy turns slowly among twinkling stars.", Group::Shows, galaxy},
    {"Comets", "Comets with long coloured tails fall across a violet night.", Group::Shows, comets},
    {"Slow fireworks", "Fireworks open like flowers over the stairs and fade.", Group::Shows, slowFireworks},
    {"Snowfall", "Soft snowflakes sink through a blue evening onto a white drift.", Group::Shows, snowfall},
    {"Equaliser", "Six columns rise and fall as if they were listening to slow music.", Group::Shows, equaliser},
    {"Waterfall", "Water streams down the stairs in long strands and ends in white foam.", Group::Shows, waterfall},

    {"Jellyfish", "Two glowing jellyfish pulse and drift, trailing their tentacles.", Group::Living, jellyfish},
    {"Koi pond", "Three koi swim in long curves through a dark green pond.", Group::Living, koiPond},
    {"Butterfly", "A great orange butterfly opens and closes its wings.", Group::Living, butterfly},
    {"Hot-air balloon", "A striped balloon floats among the clouds, its burner glowing.", Group::Living, hotAirBalloon},
    {"Bauble", "One great red glass ball hangs on the tree and turns.", Group::Living, bauble},
};
const int kShowCount = int(sizeof(kShows) / sizeof(kShows[0]));

}  // namespace shows
