// Checks the looks in shows.cpp and redrawn.cpp against the rules test_render.cpp sets for the firmware's own.
// Runs on the PC, from src/Scalium:
//   g++ -std=gnu++17 -O2 -pthread -Ilib/stairs/src simulator/shows_check.cpp simulator/shows.cpp
//       simulator/redrawn.cpp lib/stairs/src/stairs/noise.cpp -o /tmp/shows_check && /tmp/shows_check
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <thread>
#include <vector>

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

struct Result {
  float darkest = 255.0f, jump = 0.0f, seam = 0.0f;
  bool inRange = true, warm = true, ok = false;
};

Result check(const shows::Show& show) {
  Result result;
  for (int steps : {14, 1, 32}) {
    auto each = [&](float ta, float tb, float& worst) {
      const stairs::FrameInfo a = frameAt(ta, steps), b = frameAt(tb, steps);
      for (int step = 0; step < steps; ++step) {
        for (int i = 0; i < kLeds; ++i) {
          const float across = 2.0f * float(i) / float(kLeds - 1) - 1.0f;
          const stairs::Color ca = show.color(a, uint8_t(step), across), cb = show.color(b, uint8_t(step), across);
          worst = std::fmax(worst, farthest(ca, cb));
          for (float v : {ca.r, ca.g, ca.b}) result.inRange = result.inRange && v >= 0.0f && v <= 255.0f;  // false for NaN, too
          result.darkest = std::fmin(result.darkest, std::fmax(ca.r, std::fmax(ca.g, ca.b)));
          result.warm = result.warm && ca.r >= 100.0f && ca.r >= ca.g && ca.g >= ca.b;
        }
      }
    };
    // 20 ms apart is one picture. A stretch of the clock, and moments spread over all of it.
    for (float t = 0.0f; t < 70.0f; t += steps == 14 ? 0.06f : 0.5f) each(t, t + 0.02f, result.jump);
    for (float t = 70.0f; t < 4095.0f; t += 13.37f) each(t, t + 0.02f, result.jump);
    each(4096.0f - 0.004f, 0.0f, result.seam);
  }
  // A new version of a warm look has to be warm, as the look it could replace.
  const bool warmOk = result.warm || uint8_t(show.redraws) >= stairs::kWarmLookCount;
  result.ok = result.inRange && warmOk && result.darkest >= 48.0f && result.jump <= 3.0f && result.seam <= 2.0f;
  if (warmOk) result.warm = true;
  return result;
}

}  // namespace

int main() {
  std::vector<Result> results(static_cast<size_t>(shows::showCount()));
  std::atomic<int> next{0};
  std::vector<std::thread> workers;
  for (unsigned n = std::max(1u, std::thread::hardware_concurrency()); n > 0; --n) {
    workers.emplace_back([&] {
      for (int i = next++; i < shows::showCount(); i = next++) results[size_t(i)] = check(shows::showAt(i));
    });
  }
  for (std::thread& worker : workers) worker.join();

  int failures = 0;
  for (int i = 0; i < shows::showCount(); ++i) {
    const Result& r = results[size_t(i)];
    failures += !r.ok;
    std::printf("%-4s %-22s darkest %5.1f (>= 48)  jump %4.2f (<= 3)  restart %4.2f (<= 2)%s%s\n", r.ok ? "ok" : "FAIL",
                shows::showAt(i).name, r.darkest, r.jump, r.seam, r.inRange ? "" : "  OUT OF RANGE", r.warm ? "" : "  NOT WARM");
  }
  std::printf("%d looks, %d failed\n", shows::showCount(), failures);
  return failures ? 1 : 0;
}
