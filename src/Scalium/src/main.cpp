// Scalium: staircase lighting for an ESP32, an addressable LED strip and motion sensors.
//
// This file is the lights task. It only connects hardware to logic: read the sensor pins
// and the clock, hand them to the engine, send the picture the engine draws to the
// LED strip. All decisions are made in lib/stairs, which has no hardware in it and is
// covered by the tests in test/.
//
// Wi-Fi and the web page live in network.cpp and web.cpp and run separately, see shared.h.

#include <Arduino.h>

#include <ctime>

#include "boot_guard.h"
#include "config.h"
#include "led_output.h"
#include "network.h"
#include "serial_log.h"
#include "shared.h"
#include "stairs/engine.h"
#include "stairs/pins.h"
#include "stairs/shape.h"
#include "storage.h"

namespace {

// A clock reading before this (14 November 2023) means the clock has not been set.
constexpr time_t kEarliestValidTime = 1700000000;
constexpr uint32_t kStatusEveryMs = 200;

stairs::EngineConfig engineConfig(const stairs::Settings& settings) {
  stairs::EngineConfig c;
  c.layout = stairs::layoutOf(settings);
  c.power.controllerMa = config::kControllerMa;
  c.power.ledIdleMa = config::kLedIdleMa;
  c.power.ledFullMa = config::kLedFullMa;
  c.frameMs = config::kFrameMs;
  c.fadeInMs = config::kFadeInMs;
  c.fadeOutMs = config::kFadeOutMs;
  c.timeoutFadeMs = config::kTimeoutFadeMs;
  c.christmasBlendMs = config::kChristmasBlendMs;
  c.clockGraceMs = config::kClockGraceMs;
  c.top = config::kLastStepIsTop ? stairs::End::Last : stairs::End::First;
  return c;
}

// Made in setup(), for the number of steps and LEDs the settings give. Those are kept as
// they were at start-up: a new staircase restarts the controller (web.cpp).
stairs::Engine* engine = nullptr;
uint8_t picture[stairs::kMaxLeds * 3];
uint32_t settingsVersion = 0;

// The LED strip's pin, chosen once at start-up.
uint8_t ledPin = 0;

// The sensor pins, in the order of stairs::SensorId; -1 for none. They follow the settings
// at once, without a restart.
constexpr int8_t kNoPin = -1;
int8_t sensorPin[stairs::kSensorCount] = {kNoPin, kNoPin, kNoPin};
// The same, as the serial log names them: which pin each sensor really is, swap included.
uint8_t loggedPin[stairs::kSensorCount] = {};

void useSensorPin(uint8_t index, int32_t pin) {
  // A sensor is never read on the LED strip's pin. That can only happen in the moment
  // between choosing a new LED pin and the restart that puts the strip on it.
  const int8_t wanted = pin == ledPin ? kNoPin : int8_t(pin);
  if (wanted == sensorPin[index]) return;
  sensorPin[index] = wanted;
  // Pull-down: a sensor wire that has come loose, or a sensor that is not fitted, reads as
  // "no movement". Pins 34 to 39 have none; a sensor there must stay connected.
  if (wanted != kNoPin) pinMode(wanted, stairs::hasPullDown(wanted) ? INPUT_PULLDOWN : INPUT);
}

bool sensorHigh(uint8_t index) { return sensorPin[index] != kNoPin && digitalRead(sensorPin[index]) == HIGH; }

void useSettings(const stairs::Settings& settings) {
  engine->applySettings(settings);
  useSensorPin(uint8_t(stairs::SensorId::First), settings.get(stairs::Setting::PinFirst));
  useSensorPin(uint8_t(stairs::SensorId::Last), settings.get(stairs::Setting::PinLast));
  useSensorPin(uint8_t(stairs::SensorId::Under), settings.get(stairs::Setting::PinUnder));
  const bool swapped = settings.get(stairs::Setting::SwapSensors) != 0;
  loggedPin[0] = uint8_t(settings.get(swapped ? stairs::Setting::PinLast : stairs::Setting::PinFirst));
  loggedPin[1] = uint8_t(settings.get(swapped ? stairs::Setting::PinFirst : stairs::Setting::PinLast));
  loggedPin[2] = uint8_t(settings.get(stairs::Setting::PinUnder));
}

double secondsSinceStart() { return double(esp_timer_get_time()) / 1e6; }

// Minutes since local midnight, for the Christmas hours. Worked out only when the second
// changes: applying the time zone rule takes a moment.
int16_t localMinute(time_t now) {
  static time_t lastNow = 0;
  static int16_t minute = -1;
  if (now != lastNow) {
    lastNow = now;
    struct tm local;
    localtime_r(&now, &local);
    minute = int16_t(local.tm_hour * 60 + local.tm_min);
  }
  return minute;
}

}  // namespace

void setup() {
  Serial.setTxBufferSize(1024);  // so that writing a line never holds up the lights
  Serial.begin(115200);
  Serial.printf("\nScalium %s, built %s %s\n", SCALIUM_VERSION, __DATE__, __TIME__);
  bootguard::begin();

  // Local time, for the Christmas hours (network.cpp sets the same rule with the clock).
  setenv("TZ", config::kTimeZone, 1);
  tzset();

  storage::begin();
  stairs::Settings settings = storage::loadSettings();
  // Stored pins that cannot work together (never accepted by the page, but a flash chip
  // can be written by other firmware) give way to the default wiring.
  if (stairs::repairPins(settings)) {
    Serial.println("Stored pins could not be used together: back to the default pins");
    storage::saveSettings(settings);
  }
  if (stairs::repairShape(settings)) {
    Serial.println("Stored steps would need too many LEDs: back to the default staircase");
    storage::saveSettings(settings);
  }
  shared.begin(settings);

  engine = new stairs::Engine(engineConfig(settings));
  const stairs::Layout& layout = engine->layout();
  ledPin = uint8_t(settings.get(stairs::Setting::PinLed));
  led::begin(ledPin, layout.leds);
  Serial.printf("%u steps, %u LEDs\n", unsigned(layout.steps), unsigned(layout.leds));
  Serial.printf("LED strip on GPIO %u, sensors on GPIO %ld, %ld and %ld (under the stairs)\n", unsigned(ledPin),
                long(settings.get(stairs::Setting::PinFirst)), long(settings.get(stairs::Setting::PinLast)),
                long(settings.get(stairs::Setting::PinUnder)));
  useSettings(settings);
  settingsVersion = shared.settingsVersion();

  network::start();

  // If this task ever hangs, restart the controller instead of leaving the stairs dead.
  enableLoopWDT();
}

void loop() {
  static uint32_t lastStatusMs = 0;
  static bool firstPass = true;

  const uint32_t nowMs = millis();

  if (shared.settingsVersion() != settingsVersion) {
    settingsVersion = shared.settingsVersion();
    useSettings(shared.settings());
  }

  stairs::EngineInput input;
  input.nowMs = nowMs;
  input.pinFirst = sensorHigh(uint8_t(stairs::SensorId::First));
  input.pinLast = sensorHigh(uint8_t(stairs::SensorId::Last));
  input.pinUnder = sensorHigh(uint8_t(stairs::SensorId::Under));
  input.testFirst = shared.simulate[0].exchange(false);
  input.testLast = shared.simulate[1].exchange(false);
  input.testUnder = shared.simulate[2].exchange(false);
  input.christmasStep = shared.christmasStep.exchange(0);
  const time_t now = time(nullptr);
  input.clockSet = now >= kEarliestValidTime;
  input.utcNow = int64_t(now);
  input.localMinute = input.clockSet ? localMinute(now) : -1;
  engine->update(input);
  seriallog::report(engine->state(nowMs), loggedPin);

  // A picture every 20 ms; the strip takes 15 ms to receive one.
  if (engine->frameDue(nowMs)) {
    if (engine->draw(nowMs, secondsSinceStart(), picture)) led::show(picture);
  }

  if (firstPass || nowMs - lastStatusMs >= kStatusEveryMs) {
    lastStatusMs = nowMs;
    Status status;
    status.uptimeS = uint32_t(secondsSinceStart());
    status.engine = engine->state(nowMs);
    shared.setStatus(status);
  }

  bootguard::poll(nowMs);
  firstPass = false;
  delay(1);
}
