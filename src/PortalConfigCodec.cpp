/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include "PortalConfigCodec.h"

#include "PortalJson.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace portal {
    namespace {
        bool appendFormat(char *&cursor, size_t &left, const char *format, ...) {
            va_list args;
            va_start(args, format);
            int written = std::vsnprintf(cursor, left, format, args);
            va_end(args);
            if (written < 0 || static_cast<size_t>(written) >= left) {
                return false;
            }
            cursor += written;
            left -= static_cast<size_t>(written);
            return true;
        }

        bool appendEscaped(const char *value, char *&cursor, size_t &left) {
            char escaped[512];
            if (!escapeJson(value != nullptr ? value : "", escaped, sizeof(escaped))) {
                return false;
            }
            size_t len = std::strlen(escaped);
            if (len >= left) {
                return false;
            }
            std::memcpy(cursor, escaped, len);
            cursor += len;
            left -= len;
            return true;
        }

        bool readQuoted(const char *&p, char *out, size_t outSize) {
            if (*p != '"') {
                return false;
            }
            ++p;
            size_t i = 0;
            while (*p != '\0' && *p != '"') {
                char c = *p++;
                if (c == '\\' && *p != '\0') {
                    switch (*p++) {
                        case '"':
                            c = '"';
                            break;
                        case '\\':
                            c = '\\';
                            break;
                        case '/':
                            c = '/';
                            break;
                        case 'b':
                            c = '\b';
                            break;
                        case 'f':
                            c = '\f';
                            break;
                        case 'n':
                            c = '\n';
                            break;
                        case 'r':
                            c = '\r';
                            break;
                        case 't':
                            c = '\t';
                            break;
                        default:
                            return false;
                    }
                }
                if (i + 1 < outSize) {
                    out[i++] = c;
                }
            }
            if (*p != '"') {
                return false;
            }
            ++p;
            out[i] = '\0';
            return true;
        }

        const char *skipWs(const char *p) {
            while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t' || *p == ',') {
                ++p;
            }
            return p;
        }
    }

    void wifiNetworksToJson(const config::ConfigStore &store, char *out, size_t outSize) {
        char *cursor = out;
        size_t left = outSize;
        if (!appendFormat(cursor, left, "{\"networks\":[")) {
            return;
        }

        bool first = true;
        for (size_t i = 0; i < store.wifiNetworkCount(); ++i) {
            const config::WifiNetwork &net = store.wifiNetwork(i);
            if (net.ssid[0] == '\0') {
                continue;
            }
            if (!appendFormat(cursor, left, "%s{\"ssid\":", first ? "" : ",") ||
                !appendEscaped(net.ssid, cursor, left) ||
                !appendFormat(cursor, left, ",\"hasPass\":%s}", net.pass[0] != '\0' ? "true" : "false")) {
                return;
            }
            first = false;
        }
        appendFormat(cursor, left, "]}");
    }

    void timeConfigToJson(const config::TimeConfig &time, char *out, size_t outSize) {
        char *cursor = out;
        size_t left = outSize;
        if (!appendFormat(cursor, left, "{\"timezone\":") ||
            !appendEscaped(time.timezone, cursor, left) ||
            !appendFormat(cursor, left, ",\"servers\":[")) {
            return;
        }

        bool first = true;
        for (size_t i = 0; i < config::CFG_MAX_NTP_SERVERS; ++i) {
            if (time.ntpServer[i][0] == '\0') {
                continue;
            }
            if (!appendFormat(cursor, left, "%s", first ? "" : ",") ||
                !appendEscaped(time.ntpServer[i], cursor, left)) {
                return;
            }
            first = false;
        }
        appendFormat(cursor, left, "]}");
    }

    bool parseWifiNetworks(const char *body, config::WifiNetwork *networks, size_t maxCount, size_t *outCount,
                           const config::ConfigStore *stored) {
        if (body == nullptr || networks == nullptr || outCount == nullptr) {
            return false;
        }
        const char *p = std::strchr(body, '[');
        if (p == nullptr) {
            return false;
        }
        ++p;

        size_t count = 0;
        while (*p != '\0' && count < maxCount) {
            p = skipWs(p);
            if (*p == ']' || *p == '\0') {
                break;
            }
            if (*p != '{') {
                return false;
            }
            ++p;

            config::WifiNetwork &net = networks[count];
            std::memset(&net, 0, sizeof(net));
            bool gotSsid = false;
            bool gotPass = false;
            while (*p != '\0' && *p != '}') {
                p = skipWs(p);
                char key[config::CFG_MAX_SSID_LEN];
                if (!readQuoted(p, key, sizeof(key))) {
                    return false;
                }
                p = skipWs(p);
                if (*p != ':') {
                    return false;
                }
                p = skipWs(p + 1);
                char value[config::CFG_MAX_PASS_LEN * 6];
                if (!readQuoted(p, value, sizeof(value))) {
                    return false;
                }
                if (std::strcmp(key, "ssid") == 0) {
                    std::strncpy(net.ssid, value, config::CFG_MAX_SSID_LEN - 1);
                    gotSsid = net.ssid[0] != '\0';
                } else if (std::strcmp(key, "pass") == 0) {
                    std::strncpy(net.pass, value, config::CFG_MAX_PASS_LEN - 1);
                    gotPass = true;
                }
            }
            if (*p == '}') {
                ++p;
            }
            for (size_t i = 0; !gotPass && stored != nullptr && i < stored->wifiNetworkCount(); ++i) {
                if (std::strcmp(stored->wifiNetwork(i).ssid, net.ssid) == 0) {
                    std::memcpy(net.pass, stored->wifiNetwork(i).pass, sizeof(net.pass));
                    gotPass = true;
                }
            }
            if (gotSsid) {
                ++count;
            }
        }
        *outCount = count;
        return true;
    }

    bool parseTimeConfig(const char *body, config::TimeConfig &time) {
        if (body == nullptr) {
            return false;
        }
        const char *p = std::strstr(body, "\"timezone\"");
        if (p != nullptr) {
            p = std::strchr(p, ':');
            if (p != nullptr) {
                p = skipWs(p + 1);
                char tz[config::CFG_MAX_TZ_LEN * 6];
                if (readQuoted(p, tz, sizeof(tz))) {
                    std::strncpy(time.timezone, tz, config::CFG_MAX_TZ_LEN - 1);
                }
            }
        }

        std::memset(time.ntpServer, 0, sizeof(time.ntpServer));
        p = std::strchr(body, '[');
        if (p == nullptr) {
            return true;
        }
        ++p;
        size_t count = 0;
        while (*p != '\0' && count < config::CFG_MAX_NTP_SERVERS) {
            p = skipWs(p);
            if (*p == ']' || *p == '\0') {
                break;
            }
            char server[config::CFG_MAX_TZ_LEN * 6];
            if (!readQuoted(p, server, sizeof(server))) {
                return false;
            }
            if (server[0] != '\0') {
                std::strncpy(time.ntpServer[count], server, config::CFG_MAX_TZ_LEN - 1);
                ++count;
            }
        }
        return true;
    }
}
