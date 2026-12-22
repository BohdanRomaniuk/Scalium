// Checks the looks in shows.cpp against the rules test_render.cpp sets for the firmware's own.
// Runs on the PC, from src/Scalium:
//   g++ -std=gnu++17 -O2 -Ilib/stairs/src simulator/shows_check.cpp simulator/shows.cpp
//       lib/stairs/src/stairs/noise.cpp -o /tmp/shows_check && /tmp/shows_check
#include <cmath>
#include <cstdio>
#include <initializer_list>

#include "shows.h"

namespace {
constexpr int kLeds = 36;

stairs::FrameInfo frameAt(float t, int steps) {
  stairs::FrameInfo f;
  f.t = t;
  f.steps = uint8_t(steps);
  return f;
}

float farthest(stairs::Color a, stairs::Color b) {
  return std::fmax(std::fabs(a.r - b.r), std::fmax(std::fabs(a.g - b.g), std::fabs(a.b - b.b)));
}
}  // namespace

int main() {
  int failures = 0;
  for (int s = 0; s < shows::kShowCount; ++s) {
    const shows::Show& show = shows::kShows[s];
    float darkest = 255.0f, jump = 0.0f, seam = 0.0f;
    bool inRange = true;
    for (int steps : {14, 1, 32}) {
      auto each = [&](float ta, float tb, float& worst) {
        const stairs::FrameInfo a = frameAt(ta, steps), b = frameAt(tb, steps);
        for (int step = 0; step < steps; ++step) {
          for (int i = 0; i < kLeds; ++i) {
            const float across = 2.0f * float(i) / float(kLeds - 1) - 1.0f;
            const stairs::Color ca = show.color(a, uint8_t(step), across), cb = show.color(b, uint8_t(step), across);
            worst = std::fmax(worst, farthest(ca, cb));
            for (float v : {ca.r, ca.g, ca.b}) inRange = inRange && v >= 0.0f && v <= 255.0f;  // false for NaN, too
            darkest = std::fmin(darkest, std::fmax(ca.r, std::fmax(ca.g, ca.b)));
          }
        }
      };
      // 20 ms apart is one picture. Two stretches, and moments spread over the whole clock.
      for (float t = 0.0f; t < 70.0f; t += steps == 14 ? 0.06f : 0.5f) each(t, t + 0.02f, jump);
      for (float t = 70.0f; t < 4095.0f; t += 13.37f) each(t, t + 0.02f, jump);
      each(4096.0f - 0.004f, 0.0f, seam);
    }
    const bool ok = inRange && darkest >= 48.0f && jump <= 3.0f && seam <= 2.0f;
    failures += !ok;
    std::printf("%-4s %-22s darkest %5.1f (>= 48)  jump %4.2f (<= 3)  restart %4.2f (<= 2)%s\n", ok ? "ok" : "FAIL",
                show.name, darkest, jump, seam, inRange ? "" : "  OUT OF RANGE");
  }
  std::printf("%d looks, %d failed\n", shows::kShowCount, failures);
  return failures ? 1 : 0;
}
