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
#include "storage.h"

namespace {

// A clock reading before this (14 November 2023) means the clock has not been set.
constexpr time_t kEarliestValidTime = 1700000000;
constexpr uint32_t kStatusEveryMs = 200;

stairs::EngineConfig engineConfig() {
  stairs::EngineConfig c;
  c.layout = stairs::Layout::uniform(config::kSteps, config::kLedsPerStep);
  c.power.supplyMa = config::kSupplyLimitMa;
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

stairs::Engine engine(engineConfig());
uint8_t picture[config::kLedCount * 3];
uint32_t settingsVersion = 0;
bool sensorsSwapped = false;

void useSettings(const stairs::Settings& settings) {
  engine.applySettings(settings);
  sensorsSwapped = settings.get(stairs::Setting::SwapSensors) != 0;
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

  // Pull-down: a sensor wire that has come loose, or a sensor that is not fitted, reads as
  // "no movement".
  pinMode(config::kPinSensorFirst, INPUT_PULLDOWN);
  pinMode(config::kPinSensorLast, INPUT_PULLDOWN);
  pinMode(config::kPinSensorUnder, INPUT_PULLDOWN);

  // Local time, for the Christmas hours (network.cpp sets the same rule with the clock).
  setenv("TZ", config::kTimeZone, 1);
  tzset();

  led::begin();

  storage::begin();
  shared.begin(storage::loadSettings());
  useSettings(shared.settings());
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
  input.pinFirst = digitalRead(config::kPinSensorFirst) == HIGH;
  input.pinLast = digitalRead(config::kPinSensorLast) == HIGH;
  input.pinUnder = digitalRead(config::kPinSensorUnder) == HIGH;
  input.testFirst = shared.simulate[0].exchange(false);
  input.testLast = shared.simulate[1].exchange(false);
  input.testUnder = shared.simulate[2].exchange(false);
  const time_t now = time(nullptr);
  input.clockSet = now >= kEarliestValidTime;
  input.utcNow = int64_t(now);
  input.localMinute = input.clockSet ? localMinute(now) : -1;
  engine.update(input);
  seriallog::report(engine.state(nowMs), sensorsSwapped);

  // The strip takes 15 ms to receive a picture; the next one waits until it is free.
  if (engine.frameDue(nowMs) && led::ready()) {
    if (engine.draw(nowMs, secondsSinceStart(), picture)) led::show(picture);
  }

  if (firstPass || nowMs - lastStatusMs >= kStatusEveryMs) {
    lastStatusMs = nowMs;
    Status status;
    status.uptimeS = uint32_t(secondsSinceStart());
    status.engine = engine.state(nowMs);
    shared.setStatus(status);
  }

  bootguard::poll(nowMs);
  firstPass = false;
  delay(1);
}
