#include "stairs/picture.h"

// Christmas pictures, each as large as the whole staircase.
//
// They were drawn in the simulator first. Here their dark parts are lighter and some movements
// slower, to keep the rules of christmas.cpp: no LED goes dark, and none changes by more than 3
// of 255 from one picture to the next.

namespace stairs {

namespace {

// People walk the stairs in Christmas mode too: no LED of a picture is darker than this.
constexpr float kLeastLight = 48.5f;

Color neverDark(Color c) {
  const float brightest = larger(c.r, larger(c.g, c.b));
  return brightest < kLeastLight ? scale(c, kLeastLight / larger(brightest, 1.0f)) : c;
}

// The pictures are drawn on 14 rows, however many steps there are. Row 0 is the lowest.
constexpr float kRows = 14.0f;
float rowOf(const FrameInfo& f, uint8_t step) { return (float(step) + 0.5f) * kRows / float(f.steps); }

// From one step to the next, measured in half widths of the staircase.
constexpr float kRise = 0.35f;

Color nightSky(float row) {
  const float high = row / kRows;
  return {2.0f - high, 14.0f - 8.0f * high, 50.0f - high};
}

// A number from 0 to 1 out of 8 bits of a dice.
float part(uint32_t dice, int bits) { return float((dice >> bits) & 255u) * (1.0f / 255.0f); }

// Snowflakes that fall in lanes along the step, swinging a little from side to side.
struct SnowKind {
  float lane, size, swing;  // along the step: how wide a lane is, half a flake, and how far it swings
  float apart;              // steps from one flake to the next in a lane
  uint32_t falls;           // flakes that pass in a lane in one round of the effect clock
  float high;               // half a flake's height, in steps
  float share;              // of the places for a flake that have one
  uint32_t seed;
};
class Snow {
 public:
  Snow(const SnowKind& kind, const FrameInfo& f, uint8_t step)
      : kind_(kind), t_(f.t), fallen_(f.t * (float(kind.falls) / float(kEffectClockS)) + float(step) / kind.apart),
        lanes_(1.0f / kind.lane), sharp_(1.0f / kind.size) {}

  // How much of a flake there is at a place along the step, 0 to 1.
  float at(float x) {
    const int lane = wholeBelow(x * lanes_);
    if (lane != lane_) enter(lane);
    return light_ > 0.0f ? light_ * bump((x - middle_) * sharp_, 1.0f) : 0.0f;
  }

 private:
  void enter(int lane) {
    lane_ = lane;
    light_ = 0.0f;
    const uint32_t own = hash32(kind_.seed + uint32_t(lane + 512) * 7919u);
    const float fall = fallen_ + float(own & 65535u) * (1.0f / 65536.0f);
    const uint32_t flake = hash32(own ^ (uint32_t(fall) % kind_.falls * 0x9E3779B9u));
    if (part(flake, 24) > kind_.share) return;
    const float above = (wrap01(fall) - 0.5f) * kind_.apart + (2.0f * part(flake, 0) - 1.0f) * (kind_.apart * 0.5f - kind_.high);
    light_ = smoothstep(1.0f - std::fabs(above) / kind_.high);
    middle_ = (float(lane) + 0.5f) * kind_.lane + (2.0f * part(flake, 8) - 1.0f) * (kind_.lane * 0.5f - kind_.size - kind_.swing) +
              kind_.swing * turn(part(flake, 16) + t_ / 16.0f);
  }

  const SnowKind& kind_;
  const float t_, fallen_, lanes_, sharp_;
  int lane_ = -1000;
  float light_ = 0.0f, middle_ = 0.0f;
};

void christmasTree(const FrameInfo& f, uint8_t step, const Row& row) {
  const float y = rowOf(f, step), overStar = y - 12.6f;
  const float glow = 0.7f * smoothstep(1.0f - std::fabs(overStar) / 2.2f);
  const float star = smoothstep(1.0f - std::fabs(overStar + 0.1f)), core = smoothstep(1.5f - std::fabs(overStar));
  // Three tiers of branches, each wider and lighter towards its lower edge.
  const float down = 1.0f - y / 12.0f, tier = wrap01(down * 3.0f);
  const float wide = down > 0.0f ? 0.14f + 0.62f * down + 0.27f * tier : 0.0f, narrow = wide > 0.0f ? 1.0f / wide : 0.0f;
  const float light = 0.74f + 0.26f * tier;
  // A string of bulbs winds round it, six to a turn, a red ball and a golden light in turn. Up
  // to four of them are on the side that faces us.
  struct Bulb {
    float x, sharp, light;
    Color color;
  };
  Bulb bulbs[4];
  int shown = 0;
  const float wound = y * 0.54f + f.t / 16.0f;
  const int first = wholeBelow(wound - 1.5f);
  for (int n = first; n < first + 4 && wide > 0.0f; ++n) {
    const float round = (float(n) + 0.5f - wound) / 6.0f;  // from the front, in turns
    if (std::fabs(round) >= 0.25f) continue;
    const bool ball = (n & 1) != 0;
    bulbs[shown++] = {wide * turn(round), 1.0f / ((0.065f + 0.09f * wide) * (ball ? 1.15f : 1.0f)), smoothstep(1.5f * turn(round + 0.25f)),
                      ball ? Color{205, 4, 2} : Color{225, 130, 40}};
  }
  row.paint([&](float x) {
    const float fold = wave(2.0f * x + 0.1f * turn(0.7f * x));
    Color color = mix(scale({92, 1, 8}, y > 11.0f ? 0.72f + 0.28f * fold : 0.56f + 0.24f * fold), {135, 54, 6}, glow * bump(x, 0.62f));
    const float inside = wide - std::fabs(x);
    if (inside > -0.03f) {
      Color tree = scale({3, 80, 28}, light * (0.82f + 0.18f * root(larger(1.0f - squared(x * narrow), 0.0f))));
      for (int i = 0; i < shown; ++i) tree = mix(tree, bulbs[i].color, bulbs[i].light * bump((x - bulbs[i].x) * bulbs[i].sharp, 1.0f));
      color = mix(color, tree, edge(inside, 0.06f));
    }
    return mix(color, {255, 180, 74}, larger(star * bump(x, 0.28f), core * bump(x, 0.11f)));
  });
}

void snowman(const FrameInfo& f, uint8_t step, const Row& row) {
  static const SnowKind far{0.25f, 0.06f, 0.02f, 5.0f, 300, 1.0f, 0.55f, 37}, near{0.4f, 0.08f, 0.06f, 6.4f, 360, 1.2f, 0.6f, 11};
  static const Color coal{8, 9, 50}, red{195, 4, 3};
  Snow farSnow(far, f, step), nearSnow(near, f, step);
  const float y = rowOf(f, step);
  const Color sky = y < 1.0f ? Color{30, 40, 68} : nightSky(y);
  // Three balls of snow, the light coming from the upper left.
  const bool low = y < 4.0f, middle = y < 7.0f;
  const float size = low ? 0.86f : middle ? 0.64f : 0.46f, small = 1.0f / size;
  const float up = (y * kRise - (low ? 0.8f : middle ? 2.0f : 2.97f)) * small;
  const float half = up * up < 1.0f ? size * std::sqrt(1.0f - up * up) : -1.0f;
  // He looks to one side for a while, then to the other; the scarf waves in the wind.
  const float looks = 0.045f * (2.0f * smoothstep(0.5f + 0.9f * turn(f.t / 16.0f)) - 1.0f);
  const float end = 0.27f + (7.0f - y) * 0.04f * turn(y * 0.1f + f.t * 0.125f);
  row.paint([&](float x) {
    Color color = y < 1.0f ? sky : add(sky, scale({45, 60, 88}, farSnow.at(x)));
    const float inside = half - std::fabs(x);
    if (inside > -0.03f) {
      const float light = clamp01(1.0f - 0.52f * (squared(x * small + 0.4f) + squared(up - 0.4f)));
      color = mix(color, mix({18, 28, 66}, {104, 110, 124}, light), edge(inside, 0.06f));
    }
    switch (int(y)) {
      case 2: case 3: color = mix(color, coal, bump(x, 0.08f)); break;  // buttons
      case 5: color = mix(color, coal, bump(x, 0.08f));
        [[fallthrough]];
      case 6: color = mix(color, scale(red, 0.85f), edge(0.09f - std::fabs(x - end), 0.1f)); break;  // the scarf's end
      case 7: color = mix(color, red, edge(0.4f - std::fabs(x), 0.06f)); break;  // scarf
      case 8: color = mix(color, {230, 58, 2}, edge(0.1f - std::fabs(x - 0.04f - looks), 0.1f)); break;  // nose
      case 9: color = mix(color, coal, bump(std::fabs(x - looks) - 0.15f, 0.09f)); break;  // eyes
      case 10: color = mix(color, {160, 120, 84}, edge(0.4f - std::fabs(x), 0.06f)); break;  // hat
      case 11: color = mix(color, red, edge(0.31f - std::fabs(x), 0.06f)); break;
      case 12: color = mix(color, red, edge(0.18f - std::fabs(x), 0.06f)); break;
      case 13: color = mix(color, {190, 146, 104}, bump(x, 0.14f)); break;
      default: break;
    }
    return mix(color, {150, 160, 185}, 0.85f * nearSnow.at(x));
  });
}

void streetLamp(const FrameInfo& f, uint8_t step, const Row& row) {
  static const SnowKind far{0.3f, 0.08f, 0.04f, 5.4f, 300, 1.1f, 0.8f, 23}, near{0.46f, 0.13f, 0.06f, 7.2f, 300, 1.45f, 0.75f, 11};
  Snow farSnow(far, f, step), nearSnow(near, f, step);
  const float y = rowOf(f, step), below = 12.6f - y;
  const Color sky = nightSky(y), light = scale({140, 60, 10}, 1.0f - 0.048f * below);
  const float gust = 0.1f * turn(y * 0.03f + f.t / 32.0f);
  row.paint([&](float x) {
    float cone = 0.0f, dark = 1.0f;
    if (below > 0.0f) {
      const float inside = below * 0.07f + 0.16f - std::fabs(x);
      cone = edge(inside - 0.05f, 0.34f);
      dark = 1.0f - 0.85f * edge(inside + 0.04f, 0.34f);
    }
    Color color = add(scale(sky, dark), scale(light, cone));
    color = mix(color, mix({40, 56, 102}, {225, 138, 56}, cone), farSnow.at(x + 0.5f * gust));
    color = mix(color, mix({86, 102, 142}, {255, 196, 116}, cone), nearSnow.at(x + gust));
    if (y < 1.0f) color = mix(color, mix({34, 44, 74}, {165, 92, 34}, bump(x, 1.25f)), 0.85f);
    if (y > 12.0f) color = mix(color, {255, 186, 88}, y > 13.0f ? 0.6f * bump(x, 0.16f) : bump(x, 0.3f));
    return color;
  });
}

void present(const FrameInfo& f, uint8_t step, const Row& row) {
  const float at = float(step) + 0.5f, up = at * kRise, steps = float(f.steps), high = at / steps;
  const float lidTop = steps * 0.714f, lidFoot = steps * 0.57f, bow = (at - lidTop) * kRise;
  const bool lid = at > lidFoot, shadow = !lid && at + 1.0f > lidFoot;
  // Two loops lean outwards from the knot.
  const float loops = 1.0f - squared((bow - 0.7f) * (1.0f / 0.74f)), loopWide = loops > 0.0f ? 0.37f * std::sqrt(loops) : -1.0f;
  const float knot = edge(0.36f - bow, 0.2f);
  row.paint([&](float x) -> Color {
    const float side = std::fabs(x), gleam = wave(x * 0.55f - up * 0.35f + f.t * 0.125f);
    const Color ribbon{205.0f + 50.0f * gleam, 88.0f + 102.0f * gleam, 6.0f + 74.0f * gleam};
    if (bow >= 0.0f) {
      const float loop = loopWide > 0.0f ? edge(loopWide - std::fabs(side - bow * 0.34f - 0.24f), 0.09f) : 0.0f;
      return mix({3.0f - 2.0f * high, 56.0f - 6.0f * high, 16.0f + 2.0f * high}, ribbon, larger(loop, knot * edge(0.2f - side, 0.08f)));
    }
    const float light = wave(x * 0.25f + up * 0.16f - f.t / 16.0f);
    const Color box = shadow ? Color{62, 0, 3}
                      : lid  ? Color{225.0f + 30.0f * light, 4.0f + 10.0f * light, 8.0f + 6.0f * light}
                             : Color{120.0f + 70.0f * light, light, 4.0f + 2.0f * light};
    return mix(box, ribbon, edge(0.2f - side, 0.07f));
  });
}

void giftRibbon(const FrameInfo& f, uint8_t step, const Row& row) {
  const float up = float(step) * kRise, winding = up * 0.205f - f.t / 32.0f;
  const float sideways = turn(winding), facing = turn(winding + 0.25f), flat = std::fabs(facing);
  const float swing = 0.46f + 0.08f * turn(up * 0.11f + f.t / 64.0f + 0.25f);
  const float half = 0.14f + 0.27f * flat, narrow = 1.0f / half;
  const float outside = edge(facing, 0.8f);  // 1: its red outside faces us; 0: its golden inside
  NoiseRow noise(3);
  row.paint([&](float x) {
    const float off = x - sideways * swing;
    const float leaves = noise.at(x * 1.1f + 4.0f, up * 0.7f + f.t / 16.0f);
    const float shadow = 1.0f - 0.25f * edge(half - std::fabs(off - 0.16f - 0.26f * facing * swing), 0.34f);
    const Color green = scale({2.0f + 3.0f * leaves, 56.0f + 34.0f * leaves, 13.0f + 9.0f * leaves}, shadow);
    const float cover = edge(half - std::fabs(off), 0.3f);
    if (cover <= 0.0f) return green;
    const float light = clamp01(0.55f + 0.45f * flat - 0.3f * off * narrow);
    const float gleam = 1.0f / (1.0f + 12.0f * squared(0.75f * sideways + 0.55f * off * narrow + 0.35f));
    const Color red = mix(mix({130, 0, 2}, {230, 8, 5}, light), {255, 100, 62}, 0.75f * gleam);
    const Color golden = mix(mix({130, 48, 4}, {235, 118, 22}, light), {255, 194, 98}, 0.6f * gleam);
    return mix(green, mix(golden, red, outside), cover);
  });
}

void christmasStar(const FrameInfo& f, uint8_t step, const Row& row) {
  const float y = rowOf(f, step), over = y - 10.5f, distance = squared(over * kRise);
  // Four points, the lower one drawn out into a tail that shimmers.
  const bool tail = over < 0.0f;
  const float reach = 1.0f - std::sqrt(clamp01(std::fabs(over) / (tail ? 11.0f : 3.7f)));
  const float half = reach * reach * 0.92f * (0.93f + 0.07f * turn(f.t * 0.125f)) + (tail ? 0.065f : 0.0f);
  const float soft = 1.0f / (half * 0.95f + 0.05f), tip = tail ? 1.0f : smoothstep(reach * 6.0f);
  const float strength = tail ? (0.55f + 0.45f * smoothstep(1.0f + over / 11.0f)) * (0.8f + 0.2f * turn(over * 0.16f + f.t * 0.25f)) : 1.0f;
  const Color sky = nightSky(y);
  // Small stars, at most one in an eighth of the half step.
  int place = -1;
  float star = 0.0f, middle = 0.0f;
  auto enter = [&](int next) {
    place = next;
    star = 0.0f;
    const uint32_t dice = hash32(15u + uint32_t(step) * 7919u + uint32_t(place) * 131u);
    if (part(dice, 0) > 0.24f) return;
    const float blink = wrap01(part(dice, 16) + f.t * 0.125f);
    const float lit = blink < 0.12f ? smoothstep(blink * (1.0f / 0.12f)) : 1.0f - smoothstep((blink - 0.12f) * (1.0f / 0.6f));
    star = (0.55f + 0.45f * part(dice, 24)) * (0.35f + 0.65f * lit);
    middle = float(place) + 0.3f + 0.4f * part(dice, 8);
  };
  row.paint([&](float x) {
    const float at = (x + 1.0f) * 8.0f;
    if (int(at) != place) enter(int(at));
    const float away = x * x + distance, near = 1.0f / (1.0f + 5.0f * away);
    Color color = add(sky, scale({120, 50, 4}, 0.8f * near * near));
    if (star > 0.0f) color = add(color, scale({95, 105, 130}, star * bump(at - middle, 0.42f) * smoothstep(away * 1.4f - 0.4f)));
    const float cover = tip * smoothstep((half - std::fabs(x)) * soft + 0.3f);
    color = add(scale(color, 1.0f - 0.9f * cover), scale({190.0f + 65.0f * near, 92.0f + 104.0f * near, 14.0f + 90.0f * near}, cover * strength));
    if (y < 2.0f) {  // the lights of the town
      const float town = (y < 1.0f ? 0.85f : 0.4f) * bump(x, 0.55f);
      color = add(scale(color, 1.0f - 0.85f * clamp01(2.0f * town)), scale({135, 62, 10}, town));
    }
    return color;
  });
}

// A curtain of light: rays that rise from a waving foot.
class Curtain {
 public:
  Curtain(float foot, float drift, float strength, uint32_t seed, const Color (&colors)[4], float t)
      : foot_(foot), moved_(t * drift), strength_(strength), t_(t), colors_(colors), waves_(seed), rays_(seed + 1) {}

  Color before(Color behind, float x, float up) {
    const float fold = waves_.at(x * 0.75f + moved_, t_ / 16.0f + 3.0f), over = up - foot_ - 2.2f * (fold - 0.5f);
    if (over < -0.45f) return behind;
    const float ray = rays_.at(2.0f * moved_ + x * 4.4f + fold * 2.0f, t_ * 0.125f);
    const float fading = larger(over, 0.0f) / (0.4f + 2.1f * ray * ray);
    const float light = strength_ * ramp(-0.45f, 0.35f, over) * (0.16f + 0.84f * ray) / (1.0f + fading * fading);
    return mix(behind, blend(colors_, over * (1.0f / 1.6f)), clamp01(light));
  }

 private:
  const float foot_, moved_, strength_, t_;
  const Color (&colors_)[4];  // from the foot up
  NoiseRow waves_, rays_;
};

void northernLights(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color farColors[] = {{0, 104, 106}, {0, 62, 150}, {24, 12, 180}, {62, 0, 160}};
  static const Color nearColors[] = {{64, 255, 16}, {0, 220, 62}, {0, 120, 140}, {40, 14, 190}};
  const float up = float(step) * kRise, top = (f.steps > 1 ? float(f.steps - 1) : 1.0f) * kRise, high = up / top;
  const Color sky{3.0f * high, 5.0f - 5.0f * high, 53.0f + high};
  Curtain far(top * 0.68f, 1.0f / 16.0f, 0.75f, 21, farColors, f.t), near(top * 0.26f, -1.0f / 16.0f, 1.25f, 31, nearColors, f.t);
  row.paint([&](float x) { return near.before(far.before(sky, x, up), x, up); });
}

// Paper lanterns in lanes along the step, rising one after another.
struct LanternKind {
  int lanes;
  float apart;     // from one to the next in a lane, in half widths of the staircase
  uint32_t rises;  // lanterns that pass in a lane in one round of the effect clock
  float size, strength;
  uint32_t seed;
};
class Lanterns {
 public:
  Lanterns(const LanternKind& kind, const FrameInfo& f, float up)
      : kind_(kind), risen_(up / kind.apart - f.t * (float(kind.rises) / float(kEffectClockS)) + float(kind.rises)),
        half_(1.0f / float(kind.lanes)), small_(1.0f / kind.size) {}

  Color before(Color behind, float x) {
    const int asked = int((x + 1.0f) * 0.5f * float(kind_.lanes)), lane = asked < kind_.lanes ? asked : kind_.lanes - 1;
    if (lane != lane_) enter(lane);
    if (halo_ <= 0.0f) return behind;
    const float aside = std::fabs(x - lantern_) * small_;
    const float halo = halo_ * smoothstep((half_ - std::fabs(x - middle_)) * 2.0f * small_) / (1.0f + 1.3f * aside * aside);
    const Color lit = mix(behind, {196, 34, 2}, halo);
    const float body = body_ > 0.0f ? body_ * smoothstep((shape_ - aside) * (1.0f / 0.6f) + 0.35f) : 0.0f;
    // Brighter at the foot, where it burns.
    return body > 0.0f ? mix(lit, mix({215, 42, 2}, {255, 190, 86}, clamp01(flame_ - 0.26f * aside)), body) : lit;
  }

 private:
  void enter(int lane) {
    lane_ = lane;
    const float rise = float(lane) * 0.618f + risen_;
    const float over = kind_.apart * (wrap01(rise) - 0.5f) * small_, far = std::fabs(over);
    halo_ = 0.42f * kind_.strength * smoothstep(1.0f - far * (1.0f / 2.8f));
    body_ = kind_.strength * smoothstep((2.0f - far) * (1.0f / 1.6f));
    shape_ = 1.02f - 0.15f * squared(over - 0.4f);
    flame_ = 0.62f - 0.42f * over;
    const uint32_t dice = hash32((kind_.seed << 20) + uint32_t(lane) + (uint32_t(rise) % kind_.rises << 6));
    middle_ = (2.0f * float(lane) + 1.0f) * half_ - 1.0f;
    lantern_ = middle_ + larger(half_ - 1.3f * kind_.size, 0.0f) * (float(dice & 65535u) * (2.0f / 65536.0f) - 1.0f);
  }

  const LanternKind& kind_;
  const float risen_, half_, small_;
  int lane_ = -1;
  float halo_ = 0.0f, body_ = 0.0f, shape_ = 0.0f, flame_ = 0.0f, middle_ = 0.0f, lantern_ = 0.0f;
};

void paperLanterns(const FrameInfo& f, uint8_t step, const Row& row) {
  static const LanternKind farKind{4, 2.2f, 128, 0.11f, 0.5f, 51}, nearKind{2, 3.0f, 190, 0.32f, 1.0f, 53};
  const float up = float(step) * kRise, high = clamp01(float(step) / (0.6f * (f.steps > 1 ? float(f.steps - 1) : 1.0f)));
  const Color sky{5.0f - 5.0f * high, 5.0f + 2.0f * high, 62.0f - 5.0f * high};
  Lanterns far(farKind, f, up), near(nearKind, f, up);
  row.paint([&](float x) { return near.before(far.before(sky, x), x); });
}

void candyCane(const FrameInfo& f, uint8_t step, const Row& row) {
  const float climb = (float(step) + 0.5f) * (kRise / 2.45f) - f.t / 16.0f;
  row.paint([&](float x) {
    // A round stick, the light coming from the left.
    const float side = x * 0.97f, front = root(1.0f - side * side);
    const float light = 0.27f + 0.73f * clamp01(front * 0.86f - 0.42f * side);
    const float stripe = edge(0.28f - std::fabs(wrap01(climb - 2.0f * direction(front, side)) - 0.5f), 0.12f);
    return scale(mix({190, 140, 90}, {190, 2, 5}, stripe), light);
  });
}

}  // namespace

bool drawChristmasPicture(EffectId id, const FrameInfo& f, uint8_t step, const Row& row) {
  switch (id) {
    case EffectId::ChristmasTree:  christmasTree(f, step, row); break;
    case EffectId::Snowman:        snowman(f, step, row); break;
    case EffectId::Present:        present(f, step, row); break;
    case EffectId::StreetLamp:     streetLamp(f, step, row); break;
    case EffectId::ChristmasStar:  christmasStar(f, step, row); break;
    case EffectId::GiftRibbon:     giftRibbon(f, step, row); break;
    case EffectId::PaperLanterns:  paperLanterns(f, step, row); break;
    case EffectId::NorthernLights: northernLights(f, step, row); break;
    case EffectId::CandyCane:      candyCane(f, step, row); break;
    default:                       return false;
  }
  for (uint16_t i = 0; i < row.count; ++i) row.colors[i] = neverDark(row.colors[i]);
  return true;
}

}  // namespace stairs
