#include "stairs/picture.h"

// Gradients and shows for any occasion, each as large as the whole staircase. They come from the
// simulator, where the ones to keep were picked.

namespace stairs {

namespace {

// ---------------------------------------------------------------- Ukraine

void ukrainianFlag(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color blue{0, 48, 255}, yellow{255, 150, 0};
  const float y = placeOf(f, step).y, wind = f.t / 8.0f;
  row.paint([&](float x) {
    const float seam = 0.5f + 0.035f * turn(x * 0.4f - wind);
    const float fold = turn(x * 0.55f + y * 0.6f - wind), small = turn(x * 1.1f - y * 0.4f - 1.5f * wind);
    return scale(mix(yellow, blue, ramp(-0.05f, 0.05f, y - seam)), 0.76f + 0.18f * fold + 0.06f * small);
  });
}

void carpathians(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color dawn[] = {{255, 130, 20}, {255, 70, 50}, {190, 30, 130}, {50, 30, 210}, {10, 30, 170}};
  struct Ridge {
    float height, rough, at;
    Color color;
  };
  static const Ridge ridges[] = {{0.56f, 0.10f, 0.1f, {70, 30, 190}}, {0.40f, 0.09f, 0.47f, {0, 80, 150}},
                                 {0.24f, 0.08f, 0.8f, {0, 105, 45}}, {0.09f, 0.05f, 0.3f, {6, 70, 8}}};
  constexpr float kEdge = 0.035f;
  const Place p = placeOf(f, step);
  const float glow = 0.08f * turn(f.t / 64.0f), high = squared(p.Y - 0.12f - glow);
  // Nothing behind a ridge that hides the whole step has to be drawn, nor one that ends below it.
  const Ridge* nearest = nullptr;
  for (const Ridge& r : ridges) {
    if (p.y < r.height - r.rough - kEdge) nearest = &r;
  }
  if (nearest != nullptr) {
    row.paint([&](float) { return nearest->color; });
  } else {
    const Color sky = blend(dawn, (p.y - 0.42f) * (1.0f / 0.58f) + glow);
    row.paint([&](float x) { return add(sky, scale({200, 90, 10}, fade((squared(x * kHalfWidth - 0.18f) + high) * 25.0f))); });
  }
  for (const Ridge& r : ridges) {
    if ((nearest != nullptr && &r < nearest) || p.y > r.height + r.rough + kEdge) continue;
    // Mist lies in the valley in front of every ridge and drifts.
    NoiseRow mist(33);
    const float drift = f.t / 16.0f;
    row.paintOver([&](float x, Color behind) {
      const float depth = r.height + r.rough * (0.65f * turn(x * 0.45f + r.at) + 0.35f * turn(x * 1.15f + r.at * 3.0f)) - p.y;
      if (depth <= -kEdge) return behind;
      const float thick = 0.55f * mist.at(x * 1.4f + drift, r.at * 40.0f + drift) * ramp(0.02f, 0.20f, depth);
      return mix(behind, mix(r.color, {150, 110, 150}, thick), ramp(-kEdge, kEdge, depth));
    });
  }
}

// ---------------------------------------------------------------- gradients

void turningGradient(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color colors[] = {{255, 0, 100}, {255, 110, 0}, {0, 200, 140}, {30, 60, 255}, {150, 0, 255}};
  const float across = 0.315f * turn(f.t / 64.0f);
  const float up = (placeOf(f, step).y - 0.5f) * 0.7125f * turn(f.t / 64.0f + 0.25f) + f.t / 128.0f;
  row.paint([&](float x) { return loop(colors, x * across + up); });
}

void watercolour(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color paints[] = {{0, 120, 255}, {255, 20, 90}, {255, 145, 0}, {0, 200, 120}, {140, 0, 255}, {255, 70, 20}};
  struct Blot {
    float x, high, place;
    NoiseRow rim{82};
  };
  Blot blots[6];
  const Place p = placeOf(f, step);
  for (uint32_t n = 0; n < 6; ++n) {
    const float own = random01(n + 300u);
    blots[n].x = 0.45f * turn(f.t / (n & 1u ? 64.0f : 128.0f) + own);
    blots[n].high = squared((p.Y - p.half * 0.95f * turn(f.t / 128.0f + own * 7.0f + float(n) * (1.0f / 6.0f))) / p.tall);
    blots[n].place = own * 40.0f;
  }
  row.paint([&](float x) {
    Color sum{0, 0, 0};
    float weights = 1e-4f;
    for (int n = 0; n < 6; ++n) {
      Blot& blot = blots[n];
      const float rim = 0.25f * (blot.rim.at(x * 2.0f + blot.place, float(step) * 0.7f) - 0.5f);
      const float w = fade(7.0f * (root(squared(x * kHalfWidth - blot.x) + blot.high) + rim));
      sum = {sum.r + paints[n].r * w, sum.g + paints[n].g * w, sum.b + paints[n].b * w};
      weights += w;
    }
    return scale(sum, 1.0f / weights);
  });
}

void satin(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color cloth[] = {{210, 0, 60}, {150, 0, 200}, {0, 70, 230}, {0, 160, 120}, {220, 90, 0}};
  const Place p = placeOf(f, step);
  const float hang = 0.35f * turn(p.Y * 0.35f + f.t / 64.0f) + 0.15f * turn(p.Y * 0.8f - f.t / 64.0f);
  const Color color = loop(cloth, p.y * 0.15f + f.t / 128.0f);
  row.paint([&](float x) {
    const float fold = wave(x * 0.75f + hang);
    return mix(scale(color, 0.42f + 0.58f * fold), {255, 215, 200}, 0.5f * ramp(0.78f, 1.0f, fold));
  });
}

void hourglass(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color colors[] = {{255, 150, 20}, {255, 40, 60}, {170, 0, 200}, {20, 60, 255}, {0, 190, 200}, {190, 170, 20}};
  const float y = placeOf(f, step).y, waist = 0.07f + 0.40f * smoothstep(std::fabs(y - 0.5f) * 2.0f);
  const Color outside = scale(loop(colors, y * 0.4f - f.t / 64.0f + 0.5f), 0.34f);
  NoiseRow grains(83);
  row.paint([&](float x) {
    const float past = std::fabs(x * kHalfWidth) - waist;
    if (past >= 0.05f) return outside;
    const float grain = 0.88f + 0.12f * grains.at(x * 6.0f, float(step) * 0.9f + f.t * 0.25f);
    const Color sand = loop(colors, y * 0.8f + 0.35f * x * x * (y - 0.5f) + f.t / 32.0f);
    return mix(outside, scale(sand, grain), ramp(0.05f, -0.05f, past));
  });
}

void ripplePool(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color colors[] = {{0, 60, 200}, {0, 170, 200}, {60, 230, 170}, {120, 90, 255}, {60, 0, 200}};
  static const float drops[4][2] = {{-0.35f, -0.75f}, {0.4f, -0.2f}, {-0.25f, 0.35f}, {0.3f, 0.85f}};
  const Place p = placeOf(f, step);
  float high[4];
  for (int n = 0; n < 4; ++n) high[n] = squared(p.Y - drops[n][1] * p.half);
  row.paint([&](float x) {
    float sum = 0.0f;
    for (int n = 0; n < 4; ++n) {
      sum += turn(root(squared(x * kHalfWidth - drops[n][0]) + high[n]) * 1.7f - f.t / 16.0f + drops[n][0]);
    }
    return scale(loop(colors, sum * 0.10f + p.y * 0.4f + f.t / 128.0f), 0.55f + 0.45f * ramp(-2.2f, 2.2f, sum));
  });
}

// The sun climbs over the stairs, sets, and the moon follows: a day in 128 s.
void dayAndNight(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color low[] = {{255, 90, 20}, {90, 170, 255}, {70, 160, 255}, {255, 80, 10}, {70, 10, 110}, {30, 10, 90}};
  static const Color high[] = {{60, 40, 190}, {0, 80, 255}, {0, 70, 255}, {110, 20, 150}, {6, 6, 85}, {4, 10, 80}};
  const Place p = placeOf(f, step);
  const float day = wrap01(f.t / 128.0f), night = ramp(0.15f, 0.7f, -turn(day + 0.04f));
  const Color sky = mix(loop(low, day), loop(high, day), smoothstep(p.y));
  row.paint([&](float x) {
    if (night <= 0.0f || random01(uint32_t(step) * 977u + bulbAt(x, 300.0f)) <= 0.93f) return sky;
    return mix(sky, {190, 190, 255}, night * (0.35f + 0.35f * wave(f.t / 8.0f + x * 3.7f)));
  });
  for (int moon = 0; moon < 2; ++moon) {
    const float a = day + (moon ? 0.5f : 0.0f), near = 1.0f / p.tall;
    const float up = (p.Y - (p.half + 0.35f) * (1.45f * turn(a) - 0.75f)) * near;
    if (std::fabs(up) > 1.05f) continue;  // out of sight from this step
    const float aside = 0.27f * turn(a + 0.25f);
    const Color body = moon ? Color{190, 200, 255} : Color{255, 175, 40};
    row.paintOver([&](float x, Color behind) {
      const float r = length((x * kHalfWidth + aside) * near, up);
      return mix(mix(behind, body, 0.45f * bell(r, 0.42f)), body, ramp(0.36f, 0.08f, r));
    });
  }
}

void cottonCandy(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color colors[] = {{255, 50, 110}, {255, 110, 60}, {255, 60, 150}, {130, 60, 255}, {30, 130, 255}, {120, 80, 255}};
  const float y = placeOf(f, step).y;
  NoiseRow puffs(41);
  row.paint([&](float x) {
    const float puff = puffs.at(x * 0.9f + f.t / 16.0f, float(step) * 0.4f) - 0.5f;
    return loop(colors, y * 0.7f + x * 0.12f + 0.35f * puff - f.t / 32.0f);
  });
}

void peacock(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color colors[] = {{0, 130, 140}, {0, 190, 60}, {190, 150, 0}, {0, 150, 90}, {0, 60, 230}, {90, 0, 210}};
  const float y = placeOf(f, step).y;
  row.paint([&](float x) {
    const float side = std::fabs(x), eye = wave(y * 3.0f - side * 0.6f - f.t / 16.0f);
    return scale(loop(colors, y * 0.8f - side * 0.22f - f.t / 32.0f), 0.62f + 0.38f * eye);
  });
}

void oceanDepth(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color water[] = {{4, 0, 80}, {0, 24, 150}, {0, 80, 190}, {0, 160, 170}, {60, 230, 170}};
  const float y = placeOf(f, step).y, slant = y * 0.35f + 0.15f * turn(f.t / 32.0f);
  NoiseRow bends(42), nets(43);
  row.paint([&](float x) {
    const float bend = bends.at(x * 1.1f + f.t / 16.0f, float(step) * 0.5f);
    const float net = nets.at(x * 2.4f + bend * 1.5f - f.t / 16.0f, float(step) * 0.75f + f.t * 0.125f);
    const float light = 1.0f - ramp(0.0f, 0.22f, std::fabs(net - 0.5f)), ray = wave(x * 0.8f + slant);
    return add(blend(water, y + 0.04f * turn(f.t / 16.0f + x * 0.4f)), scale({60, 170, 150}, y * (0.5f * light + 0.35f * ray * ray)));
  });
}

void fireAndIce(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color fire[] = {{255, 140, 20}, {255, 70, 0}, {225, 14, 0}};
  static const Color ice[] = {{120, 190, 255}, {0, 110, 255}, {0, 30, 190}};
  const float y = placeOf(f, step).y, middle = 0.5f + 0.14f * turn(f.t / 32.0f);
  NoiseRow flames(44), frost(45), fronts(46);
  row.paint([&](float x) {
    const float over = y - middle - 0.16f * (fronts.at(x * 1.4f + 9.0f, f.t * 0.0625f) - 0.5f);  // the front
    Color warm{0, 0, 0}, cold{0, 0, 0};
    if (over < 0.08f) warm = blend(fire, y * (1.0f / 0.55f) + 0.7f * (flames.at(x * 1.6f, float(step) * 0.55f - f.t * 0.25f) - 0.5f));
    if (over > -0.08f) cold = blend(ice, 1.15f - (1.0f - y) * (1.0f / 0.6f) + 0.6f * (frost.at(x * 2.2f + f.t / 16.0f, float(step) * 0.8f) - 0.5f));
    return add(mix(warm, cold, ramp(-0.08f, 0.08f, over)), scale({120, 60, 130}, bell(over, 0.07f)));
  });
}

void soapBubble(const FrameInfo& f, uint8_t step, const Row& row) {
  const float y = placeOf(f, step).y;
  NoiseRow wide(47), fine(48);
  row.paint([&](float x) -> Color {
    const float a = wide.at(x * 0.8f + f.t / 16.0f, float(step) * 0.33f);
    const float b = fine.at(x * 1.1f + a * 1.3f, float(step) * 0.45f - f.t / 16.0f);
    const float film = 0.8f * b + 0.35f * a + y * 0.45f - f.t / 128.0f;
    return {18.0f + 232.0f * squared(wave(film)), 13.5f + 174.0f * squared(wave(film + 0.33f)), 18.0f + 232.0f * squared(wave(film + 0.62f))};
  });
}

void rainbowGarland(const FrameInfo& f, uint8_t step, const Row& row) {
  const float y = placeOf(f, step).y;
  row.paint([&](float x) {
    const float wind = wave(y * 4.0f + x * 0.45f - f.t / 16.0f);
    return scale(loop(kNeon, y * 1.1f + x * 0.16f - f.t / 32.0f), 0.42f + 0.58f * smoothstep(wind));
  });
}

void retroSun(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color evening[] = {{255, 0, 80}, {190, 0, 150}, {70, 0, 190}, {20, 0, 120}};
  const Place p = placeOf(f, step);
  const float horizon = -p.half * 0.30f, up = p.Y - horizon, floor = ramp(0.04f, -0.06f, up);
  if (floor < 1.0f) {
    const Color sky = blend(evening, up / (p.half - horizon));
    // Dark bars sink through the lower half of the sun.
    const float bars = ramp(0.45f, 0.9f, wave(up * (1.0f / 0.36f) + f.t / 16.0f)) * ramp(0.75f, 0.25f, up);
    const Color sun = mix(mix({255, 0, 90}, {255, 170, 0}, ramp(0.0f, 0.95f, up)), {90, 0, 130}, 0.85f * bars);
    row.paint([&](float x) { return mix(sky, sun, ramp(0.04f, -0.04f, length(x * kHalfWidth, up - 0.5f) - 0.44f)); });
  } else {
    row.paint([](float) { return Color{40, 0, 110}; });
  }
  if (floor > 0.0f) {
    // The neon floor in front: lines that come towards the foot of the stairs.
    const float depth = clamp01(-up / (p.half + horizon)), spread = 2.2f / (0.45f + depth);
    const float line = 0.75f * ramp(0.55f, 1.0f, wave(2.6f * root(depth) - f.t / 16.0f));
    row.paintOver([&](float x, Color behind) {
      const float ray = 0.6f * ramp(0.75f, 1.0f, wave(x * spread + 0.25f));
      return mix(behind, mix({40, 0, 110}, {0, 170, 255}, clamp01(line + ray)), floor);
    });
  }
}

// ---------------------------------------------------------------- shows

void codeRain(const FrameInfo& f, uint8_t step, const Row& row) {
  constexpr uint32_t kFalls = 200;  // in one round of the effect clock
  const float y = placeOf(f, step).y;
  const Color dark = mix({0, 58, 24}, {0, 50, 50}, y);
  int column = -1;
  uint32_t signs = 0;
  float tails[2];
  Color inks[2];
  row.paint([&](float x) {
    const float at = (x + 1.0f) * 0.49999f * 12.0f;
    if (int(at) != column) {
      column = int(at);
      signs = hash32(uint32_t(column) * 101u + uint32_t(step) * 13u);
      for (int n = 0; n < 2; ++n) {
        const float fall = wrap01(f.t * (float(kFalls) / float(kEffectClockS)) + random01(uint32_t(column) * 3u + 70u) + 0.5f * float(n));
        const float above = y - 1.4f + 2.2f * fall;
        tails[n] = (above < 0.0f ? ramp(-0.34f, 0.0f, above) : fade(above * 4.2f)) * ramp(1.0f, 0.82f, fall);
        inks[n] = mix({0, 235, 50}, {170, 255, 170}, 0.8f * bell(above, 0.20f));
      }
    }
    // Three signs beside each other in every column.
    const float sign = 0.45f + 0.55f * random01(signs + uint32_t((at - float(column)) * 3.0f));
    return mix(mix(dark, inks[0], tails[0] * sign), inks[1], tails[1] * sign);
  });
}

void stainedGlass(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color glass[] = {{225, 0, 20}, {0, 50, 235}, {255, 140, 0}, {0, 160, 60}, {130, 0, 210}, {0, 150, 210}};
  const Place p = placeOf(f, step);
  // Every piece is what lies nearest to one of the points scattered over the window. For one
  // step, those of three rows and six columns are enough.
  struct Piece {
    float u, high;
    uint8_t color;
  };
  constexpr int kFirst = 8;
  Piece pieces[6][3];
  const float v = p.Y * (1.0f / 0.60f) + 10.0f;
  for (int a = 0; a < 6; ++a) {
    for (int b = 0; b < 3; ++b) {
      const int line = int(v) - 1 + b;
      const uint32_t cell = hash32(uint32_t(a + kFirst) * 1031u + uint32_t(line) * 7u);
      pieces[a][b] = {float(a + kFirst) + 0.15f + 0.7f * random01(cell), squared(v - float(line) - 0.15f - 0.7f * random01(cell + 1u)),
                      uint8_t(cell % 6u)};
    }
  }
  // The sun wanders behind it.
  const float sunX = 0.45f * turn(f.t / 64.0f), sunHigh = squared((p.Y - 0.8f * p.half * turn(f.t / 128.0f)) / p.tall);
  row.paint([&](float x) {
    const float u = x * (kHalfWidth / 0.44f) + 10.2f;
    float nearest = 81.0f, second = 81.0f;
    uint8_t color = 0;
    const int middle = int(u) - kFirst;
    for (int a = middle - 1; a <= middle + 1; ++a) {
      for (const Piece& piece : pieces[a]) {
        const float d = squared(u - piece.u) + piece.high;
        if (d < nearest) {
          second = nearest;
          nearest = d;
          color = piece.color;
        } else if (d < second) {
          second = d;
        }
      }
    }
    const float sun = fade((squared(x * kHalfWidth - sunX) + sunHigh) * (1.0f / 0.5625f));
    const Color lit = mix(scale(glass[color], 0.52f + 0.48f * sun), {255, 220, 170}, 0.08f * sun);
    return mix({58, 20, 80}, lit, ramp(0.04f, 0.20f, root(second) - root(nearest)));
  });
}

void pinwheel(const FrameInfo& f, uint8_t step, const Row& row) {
  static const Color paper[] = {{255, 0, 50}, {255, 130, 0}, {0, 190, 70}, {0, 90, 255}};
  const float Y = placeOf(f, step).Y;
  row.paint([&](float x) {
    const float X = x * kHalfWidth, r = length(X, Y), turned = direction(X, Y) - 0.22f * r + f.t / 64.0f;
    const float blade = smoothstep(1.0f - std::fabs(wrap01(turned * 8.0f) - 0.5f) * 2.0f);
    return mix(scale(loop(paper, turned), 0.45f + 0.55f * blade), {255, 215, 150}, bell(r, 0.11f));
  });
}

void neonTunnel(const FrameInfo& f, uint8_t step, const Row& row) {
  const Place p = placeOf(f, step);
  // Frames of the staircase's own shape.
  const float high = squared(squared(p.Y / p.half));
  row.paint([&](float x) {
    const float d = root(root(squared(x * x) + high)), frame = wave(d * 3.2f - f.t / 8.0f);
    return scale(loop(kNeon, d * 0.7f - f.t / 32.0f), 0.40f + 0.60f * frame * frame);
  });
}

void kaleidoscope(const FrameInfo& f, uint8_t step, const Row& row) {
  const float Y = placeOf(f, step).Y;
  row.paint([&](float x) {
    const float X = x * kHalfWidth, r = root(X * X + Y * Y + 0.004f);
    const float mirror = std::fabs(wrap01((direction(X, Y) + f.t / 128.0f) * 6.0f) - 0.5f) * 2.0f;
    const float glass = wave(r * 1.6f + mirror * 0.45f - f.t / 16.0f), cut = wave(r * 2.3f - mirror * 0.8f + f.t / 32.0f);
    return scale(loop(kNeon, r * 0.55f + mirror * 0.28f - f.t / 64.0f), 0.38f + 0.62f * smoothstep(0.55f * glass + 0.45f * cut));
  });
}

void jewelSparkle(const FrameInfo& f, uint8_t step, const Row& row) {
  constexpr uint32_t kGlows = 640;  // glows of 6.4 s in one round of the effect clock
  const float at = placeOf(f, step).y * 0.8f - f.t / 64.0f, glows = f.t * (float(kGlows) / float(kEffectClockS));
  row.paint([&](float x) {
    const Color color = loop(kNeon, at + x * 0.1f);
    const uint32_t bulb = hash32(uint32_t(step) * 4099u + bulbAt(x, 512.0f));
    const float phase = glows + float(bulb >> 8) * (1.0f / 16777216.0f);
    // Three glows in five light the bulb up, two of them with some white in the colour.
    const uint32_t dice = hash32(bulb ^ (uint32_t(phase) % kGlows * 0x9E3779B9u)) % 5u;
    if (dice > 2u) return scale(color, 0.40f);
    const Color bright = dice < 2u ? mix(color, {255, 200, 140}, 0.55f) : color;
    return mix(scale(color, 0.40f), bright, squared(turn(0.5f * wrap01(phase))));
  });
}

void beatingHeart(const FrameInfo& f, uint8_t step, const Row& row) {
  const Place p = placeOf(f, step);
  const float beat = 0.5f * wave(f.t * 0.25f) + 0.5f * wave(f.t * 0.5f - 0.1f);
  const float small = 1.0f / (0.40f + 0.020f * beat), y = (p.Y - p.half * 0.08f) * small + 0.10f;
  row.paint([&](float across) {
    // The curve (x^2 + y^2 - 1)^3 = x^2 y^3, turned into roughly the distance from it.
    const float x = std::fabs(across * kHalfWidth) * small, lobe = y - 0.62f * root(x + 0.02f);
    const float d = root(x * x + lobe * lobe * 0.95f) - 0.98f;
    Color around{0, 0, 0}, inside{0, 0, 0};
    if (d > -0.13f) around = scale(mix({150, 0, 110}, {60, 0, 170}, ramp(0.0f, 2.2f, d)), 0.45f + 0.55f * wave(d * 0.9f - f.t / 8.0f));
    if (d < 0.13f) inside = mix({255, 0, 20}, {255, 60, 70}, 0.35f * beat + 0.65f * ramp(-0.2f, -1.0f, d));
    return mix(around, inside, ramp(0.13f, -0.13f, d));
  });
}

void fireflies(const FrameInfo& f, uint8_t step, const Row& row) {
  const Place p = placeOf(f, step);
  const Color wood = mix({0, 62, 16}, {0, 52, 62}, p.y);
  NoiseRow leaves(51);
  row.paint([&](float x) { return mix(wood, {10, 95, 20}, 0.6f * leaves.at(x * 1.8f, float(step) * 0.7f + f.t / 16.0f)); });
  for (uint32_t n = 0; n < 12; ++n) {
    const float own = random01(n + 90u);
    const float up = p.Y - p.half * (0.75f * turn(f.t / 128.0f + own * 13.0f) + 0.25f * turn(f.t / 64.0f + own * 29.0f));
    const float glow = ramp(0.25f, 0.95f, wave(f.t * (n & 1u ? 1.0f / 16.0f : 5.0f / 64.0f) + own)) * bell(up / p.tall, 0.18f);
    if (glow < 0.002f) continue;  // out, or not near this step
    const float X = 0.43f * turn(f.t * float(1u + (n & 1u)) / 256.0f + own * 7.0f);
    row.paintOver([&](float x, Color behind) { return mix(behind, {225, 205, 30}, glow * bell(x * kHalfWidth - X, 0.10f)); });
  }
}

}  // namespace

bool drawShow(EffectId id, const FrameInfo& f, uint8_t step, const Row& row) {
  switch (id) {
    case EffectId::TurningGradient: turningGradient(f, step, row); return true;
    case EffectId::UkrainianFlag:   ukrainianFlag(f, step, row); return true;
    case EffectId::Kaleidoscope:    kaleidoscope(f, step, row); return true;
    case EffectId::OceanDepth:      oceanDepth(f, step, row); return true;
    case EffectId::RetroSun:        retroSun(f, step, row); return true;
    case EffectId::RipplePool:      ripplePool(f, step, row); return true;
    case EffectId::Watercolour:     watercolour(f, step, row); return true;
    case EffectId::Peacock:         peacock(f, step, row); return true;
    case EffectId::CottonCandy:     cottonCandy(f, step, row); return true;
    case EffectId::FireAndIce:      fireAndIce(f, step, row); return true;
    case EffectId::NeonTunnel:      neonTunnel(f, step, row); return true;
    case EffectId::JewelSparkle:    jewelSparkle(f, step, row); return true;
    case EffectId::Carpathians:     carpathians(f, step, row); return true;
    case EffectId::SoapBubble:      soapBubble(f, step, row); return true;
    case EffectId::Hourglass:       hourglass(f, step, row); return true;
    case EffectId::StainedGlass:    stainedGlass(f, step, row); return true;
    case EffectId::BeatingHeart:    beatingHeart(f, step, row); return true;
    case EffectId::CodeRain:        codeRain(f, step, row); return true;
    case EffectId::Satin:           satin(f, step, row); return true;
    case EffectId::Pinwheel:        pinwheel(f, step, row); return true;
    case EffectId::RainbowGarland:  rainbowGarland(f, step, row); return true;
    case EffectId::DayAndNight:     dayAndNight(f, step, row); return true;
    case EffectId::Fireflies:       fireflies(f, step, row); return true;
    default:                        return false;
  }
}

}  // namespace stairs
