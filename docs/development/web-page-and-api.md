# Web page, API, network and the WLED app

Read this before changing `src/web.cpp`, `src/web_page.h`, `src/json_writer.h`, `src/network.cpp`,
`src/storage.cpp` or `src/wled_app.cpp`, or the settings table. What the page offers is in
[Settings](../../src/Scalium/README.md#settings), [Security](../../src/Scalium/README.md#security)
and [The WLED phone app](../../src/Scalium/README.md#the-wled-phone-app). Paths are relative to
`src/Scalium/`.

## Only the real board shows these; the PC tests cannot

After a change here, check on the device that `/api/status` and `/api/settings` parse as JSON.

- **64-bit numbers:** the board's `printf` has no `%lld`. `/api/status` once held the letters `ld`,
  and the live part of the page stood still. `Json::add(int64_t)` writes the digits itself (1.0.1,
  `7d3963e`). In other output, split the number or cast it, as `line()` in `serial_log.cpp` does.
- **The controller's own address:** `client().localIP()` of the `WebServer` reads 0.0.0.0, because
  the server's socket takes IPv4 and IPv6 at once. The setup network sent phones there, and they
  showed "Webpage not available". `ownAddress()` in `web.cpp` works it out from the sender's
  (1.0.1).
- **The time zone:** `configTime()` replaces the `TZ` rule with plain UTC, which would move the
  Christmas hours. Use `configTzTime()` (`askForTheTime()` in `network.cpp`).

## The page is one file that loads nothing

- `web_page.h` holds HTML, styles, script and icons. **Why:** on the setup network there is no
  internet. A font or script from elsewhere would work on the desk and fail at the first setup.

## The English text is the key of its translation

- `t('...')` looks the English text up in `UK`; what is missing shows in English. **Why it works:**
  a forgotten entry is readable, not blank. The price: change one letter of an English text and its
  translation is lost without a word.
- The controller answers in English only, and `serverText()` takes its messages apart to translate
  them. So a message in `web.cpp`, `pins.cpp` or `shape.cpp` has a pattern or an entry in the page.
  Change both together.
- Ukrainian needs three plural forms: `{P0:раз|рази|разів}`, picked by `ukPlural()`.
- Numbers and times use `locale()`, not the browser's language, or an English page in a Ukrainian
  browser shows "2,7 s".
- **Guard:** none. Switch to UA and look at every text you touched, error messages too.

## One settings table feeds storage, API and page

- `STAIRS_SETTINGS` holds key, range and default. **Why it works:** reading, checking and sending
  are one loop each, so a new setting cannot be forgotten in one of them.
- Keys have at most 15 characters, the limit of the ESP32's storage. All values are whole numbers.
- In `FIELDS`, the partner of a `PAIRS` entry must come **right after** it, or it lands in the wrong
  row.
- A setting nobody has changed is not stored at all (`saveSettings()`). So a new default in a later
  version reaches every controller where it was left alone, and no other.
- `POST /api/settings` checks everything first and applies all of it or nothing.
- **Guard:** `test_settings_defaults_and_limits`. **Where:** `settings.h`, `storage.cpp`, `web.cpp`.

## A new event has to be named in five places

`WalkEventType` is worded in `eventName()` (`src/web.cpp`), `eventText()` and `UK`
(`src/web_page.h`), `src/serial_log.cpp` and `sim_event_name()` (`simulator/sim.cpp`), and the
simulator's page has its own wording in `simulator/index.html`. No test covers this. The page shows
the bare name of an event it does not know.

## Two rules keep other websites out

- **The header** `X-Requested-With: scalium` on every change: a page from elsewhere, opened on a
  phone in the same Wi-Fi, cannot add it to a request sent here.
- **The Host** must be the controller's number or name (`hostIsOwn()`). This is against DNS
  rebinding, where a foreign site points its own name at the controller. The browser then takes the
  two for one site and the header alone is no protection.
- A new route starts with `mayRead()` or `mayChange()`. An upload is checked at its first piece,
  before anything is written (`handleUpdateData()`).
- **Guard:** `test_requests_to_the_controller_itself`, `test_requests_meant_for_another_site`. That
  a route calls the check, no test sees.

## The setup network is an open door, so it opens only for somebody setting up

- It has no password. It opens without stored details, with details that have **never** worked, or
  with the BOOT button. **Tempting:** opening it whenever the Wi-Fi is gone. After a power cut the
  router starts more slowly than the controller, and the door would be open each time.
- While it is open, the library must not look for the home Wi-Fi by itself, and nothing does while a
  phone is connected. There is one radio: searching takes it away from the phone for seconds, and
  the page stalls or the network is lost.
- **Where:** `manageWifi()` and `openSetupNetwork()` in `src/network.cpp`. No tests.

## The WLED app: only the part of WLED it needs

- **No header, but no website either:** the app cannot send the header. Browsers always name the
  site a WebSocket or a POST comes from (`Origin`), apps name none. So a request without the header
  passes only without a foreign `Origin` (`originAllowed()`), and only for on/off and brightness.
- **`opt` is 0** in the info the app gets, so it never offers to install WLED on the stairs.
- **The WebSocket lives on the same `WebServer`:** `handleWebSocket()` keeps a copy of the
  `WiFiClient`. The server drops its own reference after the call without closing the connection, so
  the copy keeps it open. No second server or library is needed.
- The slider sends many values, so settings are stored 3 s after the last (`kSaveAfterMs`).
- **Guard:** `test_who_may_change_things`, `test_state_messages_from_the_app` and the
  `test_websocket_*` tests cover parsing. The connection itself needs the app or a WebSocket client.
- **Where:** `src/wled_app.cpp`, `lib/stairs/src/stairs/wled_api.*`, 1.2.0 (`9924326`).
