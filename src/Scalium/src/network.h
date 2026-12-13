#pragma once

#include <Arduino.h>

// Wi-Fi, the clock, and the task that runs everything network related.
namespace network {

// Start the network task. Call once, after storage::begin().
void start();

// True while the controller offers its own "Scalium-Setup" Wi-Fi network.
bool setupNetworkOpen();

// Name of the Wi-Fi network the controller is set up to join; empty if none yet.
String wifiName();

// Store new Wi-Fi details and restart to use them.
void saveWifi(const String& name, const String& password);

// Restart the controller in about a second, leaving time to answer the web request.
void restartSoon();

}  // namespace network

// The web page and its API (web.cpp). Both run inside the network task.
namespace web {

void begin();
void poll();

}  // namespace web
