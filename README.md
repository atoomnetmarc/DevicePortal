# DevicePortal

![](deviceportal-showing-glowprinter.png)

ESP32 and ESP8266 web portal stack: baked-in UI, REST API, SSE state stream, session cookie, streamed OTA upload and an on-demand config AP.

## Install

Add the repository to `lib_deps` in [`platformio.ini`](example-project/platformio.ini:10):

```ini
lib_deps =
    https://github.com/atoomnetmarc/DevicePortal.git
```

## Usage

See [`example-project/src/main.cpp`](example-project/src/main.cpp) for the seams. An app that accepts the defaults needs no `webui/` directory.

## Test

Run `make test` for the host tests. Scope and contracts live in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## License

[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
