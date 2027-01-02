# Architecture

## Scope

DevicePortal owns the web portal stack:

- the HTTP server
- the state stream
- the config access point (AP) with captive DNS
- the shared REST routes
- the session guard
- the over-the-air (OTA) upload
- the UI shell

It does not own the WiFi connection state machine, build metadata or application domain state.

WebOta streams the firmware image into the OTA partition, rejects non-`0xE9` images and schedules a reboot after the response.

The config AP runs in `WIFI_AP_STA` mode on both ESP32 and ESP8266. The station link stays up, so MQTT and the state stream keep working while a client connects to the AP.

## Platform layer

`PortalPlatform.h` holds the platform-specific seams: the WiFi header, the SoftAP MAC read, the random source, the free-heap metric, the station IPv6 addresses, the config AP WiFi mode, the OTA start and abort calls, the reboot call and the binary response call. The rest of the library has no platform-specific code.

| Seam | ESP8266 | ESP32 |
| -- | -- | -- |
| `minFreeHeap()` | `ESP.getFreeHeap()` | `ESP.getMinFreeHeap()` |
| `beginOta()` | `Update.runAsync(true)`, then `Update.begin()` | `Update.begin()` |
| `abortOta()` | `Update.end(false)` | `Update.abort()` |
| `beginBinaryResponse()` | `beginResponse_P()` | `beginResponse()` |
| `stationIpv6()` | Empty | One address on each line |

Consumers declare their own `ESPAsyncWebServer` and `AsyncTCP` dependencies because the compatible forks differ per platform.

## Boundaries

- `ConfigStore` holds hostname, WiFi networks, time settings, an opaque password hash and the default hostname. DevicePortal reads and writes those values through the library API.
- The app supplies a `PasswordVerifier` and a `PasswordWriter`. DevicePortal generates a new password for `/api/regenerate` and writes it through the writer. The session token stays in RAM. A new password also creates a new token: the browser that asks for it stays logged in, and every other browser is logged out.
- The app sets its callbacks with `setApStateCallback()` and `setCredentialsChangedCallback()`. DevicePortal starts and stops the AP and captive DNS, and stops the AP when WiFi networks are saved; the app decides how its own WiFi manager reacts.
- `StatusProvider` appends app-specific JSON members to `/api/status`. The same members enter the Server-Sent Events (SSE) patch when they change. `DeviceInfoProvider` appends JSON members to the hostname and version in `/api/device`. `ExtraRouteRegistrar` registers app-specific routes.
- `PortalConfig::appJsonSize` is the room for the members of one provider call, 512 bytes by default. An app with more members sets a larger size.

## Route contract

The shared routes use a fixed contract:

- `/api/status`
- `/api/session`
- `/api/login`
- `/api/logout`
- `/api/regenerate`
- `/api/hostname`
- `/api/wifi`
- `/api/time`
- `/api/device`
- `/api/ota/upload`

The state stream uses `/api/stream`.

Write routes require an unlocked session, unless the config AP is active or no password is configured.

## State stream

The browser fetches `/api/status` once to prime its state. `/api/stream` then sends a `patch` event only when a status field changes. The payload is a JSON object with the changed fields. App-specific members from `StatusProvider` enter as one opaque fragment when that fragment changes. The browser merges each patch into the primed state and calls each tab's `state(status)` callback.

Two status fields have a special format:

- `ip6` lists the station IPv6 addresses (link-local, global and unique local), one address on each line.
- `localTime` is `YYYY-MM-DD HH:MM:SS` in the configured timezone, or an empty string while the clock is not set.

## UI shell

`webui/index.html`, `style.css` and `app.js` provide the Device, Settings, WiFi, Time and Firmware tabs. [`DESIGN.md`](DESIGN.md) records the design direction.

### Layout and navigation

The shell uses a compact left rail on desktop and a top row on narrow screens. Section buttons use `role="tab"` in a `role="tablist"` with arrow-key navigation. The page opens on the Device tab. The active tab is stored in the URL hash, so a reload restores it.

The login overlay is a native `dialog`. While the session is locked, the settings tabs are greyed out and their content stays hidden. Clicking a greyed-out tab opens the login overlay.

### Settings tab

The Settings tab fills the hostname field with the current hostname at page load. An empty hostname removes the stored name, so the app default from `ConfigStore::setDefaultHostname()` applies.

### WiFi tab

The WiFi tab shows only the stored networks, each with a Remove button. An Add button adds networks, up to 10.

Passwords are write-only: `GET /api/wifi` returns only `hasPass` per network. In the form, an empty password field keeps the stored password, and the Open checkbox clears it. In `POST /api/wifi`:

- A network without a `pass` key keeps the stored password of the network with the same SSID.
- `"pass":""` clears the stored password.

### Time tab

The Time tab shows `localTime`, a list of common timezones and the raw POSIX string under Advanced. A POSIX string that matches no list entry selects Custom.

### App extensions

- `app-extra.css` loads after `style.css` and carries app-specific style overrides.
- `app-extra.js` calls `DevicePortal.registerTab()` with an id, a label, optional `html`, an optional `access`, an optional `init()` and an optional `state(status)` callback. App tabs come after the Device tab and before the other generic tabs, in registration order. A tab with `access: "settings"` needs an unlocked session; the default is `"public"`.
- `DevicePortal.setHero(node)` shows an app-supplied live view in a full-width card at the top of the Device tab. The card stays hidden until an app calls it.
- `DevicePortal.addCard(node)` adds an app-supplied card at the end of the Device tab.

### Defaults and overrides

The shell is baked into `src/DefaultWebContent.h`. A null pointer in `PortalConfig` selects that default. A non-null pointer overrides only that file. An app can:

- accept all defaults
- override one file, such as `app-extra.css` or `app-extra.js`
- replace all five files with its own generated blobs

To override one file, copy only that file into the project `webui/` directory and pass its generated blob to `PortalConfig`. The generator writes all five blobs to `WebContent.h`. For a file that is absent from that directory, it prints a warning and writes an empty blob, so leave that pointer null.

Refresh the library defaults with `python3 tools/generate_webui_header.py --prefix DEVICE_PORTAL --output src/DefaultWebContent.h`.

## Host tests

`PortalJson` and `PortalConfigCodec` have no Arduino dependency. `make test` compiles them with a memory-backed ConfigStore storage and checks the status JSON, status patch, WiFi codec and time codec. The test target uses `../ConfigStore/src` for the ConfigStore headers. Override `CONFIGSTORE_INC` when the library lives elsewhere.
