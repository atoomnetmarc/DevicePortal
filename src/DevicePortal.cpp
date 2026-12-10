/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include "DevicePortal.h"

#include "DefaultWebContent.h"
#include "PortalConfigCodec.h"
#include "PortalJson.h"
#include "PortalPlatform.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <utility>

#ifndef PRODUCT_VERSION
#define PRODUCT_VERSION "unknown"
#endif

namespace portal {
    namespace {
        constexpr size_t MAX_JSON_BODY = 4096;
        constexpr time_t TIME_VALID_AFTER = 1577836800; // 2020-01-01 00:00:00 UTC

        /* Write the local time, or an empty string while the clock is not set. */
        void formatLocalTime(char *out, size_t outSize) {
            time_t now = time(nullptr);
            struct tm local;
            if (now < TIME_VALID_AFTER || localtime_r(&now, &local) == nullptr ||
                strftime(out, outSize, "%Y-%m-%d %H:%M:%S", &local) == 0) {
                out[0] = '\0';
            }
        }

        void sendJson(AsyncWebServerRequest *request, int code, const char *json) {
            AsyncWebServerResponse *response = request->beginResponse(code, "application/json", json);
            response->addHeader("X-Content-Type-Options", "nosniff");
            request->send(response);
        }

        void sendOk(AsyncWebServerRequest *request, bool ok) {
            sendJson(request, ok ? 200 : 400, ok ? "{\"ok\":true}" : "{\"ok\":false}");
        }

        void sendLocked(AsyncWebServerRequest *request) {
            sendJson(request, 401, "{\"ok\":false,\"error\":\"locked\"}");
        }

        void collectJsonBody(AsyncWebServerRequest *request, uint8_t *data,
                             size_t len, size_t index, size_t total) {
            if (index == 0) {
                request->_tempObject = (total < MAX_JSON_BODY) ? std::calloc(total + 1, 1) : nullptr;
            }
            auto *body = static_cast<char *>(request->_tempObject);
            if (body == nullptr || index + len > total) {
                return;
            }
            std::memcpy(body + index, data, len);
        }

        const char *jsonBody(AsyncWebServerRequest *request) {
            const auto *body = static_cast<const char *>(request->_tempObject);
            return body != nullptr ? body : "";
        }

        void freeJsonBody(AsyncWebServerRequest *request) {
            std::free(request->_tempObject);
            request->_tempObject = nullptr;
        }

        bool appendExtra(char *out, size_t outSize, const char *extra) {
            size_t len = std::strlen(out);
            if (extra[0] == '\0' || len == 0 || out[len - 1] != '}' || len + 2 >= outSize) {
                return false;
            }
            out[len - 1] = '\0';
            std::snprintf(out + len - 1, outSize - (len - 1), ",%s}", extra);
            return true;
        }
    }

    DevicePortal::DevicePortal(config::ConfigStore &store, const PortalConfig &cfg)
        : _store(store), _cfg(cfg), _server(cfg.port), _events(nullptr), _dns(nullptr),
          _session(store, cfg.cookieName, nullptr, nullptr), _ota(cfg.rebootDelayMs),
          _statusProvider(nullptr), _deviceInfoProvider(nullptr), _extraRoutes(nullptr),
          _apStateCallback(nullptr), _credentialsCallback(nullptr), _apName{}, _status{}, _lastStatus{},
          _appStatus{}, _lastAppStatus{}, _stateJson{}, _patchJson{}, _deviceJson{},
          _running(false), _apActive(false), _lastBroadcastMs(0) {
        if (_cfg.html == nullptr) {
            _cfg.html = DEVICE_PORTAL_HTML;
            _cfg.htmlLen = DEVICE_PORTAL_HTML_LEN;
        }
        if (_cfg.css == nullptr) {
            _cfg.css = DEVICE_PORTAL_CSS;
            _cfg.cssLen = DEVICE_PORTAL_CSS_LEN;
        }
        if (_cfg.js == nullptr) {
            _cfg.js = DEVICE_PORTAL_JS;
            _cfg.jsLen = DEVICE_PORTAL_JS_LEN;
        }
        if (_cfg.appCss == nullptr) {
            _cfg.appCss = DEVICE_PORTAL_APP_CSS;
            _cfg.appCssLen = DEVICE_PORTAL_APP_CSS_LEN;
        }
        if (_cfg.appJs == nullptr) {
            _cfg.appJs = DEVICE_PORTAL_APP_JS;
            _cfg.appJsLen = DEVICE_PORTAL_APP_JS_LEN;
        }
    }

    DevicePortal::~DevicePortal() {
        end();
    }

    bool DevicePortal::begin() {
        if (_running) {
            return true;
        }

        applyTimeConfig();
        captureStatus(_lastStatus);
        buildAppStatus(_lastAppStatus, sizeof(_lastAppStatus));
        _events.reset(new AsyncEventSource("/api/stream"));
        _server.addHandler(_events.get());
        registerRoutes();
        _server.begin();
        _running = true;
        return true;
    }

    void DevicePortal::loop() {
        _ota.loop();

        if (_apActive && _dns != nullptr) {
            _dns->processNextRequest();
        }

        if (!_running || _events == nullptr || _events->count() == 0 ||
            millis() - _lastBroadcastMs < 1000) {
            return;
        }

        _lastBroadcastMs = millis();
        captureStatus(_status);
        buildAppStatus(_appStatus, sizeof(_appStatus));
        if (!buildStatusPatch(_status, _lastStatus, _appStatus, _lastAppStatus,
                              _patchJson, sizeof(_patchJson))) {
            return;
        }
        _lastStatus = _status;
        std::strncpy(_lastAppStatus, _appStatus, sizeof(_lastAppStatus) - 1);
        _lastAppStatus[sizeof(_lastAppStatus) - 1] = '\0';
        if (std::strcmp(_patchJson, "{}") != 0) {
            _events->send(_patchJson, "patch", millis());
        }
    }

    void DevicePortal::end() {
        if (!_running) {
            return;
        }

        stopConfigAp();
        _server.end();
        _events.reset(nullptr);
        _running = false;
    }

    bool DevicePortal::isRunning() const {
        return _running;
    }

    bool DevicePortal::isApActive() const {
        return _apActive;
    }

    const char *DevicePortal::apName() const {
        return _apName;
    }

    bool DevicePortal::isUnlocked(AsyncWebServerRequest *request) const {
        return _session.isUnlocked(request, _apActive);
    }

    bool DevicePortal::startConfigAp() {
        if (_apActive) {
            return true;
        }

        uint8_t mac[6];
        WiFi.macAddress(mac);
        std::snprintf(_apName, sizeof(_apName), "%s%02x%02x%02x", _cfg.apPrefix, mac[3], mac[4], mac[5]);

        WiFi.mode(platform::apWifiMode());
        const bool started = _cfg.apPassword != nullptr
                                 ? WiFi.softAP(_apName, _cfg.apPassword)
                                 : WiFi.softAP(_apName);
        if (!started) {
            WiFi.mode(WIFI_STA);
            return false;
        }

        _dns.reset(new DNSServer());
        _dns->start(53, "*", WiFi.softAPIP());
        _apActive = true;
        if (_apStateCallback) {
            _apStateCallback(true);
        }
        return true;
    }

    void DevicePortal::stopConfigAp() {
        if (!_apActive) {
            return;
        }

        _apActive = false;
        if (_apStateCallback) {
            _apStateCallback(false);
        }

        if (_dns != nullptr) {
            _dns->stop();
            _dns.reset(nullptr);
        }

        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        WiFi.reconnect();
    }

    size_t DevicePortal::sseClients() const {
        return _events != nullptr ? _events->count() : 0;
    }

    bool DevicePortal::uploadRunning() const {
        return _ota.running();
    }

    uint8_t DevicePortal::uploadProgress() const {
        return _ota.progress();
    }

    int DevicePortal::uploadError() const {
        return _ota.error();
    }

    void DevicePortal::setStatusProvider(StatusProvider provider) {
        _statusProvider = std::move(provider);
    }

    void DevicePortal::setDeviceInfoProvider(DeviceInfoProvider provider) {
        _deviceInfoProvider = std::move(provider);
    }

    void DevicePortal::setExtraRouteRegistrar(ExtraRouteRegistrar registrar) {
        _extraRoutes = std::move(registrar);
    }

    void DevicePortal::setPasswordVerifier(PasswordVerifier verifier) {
        _session.setVerifier(std::move(verifier));
    }

    void DevicePortal::setPasswordWriter(PasswordWriter writer) {
        _session.setPasswordWriter(std::move(writer));
    }

    void DevicePortal::setApStateCallback(ApStateCallback callback) {
        _apStateCallback = std::move(callback);
    }

    void DevicePortal::setCredentialsChangedCallback(CredentialsCallback callback) {
        _credentialsCallback = std::move(callback);
    }

    void DevicePortal::serveGzip(AsyncWebServerRequest *request, const uint8_t *data, size_t len, const char *type) {
        if (data == nullptr || len == 0) {
            request->send(404, "text/plain", "not found");
            return;
        }

        AsyncWebServerResponse *response = platform::beginBinaryResponse(request, 200, type, data, len);
        response->addHeader("Content-Encoding", "gzip");
        response->addHeader("Cache-Control", "no-cache");
        request->send(response);
    }

    void DevicePortal::applyTimeConfig() const {
        const config::TimeConfig &time = _store.timeConfig();
        setenv("TZ", time.timezone, 1);
        tzset();

        const char *servers[config::CFG_MAX_NTP_SERVERS] = {};
        size_t count = 0;
        for (size_t i = 0; i < config::CFG_MAX_NTP_SERVERS; ++i) {
            if (time.ntpServer[i][0] != '\0') {
                servers[count++] = time.ntpServer[i];
            }
        }
        configTzTime(time.timezone, servers[0], servers[1], servers[2]);
    }

    void DevicePortal::captureStatus(PortalStatus &status) const {
        String ip = WiFi.localIP().toString();
        String apIp = WiFi.softAPIP().toString();
        String ssid = WiFi.SSID();

        uint8_t mac[6];
        platform::macAddress(mac);
        char macText[18];
        std::snprintf(macText, sizeof(macText), "%02X:%02X:%02X:%02X:%02X:%02X",
                      mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

        setStatusText(status.hostname, sizeof(status.hostname), _store.hostname());
        setStatusText(status.version, sizeof(status.version), PRODUCT_VERSION);
        status.uptimeSec = millis() / 1000UL;
        formatLocalTime(status.localTime, sizeof(status.localTime));
        status.freeHeap = ESP.getFreeHeap();
        status.minFreeHeap = platform::minFreeHeap();
        setStatusText(status.ip, sizeof(status.ip), ip.c_str());
        setStatusText(status.ip6, sizeof(status.ip6), "::");
        setStatusText(status.apIp, sizeof(status.apIp), apIp.c_str());
        setStatusText(status.mac, sizeof(status.mac), macText);
        status.stations = WiFi.softAPgetStationNum();
        status.apActive = _apActive;
        setStatusText(status.apSsid, sizeof(status.apSsid), _apName);
        status.passwordConfigured = _session.passwordConfigured();
        status.otaRunning = _ota.running();
        status.otaProgress = _ota.progress();
        setStatusText(status.wifiState, sizeof(status.wifiState),
                      WiFi.isConnected() ? "connected" : "disconnected");
        status.connected = WiFi.isConnected();
        setStatusText(status.ssid, sizeof(status.ssid), ssid.c_str());
        status.rssi = WiFi.isConnected() ? WiFi.RSSI() : 0;
        status.channel = WiFi.isConnected() ? WiFi.channel() : 0;
    }

    void DevicePortal::buildAppStatus(char *out, size_t outSize) const {
        out[0] = '\0';
        if (!_statusProvider) {
            return;
        }
        _statusProvider(out, outSize);
    }

    void DevicePortal::buildStatus(char *out, size_t outSize) const {
        PortalStatus status;
        captureStatus(status);
        if (!buildStatusJson(status, out, outSize)) {
            out[0] = '\0';
            return;
        }
        char extra[512];
        buildAppStatus(extra, sizeof(extra));
        appendExtra(out, outSize, extra);
    }

    void DevicePortal::buildDeviceInfo(char *out, size_t outSize) const {
        char escaped[128];
        if (!escapeJson(_store.hostname(), escaped, sizeof(escaped))) {
            out[0] = '\0';
            return;
        }
        std::snprintf(out, outSize, "{\"hostname\":%s,\"version\":\"%s\"}", escaped, PRODUCT_VERSION);

        if (!_deviceInfoProvider) {
            return;
        }
        char extra[512];
        extra[0] = '\0';
        _deviceInfoProvider(extra, sizeof(extra));
        appendExtra(out, outSize, extra);
    }

    void DevicePortal::registerRoutes() {
        _server.onNotFound([this](AsyncWebServerRequest *request) {
            if (request->method() == HTTP_GET && _apActive) {
                request->redirect("http://" + WiFi.softAPIP().toString() + "/");
            } else {
                sendJson(request, 404, "{\"error\":\"not found\"}");
            }
        });

        _server.on("/", HTTP_GET, [this](AsyncWebServerRequest *request) {
            serveGzip(request, _cfg.html, _cfg.htmlLen, "text/html");
        });
        _server.on("/style.css", HTTP_GET, [this](AsyncWebServerRequest *request) {
            serveGzip(request, _cfg.css, _cfg.cssLen, "text/css");
        });
        _server.on("/app-extra.css", HTTP_GET, [this](AsyncWebServerRequest *request) {
            serveGzip(request, _cfg.appCss, _cfg.appCssLen, "text/css");
        });
        _server.on("/app.js", HTTP_GET, [this](AsyncWebServerRequest *request) {
            serveGzip(request, _cfg.js, _cfg.jsLen, "application/javascript");
        });
        _server.on("/app-extra.js", HTTP_GET, [this](AsyncWebServerRequest *request) {
            serveGzip(request, _cfg.appJs, _cfg.appJsLen, "application/javascript");
        });

        _server.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest *request) {
            char json[1024];
            buildStatus(json, sizeof(json));
            sendJson(request, 200, json);
        });

        _server.on("/api/session", HTTP_GET, [this](AsyncWebServerRequest *request) {
            char json[96];
            std::snprintf(json, sizeof(json), "{\"unlocked\":%s,\"passwordConfigured\":%s}",
                          _session.isUnlocked(request, _apActive) ? "true" : "false",
                          _session.passwordConfigured() ? "true" : "false");
            sendJson(request, 200, json);
        });

        _server.on("/api/login", HTTP_POST, [this](AsyncWebServerRequest *request) {
            if (!request->hasParam("password", true) ||
                !_session.login(request, request->getParam("password", true)->value().c_str())) {
                sendJson(request, 401, "{\"ok\":false,\"error\":\"wrong password\"}");
            }
        });

        _server.on("/api/logout", HTTP_POST, [this](AsyncWebServerRequest *request) {
            _session.logout(request);
        });

        _server.on("/api/regenerate", HTTP_POST, [this](AsyncWebServerRequest *request) {
            if (!_session.isUnlocked(request, _apActive)) {
                sendLocked(request);
                return;
            }
            char password[13];
            if (!_session.regenerate(request, password, sizeof(password))) {
                sendOk(request, false);
                return;
            }
            char json[64];
            std::snprintf(json, sizeof(json), "{\"ok\":true,\"password\":\"%s\"}", password);
            sendJson(request, 200, json);
        });

        _server.on("/api/hostname", HTTP_POST, [this](AsyncWebServerRequest *request) {
            if (!_session.isUnlocked(request, _apActive)) {
                sendLocked(request);
                return;
            }
            if (!request->hasParam("hostname", true)) {
                sendOk(request, false);
                return;
            }
            sendOk(request, _store.setHostname(request->getParam("hostname", true)->value().c_str()));
        });

        _server.on("/api/wifi", HTTP_GET, [this](AsyncWebServerRequest *request) {
            char json[2048];
            wifiNetworksToJson(_store, _session.isUnlocked(request, _apActive), json, sizeof(json));
            sendJson(request, 200, json);
        });

        _server.on("/api/wifi", HTTP_POST, [this](AsyncWebServerRequest *request) {
                       if (!_session.isUnlocked(request, _apActive)) {
                           freeJsonBody(request);
                           sendLocked(request);
                           return;
                       }
                       const char *body = jsonBody(request);
                       config::WifiNetwork networks[config::CFG_MAX_WIFI_NETWORKS] = {};
                       size_t count = 0;
                       bool ok = body[0] != '\0' &&
                                 parseWifiNetworks(body, networks, config::CFG_MAX_WIFI_NETWORKS, &count) &&
                                 count > 0 && _store.setWifiNetworks(networks, count);
                       freeJsonBody(request);
                       sendOk(request, ok);
                       if (ok) {
                           stopConfigAp();
                           applyTimeConfig();
                           if (_credentialsCallback) {
                               _credentialsCallback();
                           }
                       } }, nullptr, [this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                       if (_session.isUnlocked(request, _apActive)) {
                           collectJsonBody(request, data, len, index, total);
                       } });

        _server.on("/api/time", HTTP_GET, [this](AsyncWebServerRequest *request) {
            char json[512];
            timeConfigToJson(_store.timeConfig(), json, sizeof(json));
            sendJson(request, 200, json);
        });

        _server.on("/api/time", HTTP_POST, [this](AsyncWebServerRequest *request) {
                       if (!_session.isUnlocked(request, _apActive)) {
                           freeJsonBody(request);
                           sendLocked(request);
                           return;
                       }
                       const char *body = jsonBody(request);
                       config::TimeConfig time = _store.timeConfig();
                       bool ok = body[0] != '\0' && parseTimeConfig(body, time) && _store.setTimeConfig(time);
                       freeJsonBody(request);
                       sendOk(request, ok);
                       if (ok) {
                           applyTimeConfig();
                       } }, nullptr, [this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                       if (_session.isUnlocked(request, _apActive)) {
                           collectJsonBody(request, data, len, index, total);
                       } });

        _server.on("/api/device", HTTP_GET, [this](AsyncWebServerRequest *request) {
            char json[512];
            buildDeviceInfo(json, sizeof(json));
            sendJson(request, 200, json);
        });

        _server.on("/api/ota/upload", HTTP_POST, [this](AsyncWebServerRequest *request) {
                       if (!_session.isUnlocked(request, _apActive)) {
                           sendLocked(request);
                           return;
                       }
                       if (!_ota.running()) {
                           sendJson(request, 500, "{\"ok\":false,\"error\":\"upload failed\"}");
                           return;
                       }
                       if (!_ota.finish()) {
                           sendJson(request, 500, "{\"ok\":false,\"error\":\"upload failed\"}");
                           return;
                       }
                       sendJson(request, 200, "{\"ok\":true,\"reboot\":true}"); }, nullptr, [this](AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
                       if (!_session.isUnlocked(request, _apActive)) {
                           return;
                       }
                       if (index == 0 && !_ota.begin(total)) {
                           sendJson(request, 500, "{\"ok\":false,\"error\":\"upload failed\"}");
                           return;
                       }
                       _ota.write(data, len, index, total); });

        if (_extraRoutes) {
            _extraRoutes(_server);
        }
    }
}
