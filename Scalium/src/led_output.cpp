#include "led_output.h"

#include <NeoPixelBus.h>

#include "config.h"

namespace led {

namespace {

// WS2812B, colours sent in green-red-blue order.
//
// The signal is produced by the I2S peripheral: the whole picture is prepared in memory
// and the hardware clocks it out by itself, so Wi-Fi activity cannot disturb the timing
// and cause flicker. If a strip ever needs the other output method, replace the second
// template argument with NeoEsp32Rmt0Ws2812xMethod.
NeoPixelBus<NeoGrbFeature, NeoEsp32I2s1Ws2812xMethod> strip(config::kLedCount, config::kPinLedData);

}  // namespace

void begin() {
  strip.Begin();
  strip.ClearTo(RgbColor(0, 0, 0));
  strip.Show();
}

bool ready() { return strip.CanShow(); }

void show(const uint8_t* rgb) {
  uint8_t* out = strip.Pixels();
  for (uint16_t i = 0; i < config::kLedCount; ++i, rgb += 3, out += 3) {
    out[0] = rgb[1];  // green
    out[1] = rgb[0];  // red
    out[2] = rgb[2];  // blue
  }
  strip.Dirty();
  strip.Show();
}

}  // namespace led
