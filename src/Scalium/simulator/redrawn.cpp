#include <cstdlib>
#include <initializer_list>

#include "shows.h"
#include "shows_kit.h"

// The looks the controller had in 1.7.0 once more, each keeping its idea and its colours, but
// drawn over the whole staircase: a picture with a left and a right, a foot and a top.

namespace shows {

namespace {

// ---------------------------------------------------------------- warm: red >= green >= blue everywhere

Color warmWhite(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const Color white = mix({255, 190, 110}, {255, 120, 20}, clamp01(f.warmth));
  const float d = std::hypot(p.X / 0.52f, (p.Y - p.half * 0.45f) / (p.half * 1.15f));
  const float light = bell(d);
  return scale(mix(mix(white, {255, 105, 14}, 0.6f), white, light), 0.55f + 0.45f * light);
}

Color candlelight(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  float glow = 0.0f, flame = 0.0f, wax = 0.0f;
  for (int row = int(step) / 3 - 1; row <= int(step) / 3 + 1; ++row) {
    for (int n = 0; n < 2; ++n) {
      const float own = float(row * 2 + n + 4);
      const float x = (n ? 0.27f : -0.22f) + (row & 1 ? 0.10f : -0.12f);
      const float level = 0.72f + 0.28f * noise2(f.t * 0.5f, own * 3.7f, 61);
      const float sway = 0.05f * (noise2(f.t * 0.25f, own * 5.1f, 62) - 0.5f);
      const int up = int(step) - (row * 3 + 1);  // 0: the flame, 1: its tip, -1: the candle
      const float d = std::hypot(p.X - x, float(up) * 0.15f);
      glow = 1.0f - (1.0f - glow) * (1.0f - 0.85f * level * bell(d / 0.21f));
      if (up == 0) flame = std::fmax(flame, level * bell((p.X - x - sway) / 0.055f));
      if (up == 1) flame = std::fmax(flame, 0.55f * level * bell((p.X - x - 2.0f * sway) / 0.035f));
      if (up == -1) wax = std::fmax(wax, ramp(0.075f, 0.045f, std::fabs(p.X - x)));
    }
  }
  Color color = mix({122, 32, 2}, {255, 105, 14}, glow);
  color = mix(color, {235, 140, 60}, 0.65f * wax);
  return mix(color, {255, 190, 95}, flame);
}

Color embers(const FrameInfo& f, uint8_t step, float across) {
  static const Color heat[] = {{118, 12, 0}, {190, 30, 0}, {255, 72, 4}, {255, 125, 22}, {255, 180, 62}};
  const Place p = placeOf(f, step, across);
  const float coals = noise2(p.x * 3.2f + f.t / 16.0f, float(step) * 1.3f, 63);
  const float flicker = noise2(p.x * 1.8f, float(step) * 0.6f - f.t * 0.1875f, 64);
  const float bed = ramp(0.62f, 0.0f, p.y - 0.25f * (flicker - 0.5f));
  Color color = blend(heat, 0.08f * flicker + bed * (0.45f + 0.55f * coals));
  constexpr uint32_t kSparks = 13, kFlights = 200;  // flights in one round of the effect clock
  for (uint32_t n = 0; n < kSparks; ++n) {
    const float flight = f.t * (float(kFlights) / float(kClockS)) + float(n) / float(kSparks);
    const float at = wrap01(flight);
    const uint32_t dice = hash32(n * 73u + uint32_t(flight) % kFlights * 3571u);
    const float x = 0.8f * (float(dice & 255u) / 255.0f - 0.5f) + 0.09f * turn(at * 1.5f + float(dice >> 24) / 256.0f);
    const float glow = ramp(0.0f, 0.15f, at) * ramp(1.0f, 0.55f, at);
    color = mix(color, {255, 165, 50}, glow * bell((p.X - x) / 0.06f) * bell((p.y - 0.1f - 1.0f * at) / 0.075f));
  }
  return color;
}

Color sunset(const FrameInfo& f, uint8_t step, float across) {
  static const Color sky[] = {{255, 165, 52}, {255, 112, 18}, {250, 58, 8}, {200, 26, 10}, {150, 16, 12}};
  const Place p = placeOf(f, step, across);
  const float cy = -p.half * 0.42f + 0.10f * turn(f.t / 64.0f);
  const float r = std::hypot(p.X, p.Y - cy);
  Color color = blend(sky, r / (p.half * 1.45f));
  // Broad rays fan out from the sun and turn slowly.
  const float rays = wave(std::atan2(p.Y - cy, p.X) / kTau * 14.0f + f.t / 32.0f);
  color = mix(color, {255, 150, 45}, 0.55f * rays * ramp(0.28f, 0.55f, r) * ramp(2.0f * p.half, 0.5f, r));
  return mix(color, {255, 205, 120}, ramp(0.33f, 0.21f, r));
}

Color goldenTide(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // Rings spread from the end the walker comes from, like waves in a round bay.
  const float from = f.direction < 0 ? p.half + 0.15f : -p.half - 0.15f;
  const float d = std::hypot(p.X * 1.9f, p.Y - from) + 0.04f * turn(p.x * 0.8f + f.t / 32.0f);
  const float crest = wave(d / 0.72f - f.t * 3.0f / 32.0f);
  const Color color = mix({205, 82, 8}, {255, 160, 40}, smoothstep(crest));
  return mix(color, {255, 215, 140}, ramp(0.66f, 1.02f, crest));
}

// The two nearest of the points wandering in a grid of cells: how far they are, and which cell.
struct Cells {
  float nearest = 9.0f, second = 9.0f;
  uint32_t cell = 0;
};
Cells cellsAt(const FrameInfo& f, float u, float v, uint32_t seed) {
  Cells c;
  const int iu = int(std::floor(u)), iv = int(std::floor(v));
  for (int b = iv - 1; b <= iv + 1; ++b) {
    for (int a = iu - 1; a <= iu + 1; ++a) {
      const uint32_t cell = hash32(uint32_t(a + 512) * 1031u + uint32_t(b + 512) * 7u + seed);
      const float x = float(a) + 0.5f + 0.30f * turn(f.t / 64.0f + random01(cell));
      const float y = float(b) + 0.5f + 0.30f * turn(f.t / 64.0f + random01(cell + 1u));
      const float d = std::hypot(u - x, v - y);
      if (d < c.nearest) {
        c.second = c.nearest;
        c.nearest = d;
        c.cell = cell;
      } else if (d < c.second) {
        c.second = d;
      }
    }
  }
  return c;
}

Color lava(const FrameInfo& f, uint8_t step, float across) {
  static const Color heat[] = {{118, 10, 0}, {175, 24, 0}, {255, 62, 2}, {255, 125, 18}, {255, 190, 70}};
  const Place p = placeOf(f, step, across);
  const Cells c = cellsAt(f, p.X / 0.42f + 0.3f, p.Y / 0.55f, 65);
  const float crack = ramp(0.42f, 0.02f, c.second - c.nearest);
  const float pulse = 0.68f + 0.32f * wave(p.Y * 0.5f - f.t / 16.0f);
  return blend(heat, crack * pulse + 0.12f * bell(c.nearest / 0.3f));
}

Color honey(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // Honeycomb: every place belongs to the nearer middle of two overlapping grids.
  constexpr float kCell = 0.48f, kTall = 1.75f;
  const float u = p.X / kCell, v = p.Y / kCell;
  const float au = u - std::round(u), av = v - kTall * std::round(v / kTall);
  const float bu = u - 0.5f - std::round(u - 0.5f), bv = v - kTall * 0.5f - kTall * std::round(v / kTall - 0.5f);
  const bool first = au * au + av * av < bu * bu + bv * bv;
  const float gu = first ? au : bu, gv = first ? av : bv;
  const uint32_t cell = hash32(uint32_t(std::lround((u - gu) * 2.0f) + 64) * 131u + uint32_t(std::lround((v - gv) / kTall * 2.0f) + 64));
  const float edge = 0.5f - std::fmax(std::fabs(gu), 0.5f * std::fabs(gu) + 0.866f * std::fabs(gv));
  const float full = wave(f.t / 16.0f + random01(cell));
  const Color inside = mix({255, 112, 8}, {255, 200, 95}, full * (0.55f + 0.45f * bell(std::hypot(gu, gv) / 0.4f)));
  return mix({140, 48, 0}, inside, ramp(0.02f, 0.16f, edge));
}

Color warmMist(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // Beams of light fall slantwise from the upper left through drifting mist.
  const float slant = p.X + 0.42f * p.Y;
  const float beam = ramp(0.35f, 0.75f, noise2(slant * 3.6f + 20.0f, f.t / 16.0f, 66));
  const float mist = noise2(p.x * 1.2f + f.t / 16.0f, float(step) * 0.6f, 67);
  const float light = clamp01(beam * (0.55f + 0.45f * p.y) * (0.65f + 0.5f * mist) + 0.18f * mist);
  return mix({160, 72, 14}, {255, 208, 132}, light);
}

// ---------------------------------------------------------------- Christmas

Color blendWave(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  const Color one = loop(kNeon, f.t / 128.0f), two = loop(kNeon, f.t / 128.0f + 0.45f);
  const float edge = p.X - 0.27f * turn(p.Y * 0.55f - f.t / 16.0f);
  const float roll = 0.80f + 0.20f * turn(edge * 1.3f + p.Y * 0.4f);
  return add(scale(mix(one, two, ramp(-0.20f, 0.20f, edge)), roll), scale({80, 70, 60}, bell(edge / 0.13f)));
}

Color emerald(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // Facets of a cut stone: strips in three directions, every piece between them lit on its own.
  const float a = p.X / 0.34f + 20.0f, b = (0.5f * p.X + 0.55f * p.Y) / 0.34f + 20.0f, c = (0.5f * p.X - 0.55f * p.Y) / 0.34f + 20.0f;
  const uint32_t facet = hash32(uint32_t(a) * 7919u + uint32_t(b) * 131u + uint32_t(c));
  const float light = wave(f.t / 16.0f + random01(facet));
  const Color color = mix({0, 70, 18}, {24, 235, 70}, 0.15f + 0.85f * light);
  return mix(color, {190, 255, 190}, 0.75f * ramp(0.80f, 1.0f, wave(f.t / 32.0f + random01(facet + 9u))));
}

Color party(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // The spots of a mirror ball: rows on arcs, neighbours moving opposite ways.
  const float v = (p.Y + 0.55f * p.X * p.X) / 0.40f + 40.25f;
  const int row = int(v);
  const float u = p.X / 0.36f + (row & 1 ? f.t / 16.0f : -f.t / 16.0f) + 300.0f;
  const uint32_t spot = hash32(uint32_t(row) * 997u + (uint32_t(u) & 255u));
  const float d = std::hypot(wrap01(u) - 0.5f, (wrap01(v) - 0.5f) * 0.9f);
  const Color ground = mix({70, 0, 100}, {20, 0, 95}, wave(p.y * 0.8f + f.t / 32.0f));
  return mix(ground, loop(kNeon, random01(spot)), ramp(0.48f, 0.14f, d));
}

Color rainbow(const FrameInfo& f, uint8_t step, float across) {
  static const Color bows[] = {{255, 0, 20}, {255, 80, 0}, {200, 165, 0}, {0, 220, 40}, {0, 110, 255}, {120, 0, 255}};
  const Place p = placeOf(f, step, across);
  // Arch above arch, growing out of the foot of the stairs.
  const float d = std::hypot(p.X, (p.Y + p.half + 0.1f) * 0.72f);
  return scale(loop(bows, -d * 0.62f + f.t / 32.0f), 0.72f + 0.28f * wave(d * 1.9f - f.t / 16.0f));
}

Color dusk(const FrameInfo& f, uint8_t step, float across) {
  static const Color sky[] = {{255, 90, 10}, {255, 20, 50}, {150, 0, 140}, {60, 0, 170}, {16, 6, 120}};
  const Place p = placeOf(f, step, across);
  Color color = blend(sky, p.y * 1.05f - 0.05f + 0.04f * turn(p.x * 0.3f + f.t / 32.0f));
  const float at = (p.x + 1.0f) * 0.49999f * 6.0f;  // six houses
  const uint32_t house = uint32_t(at);
  const float height = 0.22f + 0.34f * random01(house * 7u + 3u);
  if (p.y > height) return color;
  color = mix({26, 10, 84}, {70, 8, 70}, 1.0f - p.y / height);
  const float inside = wrap01(at);
  const int window = inside < 0.5f ? 0 : 1;
  const float pane = ramp(0.17f, 0.11f, std::fabs(inside - (window ? 0.73f : 0.27f)));
  const float lit = ramp(0.35f, 0.65f, wave(f.t / 64.0f + random01(house * 53u + uint32_t(step) * 17u + uint32_t(window))));
  return mix(color, {255, 160, 45}, pane * lit * ((height - p.y) > 0.05f ? 1.0f : 0.0f));
}

Color landscape(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({110, 180, 255}, {0, 50, 220}, ramp(0.55f, 1.0f, p.y));
  color = mix(color, {215, 215, 225}, 0.85f * ramp(0.55f, 0.80f, noise2(p.x * 1.3f - f.t / 16.0f, float(step) * 0.8f, 71)));
  color = mix(color, {30, 90, 150}, ramp(-0.03f, 0.03f, 0.66f + 0.07f * turn(p.x * 0.6f + 0.2f) - p.y));
  color = mix(color, {0, 120, 50}, ramp(-0.03f, 0.03f, 0.53f + 0.05f * turn(p.x * 0.5f + 0.7f) - p.y));
  // The meadow, its flowers opening and closing, and a river winding down through it.
  const float low = clamp01((0.44f - p.y) / 0.44f);
  Color meadow = mix({25, 150, 10}, {70, 210, 0}, noise2(p.x * 2.0f + 9.0f, float(step) * 0.7f + f.t / 16.0f, 72));
  const uint32_t place = hash32(uint32_t(step) * 389u + uint32_t(std::lround((across + 1.0f) * 512.0f)));
  if (place % 9u == 0u) meadow = mix(meadow, loop(kNeon, random01(place + 1u)), wave(f.t / 16.0f + random01(place)));
  const float bank = std::fabs(p.X - 0.24f * turn(low * 0.85f + 0.05f)) - (0.045f + 0.13f * low);
  const float glint = noise2(p.x * 3.0f, float(step) * 0.8f + f.t * 0.25f, 73);
  meadow = mix(meadow, mix({0, 70, 230}, {130, 210, 255}, ramp(0.4f, 0.9f, glint)), ramp(0.03f, -0.03f, bank));
  return mix(color, meadow, ramp(-0.03f, 0.03f, 0.45f - p.y));
}

Color twoSines(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  // The two waves stand up and become a double helix with rungs.
  const Color one = loop(kNeon, f.t / 128.0f), two = loop(kNeon, f.t / 128.0f + 0.5f);
  const float at = p.Y * 0.55f - f.t / 64.0f, x = 0.36f * turn(at), depth = turn(at + 0.25f);
  Color color = mix({20, 6, 92}, {60, 0, 80}, p.y);
  if (step % 2 == 0) {
    const float rung = ramp(0.02f, -0.04f, std::fabs(p.X) - std::fabs(x));
    color = mix(color, mix(one, two, 0.5f), 0.55f * rung);
  }
  const float far = 0.60f + 0.40f * depth, near = 0.60f - 0.40f * depth;
  color = mix(color, one, far * ramp(0.16f, 0.03f, std::fabs(p.X - x)));
  return mix(color, two, near * ramp(0.16f, 0.03f, std::fabs(p.X + x)));
}

Color pinkSplash(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({150, 0, 90}, {235, 0, 60}, noise2(p.x * 0.9f + f.t / 16.0f, float(step) * 0.4f, 74));
  constexpr uint32_t kDrops = 5, kLifeS = 16;
  for (uint32_t n = 0; n < kDrops; ++n) {
    const float life = f.t / float(kLifeS) + float(n) / float(kDrops), age = wrap01(life);
    const uint32_t dice = hash32(n * 919u + uint32_t(life) % (kClockS / kLifeS) * 4099u);
    const float x = 0.7f * (float(dice & 255u) / 255.0f - 0.5f), y = 1.6f * p.half * (float((dice >> 8) & 255u) / 255.0f - 0.5f);
    const float r = std::hypot(p.X - x, p.Y - y), size = 0.95f * age;
    const float shine = ramp(0.0f, 0.20f, age) * ramp(1.0f, 0.35f, age);
    const Color drop = (dice >> 16) & 1u ? Color{255, 60, 255} : Color{255, 130, 120};
    color = mix(color, drop, shine * bell((r - size) / 0.16f));
    color = mix(color, {255, 185, 215}, 0.8f * shine * bell((r - 0.5f * size) / 0.13f) * ramp(0.7f, 0.3f, age));
  }
  return color;
}

Color lagoon(const FrameInfo& f, uint8_t step, float across) {
  static const Color sea[] = {{150, 255, 170}, {0, 225, 160}, {0, 160, 220}, {0, 70, 235}, {0, 30, 170}};
  const Place p = placeOf(f, step, across);
  // Seen from above: sand at the foot, the shore running slantwise, waves washing up and back.
  const float shore = p.Y + 0.55f * p.X + 0.10f * turn(p.X * 0.9f + 0.1f) + p.half * 0.50f;
  const float deep = shore - 0.11f * turn(f.t / 16.0f) - 0.04f * turn(p.X * 1.7f + f.t / 32.0f);
  const float light = 1.0f - ramp(0.0f, 0.20f, std::fabs(noise2(p.x * 2.2f + f.t / 16.0f, float(step) * 0.8f - f.t / 16.0f, 75) - 0.5f));
  const Color water = add(blend(sea, deep / (p.half * 1.5f)), scale({70, 80, 60}, light));
  const Color sand = mix({200, 105, 35}, {255, 165, 75}, ramp(-0.05f, -0.45f, deep));
  return mix(mix(sand, water, ramp(-0.05f, 0.09f, deep)), {225, 235, 230}, 0.85f * bell(deep / 0.10f));
}

Color fairyLights(const FrameInfo& f, uint8_t step, float across) {
  static const Color bulbs[] = {{255, 10, 4}, {255, 140, 10}, {30, 90, 255}, {240, 0, 170}, {240, 200, 150}};
  const Place p = placeOf(f, step, across);
  Color color = mix({2, 60, 20}, {4, 74, 34}, noise2(p.x * 2.2f, float(step) * 0.8f + f.t / 16.0f, 76));
  // Strings of bulbs hang in swags from wall to wall, one below the other, four steps apart.
  for (int n = int(step) / 4; n <= int(step) / 4 + 1; ++n) {
    for (int k = 0; k < 7; ++k) {
      const float x = -0.45f + 0.15f * float(k);
      const int hang = n * 4 + 1 - (k == 0 || k == 6 ? 0 : (k == 1 || k == 5 ? 1 : 2));  // the step it hangs on
      const float near = bell((p.X - x) / 0.055f) * (int(step) == hang ? 1.0f : (std::abs(int(step) - hang) == 1 ? 0.16f : 0.0f));
      const float glow = 0.45f + 0.55f * wave(f.t / 8.0f + random01(uint32_t(n) * 31u + uint32_t(k) + 500u));
      color = mix(color, bulbs[uint32_t(k + n * 2) % 5u], glow * near);
    }
  }
  return color;
}

Color aurora(const FrameInfo& f, uint8_t step, float across) {
  static const Color veil[] = {{255, 40, 150}, {150, 20, 255}, {0, 130, 200}, {0, 235, 120}, {60, 255, 90}};
  const Place p = placeOf(f, step, across);
  // As from right below it: the rays meet high above and spread towards the foot.
  const float X = p.X - 0.08f * turn(f.t / 64.0f), Y = p.half * 1.05f - p.Y;
  const float angle = std::atan2(X, Y + 0.12f), r = clamp01(std::hypot(X, Y) / (2.0f * p.half));
  const float ray = noise2(angle * 6.5f + 30.0f, f.t / 16.0f, 77), fold = noise2(angle * 2.5f + 9.0f + f.t / 16.0f, r * 2.0f, 78);
  const float light = ramp(0.22f, 0.78f, 0.6f * ray + 0.4f * fold) * ramp(1.15f, 0.75f, r + 0.35f * (fold - 0.5f));
  return mix(mix({24, 0, 84}, {0, 14, 78}, r), blend(veil, r * 1.1f), light);
}

Color frost(const FrameInfo& f, uint8_t step, float across) {
  const Place p = placeOf(f, step, across);
  Color color = mix({0, 30, 160}, {20, 0, 105}, p.y);
  color = mix(color, {40, 120, 220}, 0.6f * noise2(p.x * 1.2f + f.t / 16.0f, float(step) * 0.5f, 79));
  // One great snow crystal, a gleam running out along its arms.
  static const char* const crystal[14] = {
      ".........#", "......#..#", "#......#.#", "##.#....##", "..###....#", ".#..###..#", "......####",
      "......####", ".#..###..#", "..###....#", "##.#....##", "#......#.#", "......#..#", ".........#"};
  const float gleam = wave(std::hypot(p.X, p.Y) * 0.9f - f.t / 8.0f);
  return mix(color, mix({90, 170, 255}, {235, 235, 255}, gleam), stencil(crystal, p));
}

}  // namespace

using stairs::EffectId;

const Show kRedrawn[] = {
    {"Warm white 2", "A soft pool of light high on the stairs, deepening to amber at the walls and the foot.", Group::Redrawn, warmWhite, EffectId::WarmWhite},
    {"Candlelight 2", "Rows of real candles, staggered up the stairs, each lighting the wall around its flame.", Group::Redrawn, candlelight, EffectId::Candlelight},
    {"Embers 2", "A bed of coals glows at the foot and sparks rise from it to the top.", Group::Redrawn, embers, EffectId::Embers},
    {"Sunset 2", "The sun itself, low over the stairs, with broad rays turning around it.", Group::Redrawn, sunset, EffectId::Sunset},
    {"Golden tide 2", "Golden waves spread in rings from the end the walker comes from.", Group::Redrawn, goldenTide, EffectId::GoldenTide},
    {"Lava 2", "Dark plates drift on glowing rock, and the cracks between them pulse.", Group::Redrawn, lava, EffectId::Lava},
    {"Honey 2", "A honeycomb whose cells fill with light, one after another.", Group::Redrawn, honey, EffectId::Honey},
    {"Warm mist 2", "Beams of warm light fall slantwise through drifting mist.", Group::Redrawn, warmMist, EffectId::WarmMist},
    {"Blend wave 2", "Two colours lie side by side, and the border between them snakes up the stairs.", Group::Redrawn, blendWave, EffectId::BlendWave},
    {"Emerald 2", "A cut emerald: its facets catch the light in turn.", Group::Redrawn, emerald, EffectId::Emerald},
    {"Party 2", "Spots from a mirror ball glide across the stairs, row against row.", Group::Redrawn, party, EffectId::Party},
    {"Rainbow 2", "Real rainbows, arch above arch, growing out of the foot of the stairs.", Group::Redrawn, rainbow, EffectId::Rainbow},
    {"Dusk 2", "A town against the evening sky, its windows lighting up and going out.", Group::Redrawn, dusk, EffectId::Dusk},
    {"Landscape 2", "Hills, clouds and a meadow in flower, with a river winding down through it.", Group::Redrawn, landscape, EffectId::Landscape},
    {"Two sines 2", "The two waves stand up and turn as a double helix with rungs.", Group::Redrawn, twoSines, EffectId::TwoSines},
    {"Pink splash 2", "Drops fall into pink paint and their rings spread over the steps.", Group::Redrawn, pinkSplash, EffectId::PinkSplash},
    {"Lagoon 2", "A beach from above: waves wash up the sand and draw back.", Group::Redrawn, lagoon, EffectId::Lagoon},
    {"Fairy lights 2", "Strings of coloured bulbs hang in swags from wall to wall.", Group::Redrawn, fairyLights, EffectId::FairyLights},
    {"Aurora 2", "The rays of an aurora meet high above and fan out towards the foot.", Group::Redrawn, aurora, EffectId::Aurora},
    {"Frost 2", "One great snow crystal on icy blue, a gleam running out along its arms.", Group::Redrawn, frost, EffectId::Frost},
};
const int kRedrawnCount = int(sizeof(kRedrawn) / sizeof(kRedrawn[0]));

}  // namespace shows
