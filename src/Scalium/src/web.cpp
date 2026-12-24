#include <Arduino.h>

#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>

#include <ctime>

#include "boot_guard.h"
#include "json_writer.h"
#include "config.h"
#include "network.h"
#include "shared.h"
#include "stairs/engine.h"
#include "stairs/pins.h"
#include "stairs/request_guard.h"
#include "stairs/shape.h"
#include "storage.h"
#include "web_page.h"
#include "wled_app.h"

// The API behind the web page.
//
//   GET  /                the page
//   GET  /api/status      what the stairs are doing right now
//   GET  /api/settings    all settings with their allowed ranges
//   POST /api/settings    change settings: key=value pairs, keys as in settings.h; a new
//                         LED pin, number of steps or LEDs per step restarts the controller
//   POST /api/trigger     end=first|last|under: act as if that sensor had fired
//   POST /api/look        show=next|previous: another Christmas look, within the Christmas hours
//   GET  /api/networks    Wi-Fi networks in range
//   POST /api/wifi        name=...&password=...: store and restart
//   POST /api/restart
//   POST /update          new firmware as a file upload
//
// The routes for the WLED phone app (/json..., /ws) are in wled_app.cpp.
//
// Two rules keep a web page from somewhere else on the internet, opened on a phone in the
// same Wi-Fi, from reconfiguring or reflashing the controller behind the user's back:
//
//   - Everything that changes something must carry the header "X-Requested-With: scalium".
//     A foreign page cannot add that header to a request it sends here.
//   - Every request must be addressed to the controller by its number or its own name,
//     see addressedToController().

namespace web {

namespace {

constexpr char kRequiredHeader[] = "X-Requested-With";
constexpr char kRequiredValue[] = "scalium";
constexpr char kJson[] = "application/json";
constexpr char kText[] = "text/plain";

WebServer server(80);

enum class Upload : uint8_t { None, Refused, Running, Received, Failed };
Upload uploadState = Upload::None;

const char* phaseName(stairs::Phase phase) {
  switch (phase) {
    case stairs::Phase::Active:    return "active";
    case stairs::Phase::ExitDelay: return "leaving";
    case stairs::Phase::SweepOff:  return "switching_off";
    case stairs::Phase::Idle:      break;
  }
  return "idle";
}

const char* reasonName(stairs::ArmReason reason) {
  switch (reason) {
    case stairs::ArmReason::Night:           return "night";
    case stairs::ArmReason::Day:             return "day";
    case stairs::ArmReason::WaitingForClock: return "waiting_for_clock";
    case stairs::ArmReason::NoClock:         return "no_clock";
    case stairs::ArmReason::AnyTime:         return "any_time";
    case stairs::ArmReason::AlwaysOn:        return "always_on";
    case stairs::ArmReason::Christmas:       return "christmas";
    case stairs::ArmReason::SwitchedOff:     break;
  }
  return "off";
}

const char* eventName(stairs::WalkEventType type) {
  switch (type) {
    case stairs::WalkEventType::Started:      return "started";
    case stairs::WalkEventType::StillMoving:  return "still_moving";
    case stairs::WalkEventType::Ignored:      return "ignored";
    case stairs::WalkEventType::Joined:       return "joined";
    case stairs::WalkEventType::BothEnds:     return "both_ends";
    case stairs::WalkEventType::Arrived:      return "arrived";
    case stairs::WalkEventType::ArrivedAgain: return "arrived_again";
    case stairs::WalkEventType::CameBack:     return "came_back";
    case stairs::WalkEventType::Noted:        return "noted";
    case stairs::WalkEventType::GoingDark:    return "going_dark";
    case stairs::WalkEventType::TimedOut:     return "timed_out";
    case stairs::WalkEventType::UnderLit:     return "under_lit";
    case stairs::WalkEventType::UnderDark:    return "under_dark";
    case stairs::WalkEventType::ChristmasBegan: return "christmas_began";
    case stairs::WalkEventType::ChristmasEnded: return "christmas_ended";
    case stairs::WalkEventType::AfterDark:      return "after_dark";
  }
  return "";
}

void sendJson(const Json& json) { server.send(200, kJson, json.text()); }
void sendOk() { server.send(200, kJson, "{\"ok\":true}"); }
void sendError(int code, const char* message) { server.send(code, kText, message); }

// True if the request was sent to the controller's own address or name, and not to a
// foreign site whose name has been pointed here (see stairs/request_guard.h).
bool addressedToController() {
  return stairs::hostIsOwn(server.hostHeader().c_str(), config::kHostname);
}

// The controller's address on the network the request came from: the setup network's own
// address for a phone joined to it, otherwise the one the home Wi-Fi gave it. Worked out
// from the sender's address, because the library's localIP() of a request reads 0.0.0.0:
// the server listens for IPv4 and IPv6 at once, and localIP() expects an IPv4 socket.
IPAddress ownAddress() {
  const IPAddress sender = server.client().remoteIP();
  if (network::setupNetworkOpen() && sender.isV4()) {
    const uint32_t mask = WiFi.softAPSubnetMask();
    if ((uint32_t(sender) & mask) == (uint32_t(WiFi.softAPIP()) & mask)) return WiFi.softAPIP();
  }
  return WiFi.localIP();
}

// Send the browser to the controller's page under the controller's own address. This is
// also what makes phones and laptops joined to the setup network offer the page by
// themselves: their check for a sign-in page gets this answer.
void redirectToOwnAddress() {
  server.sendHeader("Location", "http://" + ownAddress().toString() + "/");
  server.send(302, kText, "");
}

// For requests that only read. Answers the request itself when it returns false.
bool mayRead() {
  if (addressedToController()) return true;
  redirectToOwnAddress();
  return false;
}

// For requests that change something: they must come from the Scalium page. Answers the
// request itself when it returns false.
bool mayChange() {
  if (!addressedToController() || server.header(kRequiredHeader) != kRequiredValue) {
    sendError(403, "Changes are only accepted from the Scalium page.");
    return false;
  }
  return true;
}

void handlePage() {
  if (mayRead()) server.send_P(200, "text/html; charset=utf-8", kWebPage);
}

void handleStatus() {
  if (!mayRead()) return;
  const Status snapshot = shared.status();
  const stairs::EngineState& status = snapshot.engine;
  const bool connected = WiFi.status() == WL_CONNECTED;

  Json json(3300);
  json.object();
  json.add("version", SCALIUM_VERSION);
  json.add("uptime", snapshot.uptimeS);
  json.add("upMs", int64_t(status.uptimeMs));
  json.add("start", bootguard::startReason());
  json.add("heap", uint32_t(ESP.getFreeHeap()));
  json.add("heapLow", uint32_t(ESP.getMinFreeHeap()));
  json.add("time", int64_t(time(nullptr)));
  json.add("clockSet", status.clockSet);
  json.add("localMin", int32_t(status.localMinute));  // the controller's local time, -1 if not known
  json.add("armed", status.armed);
  json.add("reason", reasonName(status.reason));
  json.add("christmas", status.christmas);
  json.add("xmasFrom", int32_t(status.christmasStart));  // start of today's Christmas hours, -1 if not known

  json.object("sun");
  if (status.clockSet) {
    json.add("down", status.sun.down);
    if (status.sun.hasPrevious) {
      json.object("previous").add("t", status.sun.previousUtc).add("sunset", status.sun.previousIsSunset).endObject();
    }
    if (status.sun.hasNext) {
      json.object("next").add("t", status.sun.nextUtc).add("sunset", status.sun.nextIsSunset).endObject();
    }
  }
  json.endObject();

  json.add("phase", phaseName(status.phase));
  json.add("direction", int32_t(status.direction));
  json.add("occupants", uint32_t(status.occupants));
  json.add("twoWay", status.twoWay);
  json.add("walks", status.walks);
  char lit[stairs::kMaxSteps + 1];
  const uint8_t steps = status.steps < stairs::kMaxSteps ? status.steps : stairs::kMaxSteps;
  for (uint8_t i = 0; i < steps; ++i) lit[i] = (status.litMask >> i) & 1u ? '1' : '0';
  lit[steps] = '\0';
  json.add("lit", lit);
  json.add("glowing", status.glowing);
  json.add("effect", uint32_t(status.effect));
  json.add("look", stairs::effectName(status.effect));
  json.object("under").add("on", status.underEnabled).add("lit", status.underLit).endObject();
  json.add("mA", int32_t(status.currentMa + 0.5f));
  json.add("limitMa", shared.settings().get(stairs::Setting::SupplyMa));
  json.add("limited", status.powerLimited);
  json.add("shown", int32_t(status.brightnessShown * 1000.0f + 0.5f));  // tenths of a percent

  json.array("sensors");  // first step, last step, under the stairs
  for (const stairs::SensorState& sensor : status.sensor) {
    json.object()
        .add("active", sensor.active)
        .add("raw", sensor.raw)
        .add("stuck", sensor.stuck)
        .add("triggers", sensor.triggers)
        .add("ago", sensor.sinceTriggerS)
        .add("pulse", sensor.lastPulseMs)
        .endObject();
  }
  json.endArray();

  // The latest decisions, newest first; "at" is on the same clock as "upMs".
  json.array("events");
  for (uint8_t i = 0; i < status.eventCount; ++i) {
    const stairs::EventRecord& event = status.events[i];
    json.object()
        .add("at", int64_t(event.atMs))
        .add("type", eventName(event.type))
        .add("end", int32_t(event.end))
        .add("n", uint32_t(event.count))
        .endObject();
  }
  json.endArray();

  json.object("wifi");
  json.add("connected", connected);
  json.add("setup", network::setupNetworkOpen());
  json.add("name", network::wifiName());
  if (connected) {
    json.add("ip", WiFi.localIP().toString());
    json.add("rssi", int32_t(WiFi.RSSI()));
  }
  json.endObject();

  json.endObject();
  sendJson(json);
}

void addPins(Json& json, const char* key, const uint8_t* pins, uint8_t count) {
  json.array(key);
  for (uint8_t i = 0; i < count; ++i) json.add(nullptr, uint32_t(pins[i]));
  json.endArray();
}

void sendSettings(const stairs::Settings& settings, bool restarting = false) {
  Json json(2200);
  json.object();
  if (restarting) json.add("restarting", true);
  json.object("values");
  for (uint8_t i = 0; i < stairs::kSettingCount; ++i) {
    json.add(stairs::settingInfo(stairs::Setting(i)).key, settings.get(stairs::Setting(i)));
  }
  json.endObject();
  json.object("range");
  for (uint8_t i = 0; i < stairs::kSettingCount; ++i) {
    const stairs::SettingInfo& info = stairs::settingInfo(stairs::Setting(i));
    json.array(info.key);
    json.add(nullptr, info.lowest).add(nullptr, info.highest);
    json.endArray();
  }
  json.endObject();
  json.array("effects");  // the warm looks, numbered as the "effect" setting
  for (uint8_t i = 0; i < stairs::kWarmLookCount; ++i) {
    json.add(nullptr, stairs::effectName(stairs::EffectId(i)));
  }
  json.endArray();
  json.array("christmasLooks");  // in the order they are shown
  for (uint8_t i = stairs::kWarmLookCount; i < stairs::kEffectCount; ++i) {
    json.add(nullptr, stairs::effectName(stairs::EffectId(i)));
  }
  json.endArray();
  addPins(json, "ledPins", stairs::kLedPins, stairs::kLedPinCount);  // the pins that may be chosen
  addPins(json, "sensorPins", stairs::kSensorPins, stairs::kSensorPinCount);
  json.endObject();
  sendJson(json);
}

void handleGetSettings() {
  if (mayRead()) sendSettings(shared.settings());
}

void handlePostSettings() {
  if (!mayChange()) return;

  stairs::Settings settings = shared.settings();
  // Check everything first: either the whole request is applied or none of it.
  for (int i = 0; i < server.args(); ++i) {
    const String name = server.argName(i);
    if (name == "plain") continue;  // the server's own name for a raw request body
    const stairs::Setting setting = stairs::settingByKey(name.c_str());
    int32_t value = 0;
    if (setting == stairs::Setting::Count || !stairs::parseInt(server.arg(i).c_str(), value)) {
      sendError(400, ("Not understood: " + name).c_str());
      return;
    }
    settings.set(setting, value);
  }
  char reason[100];
  if (!stairs::pinsUsable(settings, reason, sizeof reason) || !stairs::shapeUsable(settings, reason, sizeof reason)) {
    sendError(400, reason);
    return;
  }
  // The LED strip and the engine are set up only at start-up (led_output.cpp, main.cpp), so
  // a new LED pin or a new staircase is stored and the controller restarts. Sensors move
  // at once.
  const stairs::Settings before = shared.settings();
  const bool restart = settings.get(stairs::Setting::PinLed) != before.get(stairs::Setting::PinLed) ||
                       stairs::shapeDiffers(settings, before);
  storage::saveSettings(settings);
  shared.setSettings(settings);
  sendSettings(settings, restart);
  if (restart) network::restartSoon();
}

void handleTrigger() {
  if (!mayChange()) return;
  const String end = server.arg("end");
  if (end == "first") {
    shared.simulate[uint8_t(stairs::SensorId::First)] = true;
  } else if (end == "last") {
    shared.simulate[uint8_t(stairs::SensorId::Last)] = true;
  } else if (end == "under") {
    shared.simulate[uint8_t(stairs::SensorId::Under)] = true;
  } else {
    sendError(400, "end must be first, last or under");
    return;
  }
  sendOk();
}

void handleLook() {
  if (!mayChange()) return;
  const String show = server.arg("show");
  if (show != "next" && show != "previous") {
    sendError(400, "show must be next or previous");
    return;
  }
  if (!shared.status().engine.christmas) {
    sendError(409, "The Christmas looks are not being shown now.");
    return;
  }
  shared.christmasStep += show == "next" ? 1 : -1;
  sendOk();
}

void handleNetworks() {
  if (!mayRead()) return;
  const int16_t found = WiFi.scanComplete();
  Json json(600);
  json.object();
  if (found < 0) {
    if (found == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);  // not running: start one
    json.add("scanning", true);
  } else {
    json.add("scanning", false);
    json.array("networks");
    for (int16_t i = 0; i < found && i < 20; ++i) {
      const String name = WiFi.SSID(i);
      bool seen = name.isEmpty();
      for (int16_t j = 0; j < i && !seen; ++j) seen = WiFi.SSID(j) == name;
      if (seen) continue;  // hidden network, or a second access point of one already listed
      json.object().add("name", name).add("rssi", int32_t(WiFi.RSSI(i))).endObject();
    }
    json.endArray();
    WiFi.scanDelete();
  }
  json.endObject();
  sendJson(json);
}

void handleWifi() {
  if (!mayChange()) return;
  const String name = server.arg("name");
  const String password = server.arg("password");
  if (name.isEmpty() || name.length() > 32) {
    sendError(400, "The network name must have 1 to 32 characters.");
    return;
  }
  if (!password.isEmpty() && (password.length() < 8 || password.length() > 63)) {
    sendError(400, "A Wi-Fi password has 8 to 63 characters.");
    return;
  }
  sendOk();
  network::saveWifi(name, password);
}

void handleRestart() {
  if (!mayChange()) return;
  sendOk();
  network::restartSoon();
}

// Called repeatedly while the firmware file arrives. The new firmware is written to the
// spare firmware slot; the running one stays untouched. Only when the whole file has
// arrived and passed the chip's integrity check does the controller switch to it.
void handleUpdateData() {
  HTTPUpload& part = server.upload();
  switch (part.status) {
    case UPLOAD_FILE_START:
      if (!mayChange()) {
        uploadState = Upload::Refused;
      } else if (Update.begin(UPDATE_SIZE_UNKNOWN)) {
        uploadState = Upload::Running;
        Serial.println("Firmware update started");
      } else {
        uploadState = Upload::Failed;
      }
      break;
    case UPLOAD_FILE_WRITE:
      if (uploadState == Upload::Running && Update.write(part.buf, part.currentSize) != part.currentSize) {
        uploadState = Upload::Failed;
      }
      break;
    case UPLOAD_FILE_END:
      if (uploadState == Upload::Running) {
        uploadState = Update.end(true) ? Upload::Received : Upload::Failed;
        Serial.printf("Firmware update %s, %u bytes\n",
                      uploadState == Upload::Received ? "received" : "failed", unsigned(part.totalSize));
      }
      break;
    case UPLOAD_FILE_ABORTED:
      if (uploadState == Upload::Running) Update.abort();
      uploadState = Upload::None;
      break;
  }
}

// Called once, after the whole request has been received.
void handleUpdateDone() {
  const Upload outcome = uploadState;
  uploadState = Upload::None;
  switch (outcome) {
    case Upload::Refused:
      break;  // mayChange() has already answered
    case Upload::Received:
      server.send(200, kText, "OK");
      network::restartSoon();
      break;
    case Upload::Running:  // the file was cut short
      Update.abort();
      sendError(400, "The firmware file did not arrive completely.");
      break;
    case Upload::Failed:
      sendError(500, Update.hasError() ? Update.errorString() : "Could not start the update.");
      break;
    case Upload::None:
      if (mayChange()) sendError(400, "No firmware file in the request.");
      break;
  }
}

void handleNotFound() {
  if (network::setupNetworkOpen()) {
    redirectToOwnAddress();  // on the setup network every address leads to the page
  } else {
    sendError(404, "Not found");
  }
}

}  // namespace

void begin() {
  // The server keeps only the request headers it is told about.
  static const char* headers[8];
  size_t count = 0;
  headers[count++] = kRequiredHeader;
  for (size_t i = 0; i < wledapp::kHeaderCount && count < 8; ++i) headers[count++] = wledapp::kHeaders[i];
  server.collectHeaders(headers, count);

  server.on("/", HTTP_GET, handlePage);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/settings", HTTP_GET, handleGetSettings);
  server.on("/api/settings", HTTP_POST, handlePostSettings);
  server.on("/api/trigger", HTTP_POST, handleTrigger);
  server.on("/api/look", HTTP_POST, handleLook);
  server.on("/api/networks", HTTP_GET, handleNetworks);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.on("/api/restart", HTTP_POST, handleRestart);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateData);
  wledapp::begin(server);
  server.onNotFound(handleNotFound);
  server.begin();
}

void poll() {
  server.handleClient();
  wledapp::poll();
}

}  // namespace web
