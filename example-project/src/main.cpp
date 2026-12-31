/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include <Arduino.h>
#include <Preferences.h>

#include <cstdio>
#include <cstring>

#include "ConfigStore.h"
#include "ConfigStoreCli.h"
#include "DevicePortal.h"
#include "SerialCli.h"
#include "WebContent.h"

namespace {
    /* Adapt ESP32 Preferences to the ConfigStore storage seam. */
    class PreferencesStorage : public config::Storage {
    public:
        bool begin() {
            return _prefs.begin("example", false);
        }

        bool getString(const char *key, char *out, size_t outSize) override {
            String value = _prefs.getString(key, "");
            if (value.length() == 0) {
                return false;
            }

            size_t len = value.length();
            if (len >= outSize) {
                len = outSize - 1;
            }
            std::memcpy(out, value.c_str(), len);
            out[len] = '\0';
            return true;
        }

        bool putString(const char *key, const char *value) override {
            return _prefs.putString(key, value) > 0;
        }

        bool remove(const char *key) override {
            return _prefs.remove(key) > 0;
        }

        bool clear() override {
            return _prefs.clear();
        }

    private:
        Preferences _prefs;
    };

    PreferencesStorage storage;
    config::ConfigStore store(storage);
    cli::SerialCli serialCli([](const char *data, size_t len) {
        Serial.write(reinterpret_cast<const uint8_t *>(data), len);
    },
                             "DevicePortal Example");

    portal::PortalConfig portalConfig() {
        portal::PortalConfig cfg;
        cfg.cookieName = "example_session";
        cfg.apPrefix = "example-";
        cfg.html = WEBUI_HTML;
        cfg.htmlLen = WEBUI_HTML_LEN;
        cfg.css = WEBUI_CSS;
        cfg.cssLen = WEBUI_CSS_LEN;
        cfg.js = WEBUI_JS;
        cfg.jsLen = WEBUI_JS_LEN;
        cfg.appCss = WEBUI_APP_CSS;
        cfg.appCssLen = WEBUI_APP_CSS_LEN;
        cfg.appJs = WEBUI_APP_JS;
        cfg.appJsLen = WEBUI_APP_JS_LEN;
        return cfg;
    }

    portal::DevicePortal devicePortal(store, portalConfig());
}

void setup() {
    Serial.begin(115200);
    storage.begin();
    store.begin();

    devicePortal.setStatusProvider([](char *out, size_t outSize) {
        snprintf(out, outSize, "\"appUptime\":%lu", millis());
    });
    devicePortal.setPasswordVerifier([](const char *password, const char *hash) {
        return strcmp(password, hash) == 0;
    });
    devicePortal.setPasswordWriter([](const char *password) {
        return store.setPasswordHash(password);
    });
#ifdef BROWSER_DEMO
    WiFi.begin(store.wifiNetwork(0).ssid, store.wifiNetwork(0).pass);
#endif
    devicePortal.begin();

    config::registerConfigCommands(serialCli, store);
    serialCli.write("DevicePortal ready. Try 'help'.\r\n");
}

void loop() {
    devicePortal.loop();
    while (Serial.available()) {
        serialCli.feed(static_cast<char>(Serial.read()));
    }
#ifdef BROWSER_DEMO
    delay(1); // Idle time costs the emulator nothing
#endif
}
