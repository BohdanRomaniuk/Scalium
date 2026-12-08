#include "storage.h"

#include <Preferences.h>

namespace storage {

namespace {

constexpr char kNamespace[] = "scalium";
constexpr char kWifiName[] = "wifiName";
constexpr char kWifiPassword[] = "wifiPass";
constexpr char kWifiWorked[] = "wifiWorked";
constexpr char kAdminPassword[] = "adminPass";

Preferences prefs;

void putString(const char* key, const String& value) {
  if (value.isEmpty()) {
    prefs.remove(key);
  } else if (prefs.getString(key, "") != value) {
    prefs.putString(key, value);
  }
}

}  // namespace

void begin() { prefs.begin(kNamespace, false); }

stairs::Settings loadSettings() {
  stairs::Settings settings;
  for (uint8_t i = 0; i < stairs::kSettingCount; ++i) {
    const stairs::Setting setting = stairs::Setting(i);
    const stairs::SettingInfo& info = stairs::settingInfo(setting);
    settings.set(setting, prefs.getInt(info.key, info.initial));
  }
  return settings;
}

void saveSettings(const stairs::Settings& settings) {
  for (uint8_t i = 0; i < stairs::kSettingCount; ++i) {
    const stairs::Setting setting = stairs::Setting(i);
    const stairs::SettingInfo& info = stairs::settingInfo(setting);
    const int32_t value = settings.get(setting);
    // A value that was never stored reads back as the default, so defaults are not
    // written at all and a changed default in a later firmware takes effect.
    if (prefs.getInt(info.key, info.initial) != value) prefs.putInt(info.key, value);
  }
}

String wifiName() { return prefs.getString(kWifiName, ""); }
String wifiPassword() { return prefs.getString(kWifiPassword, ""); }

void saveWifi(const String& name, const String& password) {
  putString(kWifiName, name);
  putString(kWifiPassword, password);
  setWifiWorked(false);
}

bool wifiWorked() { return prefs.getBool(kWifiWorked, false); }

void setWifiWorked(bool worked) {
  if (wifiWorked() != worked) prefs.putBool(kWifiWorked, worked);
}

String adminPassword() { return prefs.getString(kAdminPassword, ""); }
void saveAdminPassword(const String& password) { putString(kAdminPassword, password); }

}  // namespace storage
