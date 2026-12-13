#include "network.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <WiFi.h>

#include "config.h"
#include "storage.h"
#include "wled_app.h"

namespace network {

namespace {

constexpr uint32_t kRetryEveryMs = 30000;
constexpr uint32_t kRestartDelayMs = 1200;
constexpr uint32_t kButtonHoldMs = 3000;
constexpr uint32_t kTaskStackBytes = 12288;

String wifiNameStored;
String wifiPasswordStored;
bool wifiWorked = false;  // the stored details have connected at least once

DNSServer dns;
bool setupOpen = false;
bool setupOffered = false;   // opened by itself once since start-up
uint32_t setupInUseMs = 0;   // when it was opened, or last had a phone connected
uint32_t lastAttemptMs = 0;
bool wasConnected = false;
bool mdnsRunning = false;
bool restartPending = false;
uint32_t restartAtMs = 0;
bool buttonDown = false;
bool buttonReported = false;
uint32_t buttonDownSinceMs = 0;

void connect() {
  lastAttemptMs = millis();
  WiFi.begin(wifiNameStored.c_str(), wifiPasswordStored.c_str());
}

// The clock counts UTC. Sunrise and sunset are worked out in UTC, and the web page shows
// times in the time zone of the phone that views it; the time zone rule in config.h only
// serves the Christmas hours. (configTime() would replace it with plain UTC, hence
// configTzTime().) Asking again whenever Wi-Fi comes up gets the time within seconds
// instead of at the next scheduled attempt.
void askForTheTime() {
  configTzTime(config::kTimeZone, config::kNtpServer1, config::kNtpServer2, config::kNtpServer3);
}

// Open the controller's own Wi-Fi network. Every web address typed on a phone joined to
// it leads to the controller's page, which is what makes phones pop up the setup page.
void openSetupNetwork() {
  WiFi.mode(WIFI_AP_STA);
  // The one radio now has two jobs. Looking for the home Wi-Fi takes it away from the
  // setup network for seconds at a time, because it has to listen on every channel in
  // turn; the phone then meets a page that stalls, or loses the network altogether. So
  // the library must not keep looking by itself: manageWifi() makes single attempts, and
  // none at all while a phone is connected.
  WiFi.setAutoReconnect(false);
  WiFi.softAP(config::kSetupNetwork);
  dns.setErrorReplyCode(DNSReplyCode::NoError);
  dns.start(53, "*", WiFi.softAPIP());
  setupOpen = true;
  setupInUseMs = millis();
  Serial.printf("Setup network \"%s\" open, page at http://%s\n", config::kSetupNetwork,
                WiFi.softAPIP().toString().c_str());
}

void closeSetupNetwork() {
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  setupOpen = false;
  Serial.println("Setup network closed");
}

// True once, when the button on the board has been held down for three seconds.
bool setupButtonHeld(uint32_t nowMs) {
  if (config::kPinSetupButton < 0) return false;
  if (digitalRead(config::kPinSetupButton) != LOW) {
    buttonDown = false;
    return false;
  }
  if (!buttonDown) {
    buttonDown = true;
    buttonReported = false;
    buttonDownSinceMs = nowMs;
  }
  if (buttonReported || nowMs - buttonDownSinceMs < kButtonHoldMs) return false;
  buttonReported = true;
  return true;
}

void manageWifi() {
  const uint32_t nowMs = millis();
  const bool connected = WiFi.status() == WL_CONNECTED;
  const bool haveDetails = !wifiNameStored.isEmpty();

  if (connected && !wasConnected) {
    Serial.printf("Wi-Fi connected, page at http://%s or http://%s.local\n",
                  WiFi.localIP().toString().c_str(), config::kHostname);
    if (!wifiWorked) {
      wifiWorked = true;
      storage::setWifiWorked(true);
    }
    askForTheTime();
    if (!mdnsRunning && MDNS.begin(config::kHostname)) {
      MDNS.addService("http", "tcp", 80);
      wledapp::announce();  // so the WLED phone app finds the stairs
      mdnsRunning = true;
    }
    if (setupOpen) closeSetupNetwork();
  } else if (!connected && wasConnected) {
    Serial.println("Wi-Fi connection lost");
    lastAttemptMs = nowMs;
  }
  wasConnected = connected;

  const bool phoneOnSetup = setupOpen && WiFi.softAPgetStationNum() > 0;
  if (haveDetails && !connected && !phoneOnSetup && nowMs - lastAttemptMs >= kRetryEveryMs) {
    WiFi.disconnect();
    connect();
  }

  // The setup network is an open door: whoever joins it can change settings and install
  // firmware. So it opens only when somebody is evidently setting the controller up:
  //   - at start-up, while no Wi-Fi details are stored;
  //   - shortly after start-up, while the stored details have never worked (most likely
  //     a typing mistake). Details that have worked before do not count: after a power
  //     cut the router simply needs longer to start than the controller does;
  //   - when the button on the board is held down for three seconds.
  // It closes when the controller has joined the home Wi-Fi, or when no phone has been
  // connected to it for a while.
  const bool offer = haveDetails && !wifiWorked && !connected && !setupOffered &&
                     nowMs >= config::kSetupOfferAfterMs;
  if (offer) setupOffered = true;
  if ((offer || setupButtonHeld(nowMs)) && !setupOpen) openSetupNetwork();

  if (setupOpen) {
    if (phoneOnSetup) setupInUseMs = nowMs;
    if (nowMs - setupInUseMs >= config::kSetupOpenForMs) closeSetupNetwork();
  }
}

// Board LED: fast blink while the setup network is open, slow blink while the home Wi-Fi
// cannot be reached, off when all is well.
void showState() {
  if (config::kPinStatusLed < 0) return;
  const uint32_t nowMs = millis();
  bool on = false;
  if (setupOpen) {
    on = (nowMs / 150) % 2 == 0;
  } else if (!wifiNameStored.isEmpty() && WiFi.status() != WL_CONNECTED) {
    on = (nowMs / 1000) % 2 == 0;
  }
  digitalWrite(config::kPinStatusLed, on ? HIGH : LOW);
}

void task(void*) {
  if (config::kPinStatusLed >= 0) pinMode(config::kPinStatusLed, OUTPUT);
  if (config::kPinSetupButton >= 0) pinMode(config::kPinSetupButton, INPUT_PULLUP);

  WiFi.persistent(false);  // Wi-Fi details are kept by storage.cpp only
  WiFi.setHostname(config::kHostname);
  WiFi.setAutoReconnect(true);

  if (wifiNameStored.isEmpty()) {
    openSetupNetwork();
    setupOffered = true;
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);  // quicker answers from the web page
    connect();
  }

  web::begin();

  for (;;) {
    manageWifi();
    if (setupOpen) dns.processNextRequest();
    web::poll();
    showState();
    if (restartPending && int32_t(millis() - restartAtMs) >= 0) {
      Serial.println("Restarting");
      Serial.flush();
      ESP.restart();
    }
    delay(2);
  }
}

}  // namespace

void start() {
  wifiNameStored = storage::wifiName();
  wifiPasswordStored = storage::wifiPassword();
  wifiWorked = storage::wifiWorked();
  // Core 0 is where the Wi-Fi driver runs; the lights task has core 1 to itself.
  xTaskCreatePinnedToCore(task, "network", kTaskStackBytes, nullptr, 1, nullptr, 0);
}

bool setupNetworkOpen() { return setupOpen; }

String wifiName() { return wifiNameStored; }

void saveWifi(const String& name, const String& password) {
  storage::saveWifi(name, password);
  restartSoon();
}

void restartSoon() {
  restartAtMs = millis() + kRestartDelayMs;
  restartPending = true;
}

}  // namespace network
