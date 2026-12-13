#include "wled_app.h"

#include <ESPmDNS.h>
#include <WiFi.h>
#include <mbedtls/base64.h>
#include <mbedtls/sha1.h>

#include <cmath>
#include <cstring>

#include "config.h"
#include "json_writer.h"
#include "shared.h"
#include "stairs/effects.h"
#include "stairs/request_guard.h"
#include "stairs/wled_api.h"
#include "storage.h"

namespace wledapp {

const char* const kHeaders[] = {"Origin", "Upgrade", "Sec-WebSocket-Key", "Sec-WebSocket-Version"};
const size_t kHeaderCount = sizeof(kHeaders) / sizeof(kHeaders[0]);

namespace {

namespace wled = stairs::wled;
namespace ws = stairs::wled::ws;

constexpr char kJson[] = "application/json";
constexpr char kScaliumHeader[] = "X-Requested-With";  // see web.cpp
constexpr char kScaliumValue[] = "scalium";

constexpr size_t kMaxClients = 4;
constexpr size_t kReceiveBuffer = 512;     // the app's messages are a few dozen bytes
constexpr uint32_t kCheckEveryMs = 1000;   // how often a change is looked for
constexpr uint32_t kSaveAfterMs = 3000;    // settings are stored once the slider is let go

WebServer* server = nullptr;

// What the app shows.
struct Light {
  bool on = false;
  uint8_t bri = 0;
  uint8_t r = 0, g = 0, b = 0;

  bool operator!=(const Light& other) const {
    return on != other.on || bri != other.bri || r != other.r || g != other.g || b != other.b;
  }
};

struct Client {
  WiFiClient socket;
  bool used = false;
  uint32_t sinceMs = 0;
  uint8_t data[kReceiveBuffer];
  size_t have = 0;
};

Client clients[kMaxClients];
Light lastSent;
uint32_t lastCheckMs = 0;
// The mode before the app switched the stairs off, to go back to when it switches them on.
stairs::Mode modeBeforeOff = stairs::Mode::Auto;
bool savePending = false;
uint32_t changedAtMs = 0;

uint8_t toByte(float value) { return value <= 0.0f ? 0 : value >= 255.0f ? 255 : uint8_t(lroundf(value)); }

// The colour of the look shown now, from the middle of the middle step.
void lookColour(const stairs::Settings& settings, uint8_t steps, stairs::EffectId effect, Light& light) {
  stairs::FrameInfo frame;
  frame.steps = steps;
  frame.warmth = float(settings.get(stairs::Setting::Warmth)) / 100.0f;
  const stairs::Color c = stairs::effectColor(effect, frame, steps / 2, 0.0f);
  light.r = toByte(c.r);
  light.g = toByte(c.g);
  light.b = toByte(c.b);
}

// The brightness setting the slider stands for at the moment.
stairs::Setting brightnessSetting(const Status& status) {
  return status.engine.christmas ? stairs::Setting::ChristmasBright : stairs::Setting::Brightness;
}

Light currentLight() {
  const stairs::Settings settings = shared.settings();
  const Status status = shared.status();
  Light light;
  light.on = settings.mode() != stairs::Mode::Off;
  light.bri = wled::briFromPercent(settings.get(brightnessSetting(status)));
  lookColour(settings, status.engine.steps, status.engine.effect, light);
  return light;
}

// 0..100 from the Wi-Fi signal in dBm, the way WLED reports it.
int32_t signalQuality(int32_t rssi) {
  const int32_t quality = 2 * (rssi + 100);
  return quality < 0 ? 0 : quality > 100 ? 100 : quality;
}

String macHex() {
  String mac = WiFi.macAddress();
  mac.replace(":", "");
  mac.toLowerCase();
  return mac;
}

void addState(Json& json, const Light& light, const char* key) {
  const uint32_t leds = shared.status().engine.leds;
  json.object(key);
  json.add("on", light.on);
  json.add("bri", uint32_t(light.bri));
  json.add("transition", uint32_t(7));
  json.add("ps", int32_t(-1));
  json.add("pl", int32_t(-1));
  json.add("mainseg", uint32_t(0));
  json.array("seg");
  json.object();
  json.add("id", uint32_t(0));
  json.add("start", uint32_t(0));
  json.add("stop", leds);
  json.add("len", leds);
  json.add("on", light.on);
  json.add("bri", uint32_t(255));
  json.array("col");
  json.array().add(nullptr, uint32_t(light.r)).add(nullptr, uint32_t(light.g)).add(nullptr, uint32_t(light.b)).endArray();
  json.endArray();
  json.add("sel", true);
  json.endObject();
  json.endArray();
  json.endObject();
}

void addInfo(Json& json, const char* key) {
  const Status status = shared.status();
  const bool connected = WiFi.status() == WL_CONNECTED;
  const int32_t rssi = connected ? int32_t(WiFi.RSSI()) : -100;
  uint32_t sockets = 0;
  for (const Client& client : clients) sockets += client.used ? 1 : 0;

  json.object(key);
  json.add("ver", SCALIUM_VERSION);
  json.add("name", "Scalium");
  json.add("brand", "Scalium");
  json.add("product", "Staircase lighting");
  json.add("arch", "esp32");
  json.add("mac", macHex());
  json.add("ip", connected ? WiFi.localIP().toString() : String(""));
  json.add("uptime", status.uptimeS);
  json.add("freeheap", uint32_t(ESP.getFreeHeap()));
  json.add("ws", sockets);
  json.add("live", false);
  // Bit 1 of "opt" says whether firmware can be installed over Wi-Fi. Reported as off, so
  // the app never offers to put WLED on the stairs.
  json.add("opt", uint32_t(0));
  json.object("leds");
  json.add("count", uint32_t(status.engine.leds));
  json.add("pwr", int32_t(status.engine.currentMa + 0.5f));
  json.add("maxpwr", shared.settings().get(stairs::Setting::SupplyMa));
  json.add("fps", uint32_t(1000 / config::kFrameMs));
  json.add("maxseg", uint32_t(1));
  json.endObject();
  json.object("wifi");
  json.add("bssid", connected ? WiFi.BSSIDstr() : String(""));
  json.add("rssi", rssi);
  json.add("signal", signalQuality(rssi));
  json.add("channel", int32_t(connected ? WiFi.channel() : 0));
  json.add("ap", false);
  json.endObject();
  json.endObject();
}

String stateAndInfo(const Light& light) {
  Json json(900);
  json.object();
  addState(json, light, "state");
  addInfo(json, "info");
  json.endObject();
  return json.text();
}

String stateOnly(const Light& light) {
  Json json(300);
  addState(json, light, nullptr);
  return json.text();
}

String infoOnly() {
  Json json(600);
  addInfo(json, nullptr);
  return json.text();
}

// Carry out what the app asks for. Returns true if anything changed.
bool apply(const wled::StateRequest& request) {
  stairs::Settings settings = shared.settings();
  const Status status = shared.status();
  const stairs::Mode mode = settings.mode();
  const bool isOn = mode != stairs::Mode::Off;
  bool changed = false;

  bool wantOn = isOn;
  if (request.hasOn) wantOn = request.toggle ? !isOn : request.on;
  if (request.hasBri && request.bri == 0) {
    wantOn = false;  // WLED's brightness 0 means off
  } else if (request.hasBri) {
    changed |= settings.set(brightnessSetting(status), wled::percentFromBri(request.bri));
  }

  if (!wantOn && isOn) {
    modeBeforeOff = mode;
    changed |= settings.set(stairs::Setting::Mode, int32_t(stairs::Mode::Off));
  } else if (wantOn && !isOn) {
    changed |= settings.set(stairs::Setting::Mode, int32_t(modeBeforeOff));
  }

  if (changed) {
    shared.setSettings(settings);
    savePending = true;
    changedAtMs = millis();
  }
  return changed;
}

void sendFrame(Client& client, uint8_t opcode, const uint8_t* payload, size_t length) {
  uint8_t header[10];
  const size_t headerLength = ws::writeHeader(opcode, length, header);
  client.socket.write(header, headerLength);
  if (length > 0) client.socket.write(payload, length);
}

void sendText(Client& client, const String& text) {
  sendFrame(client, ws::kText, reinterpret_cast<const uint8_t*>(text.c_str()), text.length());
}

void drop(Client& client) {
  client.socket.stop();
  client.used = false;
  client.have = 0;
}

void broadcast(const Light& light) {
  lastSent = light;
  const String text = stateAndInfo(light);
  for (Client& client : clients) {
    if (client.used) sendText(client, text);
  }
}

// Like web.cpp's rules, with one difference: the app cannot add the Scalium page's own
// header, so a request without it is accepted if it does not come from a web page of
// another site (see stairs::wled::originAllowed).
bool mayRead() { return stairs::hostIsOwn(server->hostHeader().c_str(), config::kHostname); }

bool mayChange() {
  if (!mayRead()) return false;
  if (server->header(kScaliumHeader) == kScaliumValue) return true;
  return wled::originAllowed(server->header("Origin").c_str(), server->hostHeader().c_str());
}

void refuse() { server->send(403, "text/plain", "Not allowed."); }

void handleStateAndInfo() {
  if (mayRead()) server->send(200, kJson, stateAndInfo(currentLight()));
  else refuse();
}

void handleState() {
  if (mayRead()) server->send(200, kJson, stateOnly(currentLight()));
  else refuse();
}

void handleInfo() {
  if (mayRead()) server->send(200, kJson, infoOnly());
  else refuse();
}

void handlePostState() {
  if (!mayChange()) {
    refuse();
    return;
  }
  const String body = server->arg("plain");
  wled::StateRequest request;
  if (!wled::parseStateRequest(body.c_str(), body.length(), request)) {
    server->send(400, kJson, "{\"error\":9}");
    return;
  }
  apply(request);
  const Light light = currentLight();
  server->send(200, kJson, stateOnly(light));
  if (light != lastSent) broadcast(light);
}

// RFC 6455: the answer to the key proves that this server understood the request.
String acceptKey(const String& key) {
  const String text = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
  uint8_t digest[20];
  mbedtls_sha1_ret(reinterpret_cast<const uint8_t*>(text.c_str()), text.length(), digest);
  uint8_t encoded[32];
  size_t length = 0;
  mbedtls_base64_encode(encoded, sizeof(encoded), &length, digest, sizeof(digest));
  return String(reinterpret_cast<const char*>(encoded)).substring(0, length);
}

void handleWebSocket() {
  if (!mayChange()) {
    refuse();
    return;
  }
  String upgrade = server->header("Upgrade");
  upgrade.toLowerCase();
  const String key = server->header("Sec-WebSocket-Key");
  if (upgrade != "websocket" || key.isEmpty() || server->header("Sec-WebSocket-Version") != "13") {
    server->send(400, "text/plain", "WebSocket only.");
    return;
  }

  // A free place, or else the connection open the longest, most likely a phone gone away.
  Client* slot = nullptr;
  for (Client& client : clients) {
    if (!client.used) {
      slot = &client;
      break;
    }
    if (slot == nullptr || client.sinceMs < slot->sinceMs) slot = &client;
  }
  if (slot->used) drop(*slot);

  // From here on the connection belongs to this file: the server lets go of it after this
  // function returns, without closing it.
  slot->socket = server->client();
  slot->used = true;
  slot->sinceMs = millis();
  slot->have = 0;
  slot->socket.setNoDelay(true);
  slot->socket.print(String("HTTP/1.1 101 Switching Protocols\r\n"
                            "Upgrade: websocket\r\n"
                            "Connection: Upgrade\r\n"
                            "Sec-WebSocket-Accept: ") +
                     acceptKey(key) + "\r\n\r\n");
  sendText(*slot, stateAndInfo(currentLight()));
}

// Read what has arrived from one app and act on every complete message.
void serve(Client& client) {
  if (!client.socket.connected()) {
    drop(client);
    return;
  }
  const int available = client.socket.available();
  if (available > 0 && client.have < kReceiveBuffer) {
    const int got = client.socket.read(client.data + client.have, kReceiveBuffer - client.have);
    if (got > 0) client.have += size_t(got);
  }

  while (client.have > 0) {
    ws::FrameHeader frame;
    const ws::Parse parse = ws::parseHeader(client.data, client.have, frame);
    if (parse == ws::Parse::NeedMore) {
      if (client.have == kReceiveBuffer) drop(client);
      return;
    }
    const uint64_t total = frame.headerLength + frame.payloadLength;
    if (parse == ws::Parse::Invalid || !frame.masked || total > kReceiveBuffer) {
      drop(client);  // not following the rules, or more than any message from the app
      return;
    }
    if (client.have < total) return;  // the rest is still on its way

    uint8_t* payload = client.data + frame.headerLength;
    const size_t length = size_t(frame.payloadLength);
    ws::unmask(payload, length, frame.mask);
    switch (frame.opcode) {
      case ws::kText:
        if (frame.fin) {
          wled::StateRequest request;
          if (wled::parseStateRequest(reinterpret_cast<const char*>(payload), length, request)) {
            apply(request);
            broadcast(currentLight());  // the app waits for the new state as its answer
          }
        }
        break;
      case ws::kPing:
        sendFrame(client, ws::kPong, payload, length);
        break;
      case ws::kClose:
        sendFrame(client, ws::kClose, payload, length < 2 ? length : 2);
        drop(client);
        return;
      default:
        break;  // pongs, and binary or split messages, which the app does not send
    }
    memmove(client.data, client.data + total, client.have - size_t(total));
    client.have -= size_t(total);
  }
}

}  // namespace

void begin(WebServer& webServer) {
  server = &webServer;
  server->on("/json", HTTP_GET, handleStateAndInfo);
  server->on("/json/si", HTTP_GET, handleStateAndInfo);
  server->on("/json/state", HTTP_GET, handleState);
  server->on("/json/info", HTTP_GET, handleInfo);
  server->on("/json", HTTP_POST, handlePostState);
  server->on("/json/state", HTTP_POST, handlePostState);
  server->on("/json/si", HTTP_POST, handlePostState);
  server->on("/ws", HTTP_GET, handleWebSocket);
}

void poll() {
  for (Client& client : clients) {
    if (client.used) serve(client);
  }

  const uint32_t nowMs = millis();
  if (savePending && nowMs - changedAtMs >= kSaveAfterMs) {
    savePending = false;
    storage::saveSettings(shared.settings());
  }

  // Changes made on the Scalium page, by the clock (Christmas hours) or by a new look.
  if (nowMs - lastCheckMs >= kCheckEveryMs) {
    lastCheckMs = nowMs;
    bool anyone = false;
    for (const Client& client : clients) anyone |= client.used;
    if (anyone) {
      const Light light = currentLight();
      if (light != lastSent) broadcast(light);
    }
  }
}

void announce() {
  MDNS.addService("wled", "tcp", 80);
  MDNS.addServiceTxt("wled", "tcp", "mac", macHex().c_str());
}

}  // namespace wledapp
