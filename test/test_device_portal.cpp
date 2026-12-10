/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include "PortalConfigCodec.h"
#include "PortalJson.h"

#include <cassert>
#include <cstring>
#include <map>
#include <string>

namespace {
    class MemoryStorage : public config::Storage {
    public:
        bool getString(const char *key, char *out, size_t outSize) override {
            auto it = _values.find(key);
            if (it == _values.end()) {
                return false;
            }
            size_t len = it->second.size();
            if (len >= outSize) {
                len = outSize - 1;
            }
            std::memcpy(out, it->second.c_str(), len);
            out[len] = '\0';
            return true;
        }

        bool putString(const char *key, const char *value) override {
            _values[key] = value;
            return true;
        }

        bool remove(const char *key) override {
            return _values.erase(key) > 0;
        }

        bool clear() override {
            _values.clear();
            return true;
        }

    private:
        std::map<std::string, std::string> _values;
    };

    void testEscapeJson() {
        char out[128];
        assert(portal::escapeJson("a\"b\\c\nd\te", out, sizeof(out)));
        assert(std::strcmp(out, "\"a\\\"b\\\\c\\nd\\te\"") == 0);
    }

    void testControlCharacter() {
        char out[128];
        assert(portal::escapeJson("\x01", out, sizeof(out)));
        assert(std::strcmp(out, "\"\\u0001\"") == 0);
    }

    void testEscapeTruncation() {
        char out[8];
        assert(!portal::escapeJson("0123456789", out, sizeof(out)));
    }

    void testStatusJson() {
        portal::PortalStatus status;
        portal::setStatusText(status.hostname, sizeof(status.hostname), "device-1");
        portal::setStatusText(status.version, sizeof(status.version), "1.2.3");
        status.uptimeSec = 42;
        portal::setStatusText(status.localTime, sizeof(status.localTime), "2026-12-10 19:44:03");
        status.freeHeap = 1000;
        status.minFreeHeap = 900;
        portal::setStatusText(status.ip, sizeof(status.ip), "192.168.1.2");
        portal::setStatusText(status.apIp, sizeof(status.apIp), "192.168.4.1");
        portal::setStatusText(status.mac, sizeof(status.mac), "AA:BB:CC:DD:EE:FF");
        status.stations = 2;
        status.apActive = true;
        status.passwordConfigured = true;
        status.otaRunning = true;
        status.otaProgress = 42;
        portal::setStatusText(status.wifiState, sizeof(status.wifiState), "connected");
        status.connected = true;
        portal::setStatusText(status.ssid, sizeof(status.ssid), "home");
        status.rssi = -55;
        status.channel = 6;

        char out[1024];
        assert(portal::buildStatusJson(status, out, sizeof(out)));
        assert(std::strstr(out, "\"hostname\":\"device-1\"") != nullptr);
        assert(std::strstr(out, "\"version\":\"1.2.3\"") != nullptr);
        assert(std::strstr(out, "\"uptime\":42") != nullptr);
        assert(std::strstr(out, "\"localTime\":\"2026-12-10 19:44:03\"") != nullptr);
        assert(std::strstr(out, "\"apActive\":true") != nullptr);
        assert(std::strstr(out, "\"otaProgress\":42") != nullptr);
        assert(std::strstr(out, "\"rssi\":-55") != nullptr);
        assert(std::strstr(out, "\"portal\":true") != nullptr);
    }

    void testStatusJsonEscaping() {
        portal::PortalStatus status;
        portal::setStatusText(status.hostname, sizeof(status.hostname), "a\"b");
        char out[1024];
        assert(portal::buildStatusJson(status, out, sizeof(out)));
        assert(std::strstr(out, "\"hostname\":\"a\\\"b\"") != nullptr);
    }

    void testStatusPatch() {
        portal::PortalStatus previous;
        portal::PortalStatus current;
        portal::setStatusText(previous.hostname, sizeof(previous.hostname), "device-1");
        portal::setStatusText(current.hostname, sizeof(current.hostname), "device-1");
        current.uptimeSec = 43;

        char out[1024];
        assert(portal::buildStatusPatch(current, previous, "", "", out, sizeof(out)));
        assert(std::strcmp(out, "{\"uptime\":43}") == 0);

        assert(portal::buildStatusPatch(current, current, "", "", out, sizeof(out)));
        assert(std::strcmp(out, "{}") == 0);

        assert(portal::buildStatusPatch(current, current, "\"printer\":{\"pos\":7}", "", out, sizeof(out)));
        assert(std::strcmp(out, "{\"printer\":{\"pos\":7}}") == 0);

        assert(portal::buildStatusPatch(current, current, "\"printer\":{\"pos\":7}",
                                        "\"printer\":{\"pos\":7}", out, sizeof(out)));
        assert(std::strcmp(out, "{}") == 0);
    }

    void testWifiCodec() {
        MemoryStorage storage;
        config::ConfigStore store(storage);
        assert(store.begin());

        config::WifiNetwork networks[2] = {};
        std::strncpy(networks[0].ssid, "home", config::CFG_MAX_SSID_LEN - 1);
        std::strncpy(networks[0].pass, "secret", config::CFG_MAX_PASS_LEN - 1);
        assert(store.setWifiNetworks(networks, 1));

        char json[1024];
        portal::wifiNetworksToJson(store, json, sizeof(json));
        assert(std::strstr(json, "\"ssid\":\"home\"") != nullptr);
        assert(std::strstr(json, "\"hasPass\":true") != nullptr);
        assert(std::strstr(json, "secret") == nullptr);

        config::WifiNetwork parsed[2] = {};
        size_t count = 0;
        assert(portal::parseWifiNetworks("{\"networks\":[{\"ssid\":\"a\\\"b\",\"pass\":\"p\"}]}",
                                         parsed, 2, &count));
        assert(count == 1);
        assert(std::strcmp(parsed[0].ssid, "a\"b") == 0);
        assert(std::strcmp(parsed[0].pass, "p") == 0);

        assert(portal::parseWifiNetworks("{\"networks\":[{\"ssid\":\"home\"},{\"ssid\":\"guest\"}]}",
                                         parsed, 2, &count, &store));
        assert(count == 2);
        assert(std::strcmp(parsed[0].pass, "secret") == 0);
        assert(parsed[1].pass[0] == '\0');

        assert(portal::parseWifiNetworks("{\"networks\":[{\"ssid\":\"home\",\"pass\":\"\"}]}",
                                         parsed, 2, &count, &store));
        assert(count == 1);
        assert(parsed[0].pass[0] == '\0');
    }

    void testTimeCodec() {
        config::TimeConfig time = {};
        std::strncpy(time.timezone, "CET-1", config::CFG_MAX_TZ_LEN - 1);
        std::strncpy(time.ntpServer[0], "pool.ntp.org", config::CFG_MAX_TZ_LEN - 1);

        char json[512];
        portal::timeConfigToJson(time, json, sizeof(json));
        assert(std::strstr(json, "\"timezone\":\"CET-1\"") != nullptr);
        assert(std::strstr(json, "\"pool.ntp.org\"") != nullptr);

        config::TimeConfig parsed = {};
        assert(portal::parseTimeConfig("{\"timezone\":\"UTC0\",\"servers\":[\"time.example\"]}", parsed));
        assert(std::strcmp(parsed.timezone, "UTC0") == 0);
        assert(std::strcmp(parsed.ntpServer[0], "time.example") == 0);
    }
}

int main() {
    testEscapeJson();
    testControlCharacter();
    testEscapeTruncation();
    testStatusJson();
    testStatusJsonEscaping();
    testStatusPatch();
    testWifiCodec();
    testTimeCodec();
    return 0;
}
