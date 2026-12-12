#include "led_output.h"

#include <FastLED.h>

#include <cstring>

#include "config.h"

namespace led {

namespace {

// The picture as FastLED holds it. CRGB is three bytes in red, green, blue order, the same
// layout the engine draws in, so a picture is copied over as it is.
static_assert(sizeof(CRGB) == 3, "CRGB must be 3 bytes: red, green, blue");
CRGB leds[config::kLedCount];

}  // namespace

void begin() {
  // WS2812B, colours sent in green-red-blue order. FastLED sends the signal with the
  // ESP32's RMT peripheral, its standard output on this chip. If the strip ever flickers
  // or shows wrong colours, the other output method is FastLED's I2S engine, which sends
  // the whole picture by DMA: put this line just above addLeds.
  //   FastLED.setExclusiveDriver<fl::Bus::FLEX_IO, 0>();
  FastLED.addLeds<WS2812B, config::kPinLedData, GRB>(leds, config::kLedCount);

  // The engine already decides every colour exactly: brightness, the power limit and the
  // spreading of in-between levels over neighbouring LEDs are all done in lib/stairs and
  // covered by its tests. FastLED sends the values unchanged.
  FastLED.setBrightness(255);
  FastLED.setCorrection(UncorrectedColor);
  FastLED.setTemperature(UncorrectedTemperature);
  FastLED.setDither(DISABLE_DITHER);

  FastLED.clear(true);  // every LED off
}

void show(const uint8_t* rgb) {
  std::memcpy(leds, rgb, sizeof(leds));
  FastLED.show();
}

}  // namespace led
