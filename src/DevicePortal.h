/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <ESPAsyncWebServer.h>

#include "PortalPlatform.h"

#include <ConfigStore.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

#include "PortalJson.h"
#include "WebOta.h"
#include "WebSession.h"

namespace portal {

    struct PortalConfig {
        const char *cookieName = "device_session";
        const char *apPrefix = "device-";
        const char *apPassword = nullptr;
        uint16_t port = 80;
        uint32_t rebootDelayMs = 2000;
        /* Room for the JSON members of one StatusProvider or DeviceInfoProvider call. */
        size_t appJsonSize = 512;
        /* A null pointer selects the UI baked into DevicePortal. */
        const uint8_t *html = nullptr;
        size_t htmlLen = 0;
        const uint8_t *css = nullptr;
        size_t cssLen = 0;
        const uint8_t *js = nullptr;
        size_t jsLen = 0;
        const uint8_t *appCss = nullptr;
        size_t appCssLen = 0;
        const uint8_t *appJs = nullptr;
        size_t appJsLen = 0;
    };

    using StatusProvider = std::function<void(char *out, size_t outSize)>;
    using DeviceInfoProvider = std::function<void(char *out, size_t outSize)>;
    using ExtraRouteRegistrar = std::function<void(AsyncWebServer &server)>;
    using ApStateCallback = std::function<void(bool active)>;
    using CredentialsCallback = std::function<void()>;

    /*
     * Always-on web server with an on-demand config AP. Serves the baked-in
     * gzipped UI, the shared REST routes and Server-Sent Events. App-specific
     * status fields, device info and routes enter through registrar seams.
     */
    class DevicePortal {
    public:
        DevicePortal(config::ConfigStore &store, const PortalConfig &cfg);
        ~DevicePortal();

        DevicePortal(const DevicePortal &) = delete;
        DevicePortal &operator=(const DevicePortal &) = delete;

        /* Register routes and start the server. */
        bool begin();

        /* Service OTA reboot, captive DNS and state patches. */
        void loop();

        /* Stop the server and the config AP. */
        void end();

        /* Return true while the server is running. */
        bool isRunning() const;

        /* Return true while the config AP is active. */
        bool isApActive() const;

        /* Return the generated config AP name. */
        const char *apName() const;

        /* Return true when a request may change settings. */
        bool isUnlocked(AsyncWebServerRequest *request) const;

        /* Start the config AP with a generated name. */
        bool startConfigAp();

        /* Stop the config AP and its captive DNS server. */
        void stopConfigAp();

        /* Return the number of connected SSE clients. */
        size_t sseClients() const;

        /* Return true while an OTA upload is in progress. */
        bool uploadRunning() const;

        /* Return the OTA upload progress in percent. */
        uint8_t uploadProgress() const;

        /* Return the last OTA error code. */
        int uploadError() const;

        /* Set the callback that appends app-specific status fields. */
        void setStatusProvider(StatusProvider provider);

        /* Set the callback that appends app-specific fields to /api/device. */
        void setDeviceInfoProvider(DeviceInfoProvider provider);

        /* Set the callback that registers app-specific routes. */
        void setExtraRouteRegistrar(ExtraRouteRegistrar registrar);

        /* Set the password verifier used by the login route. */
        void setPasswordVerifier(PasswordVerifier verifier);

        /* Set the password writer used by the regenerate route. */
        void setPasswordWriter(PasswordWriter writer);

        /* Set the callback notified when the config AP starts or stops. */
        void setApStateCallback(ApStateCallback callback);

        /* Set the callback notified after WiFi credentials are saved. */
        void setCredentialsChangedCallback(CredentialsCallback callback);

    private:
        void registerRoutes();
        void captureStatus(PortalStatus &status) const;
        void buildAppStatus(char *out, size_t outSize) const;
        void sendStatus(AsyncWebServerRequest *request) const;
        void sendDeviceInfo(AsyncWebServerRequest *request) const;
        void applyTimeConfig() const;
        void serveGzip(AsyncWebServerRequest *request, const uint8_t *data, size_t len, const char *type);

        config::ConfigStore &_store;
        PortalConfig _cfg;
        AsyncWebServer _server;
        std::unique_ptr<AsyncEventSource> _events;
        std::unique_ptr<DNSServer> _dns;
        WebSession _session;
        WebOta _ota;
        StatusProvider _statusProvider;
        DeviceInfoProvider _deviceInfoProvider;
        ExtraRouteRegistrar _extraRoutes;
        ApStateCallback _apStateCallback;
        CredentialsCallback _credentialsCallback;
        char _apName[32];
        PortalStatus _status;
        PortalStatus _lastStatus;
        std::unique_ptr<char[]> _appStatus;
        std::unique_ptr<char[]> _lastAppStatus;
        std::unique_ptr<char[]> _patchJson;
        bool _running;
        bool _apActive;
        uint32_t _lastBroadcastMs;
    };
}
