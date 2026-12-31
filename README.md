# DevicePortal

![](deviceportal-showing-glowprinter.png)

DevicePortal gives your ESP32 or ESP8266 a web portal to read its state, change its settings and update its firmware. It contains:

- A baked-in UI.
- A REST API.
- A state stream over Server-Sent Events (SSE).
- A session cookie.
- Streamed over-the-air (OTA) firmware upload.
- A configuration access point (AP) that starts on demand.

## Install

Add the repository to `lib_deps` in [`platformio.ini`](example-project/platformio.ini):

```ini
lib_deps =
    https://github.com/atoomnetmarc/DevicePortal.git
```

## Usage

See [`example-project/src/main.cpp`](example-project/src/main.cpp) for the places where your app connects to DevicePortal. If your app accepts the default UI, it needs no `webui/` directory.

## Demo

Try DevicePortal in your browser: <https://atoomnetmarc.github.io/DevicePortal/>

The [browser demo](demo/README.md) runs the example project on an emulated ESP32-C5 and shows its web portal.

## Test

Run `make test` for the host tests. [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) describes the scope and the contracts.

## License

[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
