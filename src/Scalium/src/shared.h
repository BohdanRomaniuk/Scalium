#pragma once

#include <Arduino.h>
#include <atomic>

#include "stairs/engine.h"
#include "stairs/settings.h"

// The firmware runs as two independent tasks:
//
//   lights   reads the sensors and draws the stairs, 1000 times a second (main.cpp);
//   network  Wi-Fi, the clock, the web page and firmware updates (network.cpp).
//
// The lights never wait for the network: a slow phone, a missing router or a firmware
// upload cannot delay a step lighting up. The two tasks only meet here, exchanging small
// copies of data under a lock.

// A snapshot of what the lights task is doing, for the web page.
struct Status {
  uint32_t uptimeS = 0;
  stairs::EngineState engine;
};

class Shared {
 public:
  void begin(const stairs::Settings& settings);

  stairs::Settings settings();
  void setSettings(const stairs::Settings& settings);
  // Goes up by one with every setSettings(); lets the lights task notice a change cheaply.
  uint32_t settingsVersion() const { return settingsVersion_.load(); }

  Status status();
  void setStatus(const Status& status);

  // Set by the web page to make the lights task behave as if a sensor had fired; in the
  // order of stairs::SensorId (first step, last step, under the stairs).
  std::atomic<bool> simulate[stairs::kSensorCount] = {{false}, {false}, {false}};

  // Christmas looks to move on by, or back if negative: one for each press of a button on the
  // web page.
  std::atomic<int32_t> christmasStep{0};

 private:
  SemaphoreHandle_t lock_ = nullptr;
  stairs::Settings settings_;
  std::atomic<uint32_t> settingsVersion_{0};
  Status status_;
};

extern Shared shared;
