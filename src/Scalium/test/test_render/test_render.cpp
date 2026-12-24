// Effects, fades, the power limit and the settings table.

#include <unity.h>

#include <cmath>
#include <cstring>
#include <vector>

#include "stairs/effects.h"
#include "stairs/noise.h"
#include "stairs/renderer.h"
#include "stairs/settings.h"
#include "stairs/walk.h"

using namespace stairs;

namespace {

constexpr uint8_t kSteps = 14;
constexpr uint16_t kLedsPerStep = 36;
constexpr uint16_t kLeds = kSteps * kLedsPerStep;

FrameInfo frameAt(float t, int8_t direction = 1, uint32_t seed = 7) {
  FrameInfo frame;
  frame.t = t;
  frame.steps = kSteps;
  frame.direction = direction;
  frame.warmth = 0.5f;
  frame.seed = seed;
  return frame;
}

// Calls check(look, frame, step, colour) for every LED of the looks from `firstLook` up to
// (not including) `endLook`, at a few moments and in both directions.
template <typename Check>
void forEveryLed(uint8_t firstLook, uint8_t endLook, Check check) {
  const float times[] = {0.0f, 0.37f, 5.2f, 61.9f, 900.4f, 4095.5f};
  for (uint8_t e = firstLook; e < endLook; ++e) {
    for (float t : times) {
      for (int8_t direction = -1; direction <= 1; direction += 2) {
        const FrameInfo frame = frameAt(t, direction, 1234u + e);
        for (uint8_t step = 0; step < kSteps; ++step) {
          for (int i = 0; i < kLedsPerStep; ++i) {
            const float across = 2.0f * float(i) / float(kLedsPerStep - 1) - 1.0f;
            check(EffectId(e), frame, step, effectColor(EffectId(e), frame, step, across));
          }
        }
      }
    }
  }
}

// ---------------------------------------------------------------- effects

void test_every_effect_has_a_name() {
  for (uint8_t e = 0; e < kEffectCount; ++e) {
    TEST_ASSERT_TRUE(std::strlen(effectName(EffectId(e))) > 0);
  }
}

// ... and every Christmas look its own drawing: without one it would be a single plain colour.
void test_every_christmas_look_has_a_drawing() {
  for (uint8_t e = kWarmLookCount; e < kEffectCount; ++e) {
    const FrameInfo frame = frameAt(12.3f);
    const Color corner = effectColor(EffectId(e), frame, 0, -1.0f);
    bool varies = false;
    for (uint8_t step = 0; step < kSteps; ++step) {
      for (float across = -1.0f; across <= 1.0f; across += 0.25f) {
        const Color c = effectColor(EffectId(e), frame, step, across);
        varies = varies || std::fabs(c.r - corner.r) + std::fabs(c.g - corner.g) + std::fabs(c.b - corner.b) > 20.0f;
      }
    }
    TEST_ASSERT_TRUE_MESSAGE(varies, effectName(EffectId(e)));
  }
}

// "Warm" has a checkable meaning: never more green than red, never more blue than green.
void test_every_warm_look_is_warm_and_in_range() {
  forEveryLed(0, kWarmLookCount, [](EffectId id, const FrameInfo&, uint8_t, Color c) {
    const char* name = effectName(id);
    TEST_ASSERT_TRUE_MESSAGE(c.r >= 0.0f && c.r <= 255.0f, name);
    TEST_ASSERT_TRUE_MESSAGE(c.g >= 0.0f && c.g <= c.r, name);
    TEST_ASSERT_TRUE_MESSAGE(c.b >= 0.0f && c.b <= c.g, name);
  });
}

// The Christmas looks may have any colour, but no LED may be close to dark: people walk
// the stairs during the Christmas hours too.
void test_christmas_looks_are_in_range_and_never_dark() {
  forEveryLed(kWarmLookCount, kEffectCount, [](EffectId id, const FrameInfo&, uint8_t, Color c) {
    const char* name = effectName(id);
    TEST_ASSERT_TRUE_MESSAGE(c.r >= 0.0f && c.r <= 255.0f, name);
    TEST_ASSERT_TRUE_MESSAGE(c.g >= 0.0f && c.g <= 255.0f, name);
    TEST_ASSERT_TRUE_MESSAGE(c.b >= 0.0f && c.b <= 255.0f, name);
    TEST_ASSERT_TRUE_MESSAGE(std::fmax(c.r, std::fmax(c.g, c.b)) >= 48.0f, name);
  });
}

// Many Christmas looks are pictures of the whole staircase, so they must fit any staircase, and
// steps with any number of LEDs.
void test_christmas_looks_fit_every_staircase() {
  for (uint8_t e = kWarmLookCount; e < kEffectCount; ++e) {
    const char* name = effectName(EffectId(e));
    for (uint8_t steps : {1, 2, 5, 21, 32}) {
      for (uint16_t leds : {1, 7, 100}) {
        std::vector<float> across(leds);
        std::vector<Color> colors(leds);
        for (uint16_t i = 0; i < leds; ++i) across[i] = leds > 1 ? 2.0f * float(i) / float(leds - 1) - 1.0f : 0.0f;
        for (float t : {0.0f, 7.7f, 130.0f, 2011.0f}) {
          FrameInfo frame = frameAt(t);
          frame.steps = steps;
          for (uint8_t step = 0; step < steps; ++step) {
            drawStep(EffectId(e), frame, step, {across.data(), leds, colors.data()});
            for (const Color& c : colors) {
              TEST_ASSERT_TRUE_MESSAGE(c.r >= 0.0f && c.g >= 0.0f && c.b >= 0.0f, name);
              TEST_ASSERT_TRUE_MESSAGE(c.r <= 255.0f && c.g <= 255.0f && c.b <= 255.0f, name);
              TEST_ASSERT_TRUE_MESSAGE(std::fmax(c.r, std::fmax(c.g, c.b)) >= 48.0f, name);
            }
          }
        }
      }
    }
  }
}

// A look draws a step in one go and may remember things from one LED to the next. That must not
// show: every LED looks the same as when it is drawn alone, whatever was in its place before.
void test_a_whole_step_is_drawn_like_its_leds_one_by_one() {
  float across[kLedsPerStep];
  Color colors[kLedsPerStep];
  for (int i = 0; i < kLedsPerStep; ++i) across[i] = 2.0f * float(i) / float(kLedsPerStep - 1) - 1.0f;
  for (uint8_t e = 0; e < kEffectCount; ++e) {
    const char* name = effectName(EffectId(e));
    for (float t : {0.0f, 33.3f, 1717.0f}) {
      const FrameInfo frame = frameAt(t);
      for (uint8_t step = 0; step < kSteps; ++step) {
        for (Color& c : colors) c = {NAN, NAN, NAN};
        drawStep(EffectId(e), frame, step, {across, kLedsPerStep, colors});
        for (int i = 0; i < kLedsPerStep; ++i) {
          const Color alone = effectColor(EffectId(e), frame, step, across[i]);
          TEST_ASSERT_EQUAL_FLOAT_MESSAGE(alone.r, colors[i].r, name);
          TEST_ASSERT_EQUAL_FLOAT_MESSAGE(alone.g, colors[i].g, name);
          TEST_ASSERT_EQUAL_FLOAT_MESSAGE(alone.b, colors[i].b, name);
        }
      }
    }
  }
}

// "Calm": no LED may ever be close to dark while its step is lit, and none may jump.
void test_every_effect_is_calm() {
  forEveryLed(0, kWarmLookCount, [](EffectId id, const FrameInfo&, uint8_t, Color c) {
    TEST_ASSERT_TRUE_MESSAGE(c.r >= 100.0f, effectName(id));
  });

  // From one picture to the next (20 ms later) no channel moves by more than 3 of 255.
  for (uint8_t e = 0; e < kEffectCount; ++e) {
    for (float t = 10.0f; t < 14.0f; t += 0.02f) {
      const FrameInfo a = frameAt(t), b = frameAt(t + 0.02f);
      for (uint8_t step = 0; step < kSteps; ++step) {
        for (float across = -1.0f; across <= 1.0f; across += 0.25f) {
          const Color ca = effectColor(EffectId(e), a, step, across);
          const Color cb = effectColor(EffectId(e), b, step, across);
          TEST_ASSERT_FLOAT_WITHIN_MESSAGE(3.0f, ca.r, cb.r, effectName(EffectId(e)));
          TEST_ASSERT_FLOAT_WITHIN_MESSAGE(3.0f, ca.g, cb.g, effectName(EffectId(e)));
          TEST_ASSERT_FLOAT_WITHIN_MESSAGE(3.0f, ca.b, cb.b, effectName(EffectId(e)));
        }
      }
    }
  }
}

// The effect clock restarts every 4096 s. The picture just before the restart must be
// the picture just after it, or the stairs would visibly jump once an hour.
void test_effects_are_seamless_when_the_clock_restarts() {
  const float justBefore = float(kEffectClockWrapS) - 0.004f;
  for (uint8_t e = 0; e < kEffectCount; ++e) {
    const FrameInfo a = frameAt(justBefore), b = frameAt(0.0f);
    for (uint8_t step = 0; step < kSteps; ++step) {
      for (float across = -1.0f; across <= 1.0f; across += 0.125f) {
        const Color ca = effectColor(EffectId(e), a, step, across);
        const Color cb = effectColor(EffectId(e), b, step, across);
        TEST_ASSERT_FLOAT_WITHIN_MESSAGE(2.0f, ca.r, cb.r, effectName(EffectId(e)));
        TEST_ASSERT_FLOAT_WITHIN_MESSAGE(2.0f, ca.g, cb.g, effectName(EffectId(e)));
        TEST_ASSERT_FLOAT_WITHIN_MESSAGE(2.0f, ca.b, cb.b, effectName(EffectId(e)));
      }
    }
  }
}

void test_noise_is_smooth_bounded_and_repeats() {
  float lowest = 1.0f, highest = 0.0f;
  for (float x = -20.0f; x < 20.0f; x += 0.013f) {
    const float v = noise2(x, x * 0.7f + 3.0f, 5);
    TEST_ASSERT_TRUE(v >= 0.0f && v <= 1.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.03f, v, noise2(x + 0.013f, (x + 0.013f) * 0.7f + 3.0f, 5));
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, v, noise2(x + float(kNoisePeriod), x * 0.7f + 3.0f, 5));
    lowest = v < lowest ? v : lowest;
    highest = v > highest ? v : highest;
  }
  TEST_ASSERT_TRUE(lowest < 0.2f && highest > 0.8f);  // it really varies
  TEST_ASSERT_TRUE(std::fabs(noise2(3.3f, 4.4f, 1) - noise2(3.3f, 4.4f, 2)) > 1e-3f);
}

void test_warmth_moves_warm_white_towards_amber() {
  FrameInfo frame = frameAt(0.0f);
  frame.warmth = 0.0f;
  const Color light = effectColor(EffectId::WarmWhite, frame, 0, 0.0f);
  frame.warmth = 1.0f;
  const Color deep = effectColor(EffectId::WarmWhite, frame, 0, 0.0f);
  TEST_ASSERT_TRUE(deep.g < light.g);
  TEST_ASSERT_TRUE(deep.b < light.b);
}

// With the look changing from walk to walk: never the same twice in a row, every warm look
// comes round (and never a Christmas one), and the warm white and yellow ones are shown
// nearly twice as often.
void test_looks_change_from_walk_to_walk() {
  int shown[kWarmLookCount] = {};
  EffectId look = EffectId::WarmWhite;
  for (uint32_t walk = 0; walk < 12000; ++walk) {
    const EffectId next = nextLook(look, walk * 7919u + 13u);
    TEST_ASSERT_TRUE(next != look);
    TEST_ASSERT_TRUE(uint8_t(next) < kWarmLookCount);
    ++shown[uint8_t(next)];
    look = next;
  }
  for (uint8_t e = 0; e < kWarmLookCount; ++e) TEST_ASSERT_TRUE_MESSAGE(shown[e] > 0, effectName(EffectId(e)));
  const int light = shown[uint8_t(EffectId::WarmWhite)] + shown[uint8_t(EffectId::GoldenTide)] +
                    shown[uint8_t(EffectId::Honey)] + shown[uint8_t(EffectId::WarmMist)];
  const int red = shown[uint8_t(EffectId::Candlelight)] + shown[uint8_t(EffectId::Embers)] +
                  shown[uint8_t(EffectId::Sunset)] + shown[uint8_t(EffectId::Lava)];
  // Weights 2 and 1, and never the same look twice in a row: 20 to 11 per look.
  TEST_ASSERT_FLOAT_WITHIN(0.15f, 80.0f / 44.0f, float(light) / float(red));

  // A walk after the Christmas hours, when the last look shown was a Christmas one.
  TEST_ASSERT_TRUE(uint8_t(nextLook(EffectId::Frost, 99)) < kWarmLookCount);
}

// Christmas mode shows its looks in turn, every one of them, and none of the warm ones.
void test_christmas_looks_come_in_turn() {
  TEST_ASSERT_EQUAL(44, kChristmasLookCount);
  EffectId look = nextChristmasLook(EffectId::Lava);  // coming from a warm look: the first one
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook), int(look));
  for (uint8_t i = 1; i < kChristmasLookCount; ++i) {
    const EffectId next = nextChristmasLook(look);
    TEST_ASSERT_EQUAL(int(look) + 1, int(next));
    TEST_ASSERT_TRUE(isChristmasLook(next));
    look = next;
  }
  TEST_ASSERT_EQUAL(int(kEffectCount) - 1, int(look));
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook), int(nextChristmasLook(look)));  // and round again

  // Back, and several at a time, round either end.
  for (uint8_t e = kWarmLookCount; e < kEffectCount; ++e) {
    TEST_ASSERT_EQUAL(e, int(nextChristmasLook(nextChristmasLook(EffectId(e)), -1)));
    TEST_ASSERT_EQUAL(e, int(nextChristmasLook(EffectId(e), kChristmasLookCount)));
    TEST_ASSERT_EQUAL(e, int(nextChristmasLook(EffectId(e), -3 * kChristmasLookCount)));
  }
  TEST_ASSERT_EQUAL(int(look), int(nextChristmasLook(kFirstChristmasLook, -1)));
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook) + 2, int(nextChristmasLook(look, 3)));
  TEST_ASSERT_EQUAL(int(kFirstChristmasLook), int(nextChristmasLook(EffectId::Lava, -1)));
  for (uint8_t e = 0; e < kWarmLookCount; ++e) TEST_ASSERT_FALSE(isChristmasLook(EffectId(e)));
}

// The wave of Golden Tide must travel with the walker.
void test_golden_tide_follows_the_walker() {
  auto brightestStep = [](float t, int8_t direction) {
    const FrameInfo frame = frameAt(t, direction);
    int best = 0;
    float bestValue = -1.0f;
    for (uint8_t step = 0; step < 9; ++step) {  // one wavelength
      const float value = effectColor(EffectId::GoldenTide, frame, step, 0.0f).g;
      if (value > bestValue) {
        bestValue = value;
        best = step;
      }
    }
    return best;
  };
  // Upwards walk: a crest sits at step 3 at t = 3.11 s and at step 5 about a second later.
  const int up0 = brightestStep(3.11f, 1), up1 = brightestStep(4.3f, 1);
  TEST_ASSERT_TRUE(up1 > up0);
  const int down0 = brightestStep(3.11f, -1), down1 = brightestStep(4.3f, -1);
  TEST_ASSERT_TRUE(down1 < down0);
}

// ---------------------------------------------------------------- fades and pixels

void test_layout() {
  const Layout layout = Layout::uniform(kSteps, kLedsPerStep);
  TEST_ASSERT_EQUAL(kSteps, layout.steps);
  TEST_ASSERT_EQUAL(kLeds, layout.leds);
  TEST_ASSERT_EQUAL(0, layout.first[0]);
  TEST_ASSERT_EQUAL(13 * 36, layout.first[13]);
  TEST_ASSERT_EQUAL(36, layout.count[13]);
}

void test_step_fades_in_from_the_middle_and_out_again() {
  Renderer renderer(Layout::uniform(kSteps, kLedsPerStep));
  std::vector<uint8_t> rgb(kLeds * 3, 0xAA);
  bool lit[kMaxSteps] = {};
  const FrameInfo frame = frameAt(1.0f);

  renderer.render(EffectId::WarmWhite, frame, 1.0f, rgb.data());
  for (uint8_t value : rgb) TEST_ASSERT_EQUAL(0, value);
  TEST_ASSERT_TRUE(renderer.dark());

  // Step 2 is switched on with a 400 ms fade. After 160 ms the middle glows, the ends
  // are still dark.
  lit[2] = true;
  for (int ms = 0; ms < 160; ms += 20) renderer.advance(lit, 20, 400, 700);
  renderer.render(EffectId::WarmWhite, frame, 1.0f, rgb.data());
  const uint8_t* step2 = rgb.data() + 2 * kLedsPerStep * 3;
  TEST_ASSERT_TRUE(step2[18 * 3] > 0);
  TEST_ASSERT_EQUAL(0, step2[0]);
  TEST_ASSERT_EQUAL(0, step2[35 * 3]);
  TEST_ASSERT_FALSE(renderer.dark());
  // Its neighbours are untouched.
  TEST_ASSERT_EQUAL(0, rgb[1 * kLedsPerStep * 3 + 18 * 3]);
  TEST_ASSERT_EQUAL(0, rgb[3 * kLedsPerStep * 3 + 18 * 3]);

  // Brightness only ever rises during the fade-in, for the middle and for the end.
  int lastMiddle = step2[18 * 3], lastEnd = step2[0];
  for (int ms = 160; ms < 460; ms += 20) {
    renderer.advance(lit, 20, 400, 700);
    renderer.render(EffectId::WarmWhite, frame, 1.0f, rgb.data());
    TEST_ASSERT_TRUE(step2[18 * 3] >= lastMiddle);
    TEST_ASSERT_TRUE(step2[0] >= lastEnd);
    lastMiddle = step2[18 * 3];
    lastEnd = step2[0];
  }
  // Fully on: every LED of the step shows the same warm white, at full red.
  TEST_ASSERT_EQUAL_FLOAT(1.0f, renderer.level(2));
  for (int i = 0; i < kLedsPerStep; ++i) {
    TEST_ASSERT_EQUAL(255, step2[i * 3]);
    TEST_ASSERT_INT_WITHIN(1, 155, step2[i * 3 + 1]);
    TEST_ASSERT_INT_WITHIN(1, 65, step2[i * 3 + 2]);
  }

  // And back to dark in 700 ms.
  lit[2] = false;
  for (int ms = 0; ms < 680; ms += 20) renderer.advance(lit, 20, 400, 700);
  TEST_ASSERT_FALSE(renderer.dark());
  renderer.advance(lit, 40, 400, 700);
  TEST_ASSERT_TRUE(renderer.dark());
  renderer.render(EffectId::WarmWhite, frame, 1.0f, rgb.data());
  for (uint8_t value : rgb) TEST_ASSERT_EQUAL(0, value);
}

void test_brightness_scales_the_picture() {
  Renderer renderer(Layout::uniform(kSteps, kLedsPerStep));
  std::vector<uint8_t> rgb(kLeds * 3);
  bool lit[kMaxSteps];
  for (bool& step : lit) step = true;
  renderer.advance(lit, 1000, 0, 0);

  renderer.render(EffectId::WarmWhite, frameAt(0.0f), 0.12f, rgb.data());
  // 255, 155, 65 at 12 % is 30.6, 18.6, 7.8. No LED may be off by more than one level,
  // and the average over the strip must hit the wanted value closely.
  double sum[3] = {0, 0, 0};
  for (int i = 0; i < kLeds; ++i) {
    TEST_ASSERT_INT_WITHIN(1, 30, rgb[i * 3]);
    TEST_ASSERT_INT_WITHIN(1, 18, rgb[i * 3 + 1]);
    TEST_ASSERT_INT_WITHIN(1, 7, rgb[i * 3 + 2]);
    for (int c = 0; c < 3; ++c) sum[c] += rgb[i * 3 + c];
  }
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 30.6f, float(sum[0] / kLeds));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 18.6f, float(sum[1] / kLeds));
  TEST_ASSERT_FLOAT_WITHIN(0.1f, 7.8f, float(sum[2] / kLeds));

  renderer.render(EffectId::WarmWhite, frameAt(0.0f), 0.0f, rgb.data());
  for (uint8_t value : rgb) TEST_ASSERT_EQUAL(0, value);
}

// One look blending into another: at the start only the first, half way the average of
// the two (each at its own brightness), at the end only the second.
void test_one_look_blends_into_another() {
  Renderer renderer(Layout::uniform(kSteps, kLedsPerStep));
  std::vector<uint8_t> rgb(kLeds * 3);
  bool lit[kMaxSteps];
  for (bool& step : lit) step = true;
  renderer.advance(lit, 1000, 0, 0);
  const FrameInfo frame = frameAt(30.0f);
  const Renderer::Look from{EffectId::WarmWhite, 0.4f}, to{EffectId::Emerald, 0.8f};

  const uint8_t step = 5, led = 7;
  const float across = 2.0f * led / float(kLedsPerStep - 1) - 1.0f;
  const Color a = scale(effectColor(from.effect, frame, step, across), from.brightness);
  const Color b = scale(effectColor(to.effect, frame, step, across), to.brightness);
  const uint8_t* out = rgb.data() + (step * kLedsPerStep + led) * 3;

  renderer.render(from, to, 0.0f, frame, rgb.data());
  TEST_ASSERT_INT_WITHIN(1, int(a.g), out[1]);
  renderer.render(from, to, 0.5f, frame, rgb.data());
  TEST_ASSERT_INT_WITHIN(1, int((a.r + b.r) / 2), out[0]);
  TEST_ASSERT_INT_WITHIN(1, int((a.g + b.g) / 2), out[1]);
  TEST_ASSERT_INT_WITHIN(1, int((a.b + b.b) / 2), out[2]);
  renderer.render(from, to, 1.0f, frame, rgb.data());
  TEST_ASSERT_INT_WITHIN(1, int(b.g), out[1]);
}

// Steps longer than the renderer draws in one go come out without a seam.
void test_long_steps_are_drawn_whole() {
  constexpr uint16_t kLong = 130;
  Renderer renderer(Layout::uniform(3, kLong));
  std::vector<uint8_t> rgb(3 * kLong * 3 + 1, 0xAA);
  bool lit[kMaxSteps];
  for (bool& step : lit) step = true;
  renderer.advance(lit, 1000, 0, 0);
  FrameInfo frame = frameAt(30.0f);
  frame.steps = 3;
  renderer.render(EffectId::TurningGradient, frame, 0.5f, rgb.data());
  for (uint8_t step = 0; step < 3; ++step) {
    for (uint16_t i = 0; i < kLong; ++i) {
      const Color c = effectColor(EffectId::TurningGradient, frame, step, 2.0f * float(i) / float(kLong - 1) - 1.0f);
      const uint8_t* out = rgb.data() + (step * kLong + i) * 3;
      TEST_ASSERT_INT_WITHIN(1, int(c.r * 0.5f), out[0]);
      TEST_ASSERT_INT_WITHIN(1, int(c.g * 0.5f), out[1]);
      TEST_ASSERT_INT_WITHIN(1, int(c.b * 0.5f), out[2]);
    }
  }
  TEST_ASSERT_EQUAL(0xAA, rgb.back());  // and nothing is written past the end
}

// Each step can fade out at its own pace.
void test_steps_fade_out_at_their_own_pace() {
  Renderer renderer(Layout::uniform(kSteps, kLedsPerStep));
  bool lit[kMaxSteps];
  for (bool& step : lit) step = true;
  renderer.advance(lit, 1000, 0, 0);
  for (bool& step : lit) step = false;
  uint16_t fadeOut[kMaxSteps];
  for (uint16_t& ms : fadeOut) ms = 700;
  fadeOut[13] = 2500;
  renderer.advanceEach(lit, 1000, 400, fadeOut);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, renderer.level(0));
  TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.6f, renderer.level(13));
}

// ---------------------------------------------------------------- power

float currentOf(const std::vector<uint8_t>& rgb, const PowerModel& model) {
  uint32_t sum = 0;
  for (uint8_t value : rgb) sum += value;
  return model.controllerMa + float(rgb.size() / 3) * model.ledIdleMa +
         float(sum) * model.ledFullMa / (3.0f * 255.0f);
}

void test_power_limit_leaves_a_modest_picture_alone() {
  const PowerModel model;
  std::vector<uint8_t> rgb(kLeds * 3);
  for (int i = 0; i < kLeds; ++i) {
    rgb[i * 3] = 30;
    rgb[i * 3 + 1] = 18;
    rgb[i * 3 + 2] = 7;
  }
  const std::vector<uint8_t> before = rgb;
  const PowerResult result = limitPower(rgb.data(), kLeds, model);
  TEST_ASSERT_FALSE(result.limited);
  TEST_ASSERT_TRUE(rgb == before);
  TEST_ASSERT_FLOAT_WITHIN(1.0f, currentOf(rgb, model), result.estimatedMa);
  TEST_ASSERT_TRUE(result.estimatedMa < model.supplyMa);
}

// Whatever the effect and the brightness, the picture sent to the strip must never need
// more than the supply can give.
void test_power_limit_always_holds() {
  const PowerModel model;
  Renderer renderer(Layout::uniform(kSteps, kLedsPerStep));
  std::vector<uint8_t> rgb(kLeds * 3);
  bool lit[kMaxSteps];
  for (bool& step : lit) step = true;
  renderer.advance(lit, 1000, 0, 0);

  for (uint8_t e = 0; e < kEffectCount; ++e) {
    for (float brightness : {0.05f, 0.12f, 0.3f, 1.0f}) {
      renderer.render(EffectId(e), frameAt(12.3f), brightness, rgb.data());
      const float wanted = currentOf(rgb, model);
      const PowerResult result = limitPower(rgb.data(), kLeds, model);
      TEST_ASSERT_TRUE_MESSAGE(currentOf(rgb, model) <= model.supplyMa, effectName(EffectId(e)));
      TEST_ASSERT_FLOAT_WITHIN(1.0f, currentOf(rgb, model), result.estimatedMa);
      TEST_ASSERT_EQUAL(wanted > model.supplyMa, result.limited);
      if (result.limited) {
        // Dimmed, but not more than needed: within 3 % of the full budget.
        TEST_ASSERT_TRUE(result.estimatedMa > model.supplyMa * 0.97f);
      }
    }
  }

  // Worst case: everything full white (30 A unlimited).
  std::memset(rgb.data(), 255, rgb.size());
  const PowerResult result = limitPower(rgb.data(), kLeds, model);
  TEST_ASSERT_TRUE(result.limited);
  TEST_ASSERT_TRUE(currentOf(rgb, model) <= model.supplyMa);
}

void test_power_limit_with_no_budget_goes_dark() {
  PowerModel model;
  model.supplyMa = 100.0f;  // less than the strip needs just to idle
  std::vector<uint8_t> rgb(kLeds * 3, 200);
  limitPower(rgb.data(), kLeds, model);
  for (uint8_t value : rgb) TEST_ASSERT_EQUAL(0, value);
}

// ---------------------------------------------------------------- settings

void test_settings_defaults_and_limits() {
  Settings settings;
  TEST_ASSERT_EQUAL(int(Mode::Auto), int(settings.mode()));
  // Off 5 s after the far sensor; 10 s after the last movement if nobody arrives there.
  TEST_ASSERT_EQUAL(5000, settings.get(Setting::ExitDelayMs));
  TEST_ASSERT_EQUAL(10, settings.get(Setting::IdleTimeoutS));
  // A short while after going dark, the sensors cannot light the stairs again.
  TEST_ASSERT_EQUAL(3000, settings.get(Setting::DarkLockMs));
  // The walk logic's own defaults agree, so its tests run with the timings of a new
  // controller; only the wait after the far sensor (3 s) and going dark (0.22 s a step)
  // differ, which its tests were written for.
  const WalkTiming timing;
  TEST_ASSERT_EQUAL(settings.get(Setting::IdleTimeoutS) * 1000, int32_t(timing.idleTimeoutMs));
  TEST_ASSERT_EQUAL(settings.get(Setting::MinTraverseMs), int32_t(timing.minTraverseMs));
  TEST_ASSERT_EQUAL(settings.get(Setting::OnStepMs), int32_t(timing.onStepMs));
  TEST_ASSERT_EQUAL_DOUBLE(49.84, settings.latitude());
  TEST_ASSERT_EQUAL_DOUBLE(24.03, settings.longitude());

  for (uint8_t i = 0; i < kSettingCount; ++i) {
    const SettingInfo& info = settingInfo(Setting(i));
    TEST_ASSERT_TRUE_MESSAGE(info.lowest <= info.initial && info.initial <= info.highest, info.key);
    TEST_ASSERT_TRUE_MESSAGE(std::strlen(info.key) <= 15, info.key);
    TEST_ASSERT_EQUAL(i, int(settingByKey(info.key)));
    for (uint8_t j = 0; j < i; ++j) {
      TEST_ASSERT_TRUE_MESSAGE(std::strcmp(info.key, settingInfo(Setting(j)).key) != 0, info.key);
    }
  }
  TEST_ASSERT_EQUAL(kSettingCount, int(settingByKey("nope")));
  TEST_ASSERT_EQUAL(kWarmLookCount - 1, settingInfo(Setting::Effect).highest);  // only warm looks for walks
  // A new controller has neither the sensor under the stairs nor Christmas mode switched on.
  TEST_ASSERT_EQUAL(0, settings.get(Setting::UnderSensor));
  TEST_ASSERT_EQUAL(4, settings.get(Setting::UnderSteps));
  TEST_ASSERT_EQUAL(10, settings.get(Setting::UnderTimeoutS));
  TEST_ASSERT_EQUAL(0, settings.get(Setting::Christmas));
  TEST_ASSERT_EQUAL(17 * 60, settings.get(Setting::ChristmasStart));
  TEST_ASSERT_EQUAL(23 * 60 + 59, settings.get(Setting::ChristmasEnd));

  TEST_ASSERT_TRUE(settings.set(Setting::Brightness, 500));
  TEST_ASSERT_EQUAL(100, settings.get(Setting::Brightness));
  TEST_ASSERT_TRUE(settings.set(Setting::Brightness, -3));
  TEST_ASSERT_EQUAL(1, settings.get(Setting::Brightness));
  TEST_ASSERT_FALSE(settings.set(Setting::Brightness, 1));
}

void test_parse_int() {
  int32_t value = 99;
  TEST_ASSERT_TRUE(parseInt("0", value));
  TEST_ASSERT_EQUAL(0, value);
  TEST_ASSERT_TRUE(parseInt("-120", value));
  TEST_ASSERT_EQUAL(-120, value);
  TEST_ASSERT_TRUE(parseInt("1800000", value));
  TEST_ASSERT_EQUAL(1800000, value);
  TEST_ASSERT_FALSE(parseInt("", value));
  TEST_ASSERT_FALSE(parseInt("-", value));
  TEST_ASSERT_FALSE(parseInt("12a", value));
  TEST_ASSERT_FALSE(parseInt(" 12", value));
  TEST_ASSERT_FALSE(parseInt("1.5", value));
  TEST_ASSERT_FALSE(parseInt("99999999999", value));
  TEST_ASSERT_FALSE(parseInt(nullptr, value));
  TEST_ASSERT_EQUAL(1800000, value);  // untouched by the failures
}

}  // namespace

void setUp() {}
void tearDown() {}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_every_effect_has_a_name);
  RUN_TEST(test_every_christmas_look_has_a_drawing);
  RUN_TEST(test_every_warm_look_is_warm_and_in_range);
  RUN_TEST(test_christmas_looks_are_in_range_and_never_dark);
  RUN_TEST(test_christmas_looks_fit_every_staircase);
  RUN_TEST(test_a_whole_step_is_drawn_like_its_leds_one_by_one);
  RUN_TEST(test_every_effect_is_calm);
  RUN_TEST(test_effects_are_seamless_when_the_clock_restarts);
  RUN_TEST(test_noise_is_smooth_bounded_and_repeats);
  RUN_TEST(test_warmth_moves_warm_white_towards_amber);
  RUN_TEST(test_looks_change_from_walk_to_walk);
  RUN_TEST(test_christmas_looks_come_in_turn);
  RUN_TEST(test_golden_tide_follows_the_walker);
  RUN_TEST(test_layout);
  RUN_TEST(test_step_fades_in_from_the_middle_and_out_again);
  RUN_TEST(test_brightness_scales_the_picture);
  RUN_TEST(test_one_look_blends_into_another);
  RUN_TEST(test_long_steps_are_drawn_whole);
  RUN_TEST(test_steps_fade_out_at_their_own_pace);
  RUN_TEST(test_power_limit_leaves_a_modest_picture_alone);
  RUN_TEST(test_power_limit_always_holds);
  RUN_TEST(test_power_limit_with_no_budget_goes_dark);
  RUN_TEST(test_settings_defaults_and_limits);
  RUN_TEST(test_parse_int);
  return UNITY_END();
}
