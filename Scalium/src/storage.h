#pragma once

#include <Arduino.h>

#include "stairs/settings.h"

// What survives a power cut. Kept in the ESP32's built-in key-value store ("NVS"), which
// spreads writes over the flash chip by itself.
//
// The Wi-Fi password and the admin password are stored here and nowhere else. They are
// never printed to the serial port and never sent back over the network.
namespace storage {

void begin();

// Stored settings; anything not stored yet, or out of range, comes back as its default.
stairs::Settings loadSettings();
// Writes only the values that differ from what is stored.
void saveSettings(const stairs::Settings& settings);

String wifiName();
String wifiPassword();
// Storing new details also forgets that the old ones had worked.
void saveWifi(const String& name, const String& password);
// Whether the stored details have connected at least once.
bool wifiWorked();
void setWifiWorked(bool worked);

String adminPassword();
void saveAdminPassword(const String& password);

}  // namespace storage
