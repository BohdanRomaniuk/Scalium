#pragma once

#include <WebServer.h>

// Makes the stairs show up in the WLED phone app (Android and iOS), next to real WLED
// lights: the app finds the controller on the Wi-Fi, lists it with an on/off switch, a
// brightness slider and the colour of the current look, and shows the Scalium page when
// it is tapped.
//
//   GET  /json, /json/si   state and info together
//   GET  /json/state       on/off, brightness, colour
//   GET  /json/info        name, version, LEDs, Wi-Fi signal; firmware updates reported as off
//   POST /json/state       {"on":true|false|"t"} and/or {"bri":0..255}
//   GET  /ws               WebSocket: the same state and info whenever they change; takes
//                          the same messages as POST /json/state
//
// The switch sets the mode to Off, and back to what it was before (Auto if not known).
// The slider sets the brightness of what the stairs show now: the Christmas brightness
// during the Christmas hours, otherwise the brightness of the walks.
//
// The app cannot install firmware: it is told that updates are switched off, and the
// update page only takes files from the Scalium page anyway (see web.cpp).
namespace wledapp {

// The request headers this needs; web.cpp collects them together with its own.
extern const char* const kHeaders[];
extern const size_t kHeaderCount;

// Add the routes above to the server.
void begin(WebServer& server);

// Look after the WebSocket connections. Call often, from the network task.
void poll();

// Tell the Wi-Fi that a WLED light is here, the way the app looks for one. Call once
// after MDNS.begin().
void announce();

}  // namespace wledapp
