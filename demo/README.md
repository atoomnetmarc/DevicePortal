# DevicePortal browser demo

This demo runs the firmware of the [example project](../example-project/src/main.cpp) on an emulated ESP32-C5 in the browser. The page shows the XIAO ESP32-C5 board, the web portal in a browser window and the serial console. The web server in the firmware serves the portal. The visitor installs nothing.

`www/demo.css` gives the page the look of the [web portal](../docs/DESIGN.md).

The device has no password, so the visitor can change the settings and upload a firmware file without login.

## Build and run

You need PlatformIO, Python 3 and curl.

```
./build.sh
python3 -m http.server -d dist
```

Open <http://localhost:8000>. The folder `dist` is a static site. The browser window needs a service worker, so use HTTPS or localhost.

## How it works

| File                           | Purpose                                                                  |
| ------------------------------ | ------------------------------------------------------------------------ |
| `build.sh`                     | Builds the firmware, downloads the emulator and puts the site in `dist`  |
| `nvs.csv`                      | Settings in the firmware image: hostname, WiFi network, time             |
| `www/main.js`                  | Connects the page and the emulator                                       |
| `www/emulator-worker.js`       | Runs the emulator in a web worker                                        |
| `www/settings-store.js`        | Keeps the settings in the browser                                        |
| `www/xiao.js`                  | Draws the board on a canvas                                              |
| `www/web-ui/browser-window.js` | Shows the browser window and opens the portal in a frame                 |
| `www/web-ui/sw.js`             | Service worker: catches the web requests of the frame                    |
| `www/web-ui/web-bridge.js`     | Carries the requests over TCP to the web server in the firmware          |
| `www/web-ui/time-server.js`    | Answers the DNS and NTP requests of the firmware with the browser's time |

The emulator is [esp-emu](https://github.com/espressif/esp-emulator) by Espressif (Apache-2.0). PlatformIO downloads the DevicePortal library from GitHub, so the demo does not use local changes in `src`.

The PlatformIO environment `demo` defines `BROWSER_DEMO`. The firmware then connects to the WiFi network from its settings and has idle time in the main loop. The rest is the same as in the example project.

The WiFi network and the time server are simulated. The emulated network has no internet access. The emulator joins only the network in `nvs.csv`, so the portal is not reachable after a restart with another first network. The button "Reset the demo" repairs that.

The browser keeps the settings partition (NVS) of the firmware in `localStorage`, so settings survive a page reload. The button "Reset the demo" restores the settings from `nvs.csv`.

A firmware upload works as on a real device: the portal refuses a file that is not ESP32 firmware, and restarts the device after a good upload. The page does not keep the new firmware: a page reload starts the firmware of the demo again.

At each start, the console shows `NOT_FOUND` messages. They come from the Arduino `Preferences` library, which logs each setting that has no stored value. The message about PSRAM comes from the ESP32-C5 start code. Both have no effect on the demo. The drawing of the board is simplified, and the firmware does not use its LED.
