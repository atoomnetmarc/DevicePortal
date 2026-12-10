/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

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
            char escaped[256];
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

        template <typename... Args>
        bool appendChanged(bool changed, bool &first, char *&cursor, size_t &left,
                           const char *format, Args... args) {
            if (!changed) {
                return true;
            }
            if (!appendFormat(cursor, left, "%s", first ? "" : ",") ||
                !appendFormat(cursor, left, format, args...)) {
                return false;
            }
            first = false;
            return true;
        }

        bool appendChangedString(bool changed, const char *key, const char *value,
                                 bool &first, char *&cursor, size_t &left) {
            if (!changed) {
                return true;
            }
            if (!appendFormat(cursor, left, "%s\"%s\":", first ? "" : ",", key) ||
                !appendEscaped(value, cursor, left)) {
                return false;
            }
            first = false;
            return true;
        }
    }

    bool escapeJson(const char *value, char *out, size_t outSize) {
        if (value == nullptr || outSize < 3) {
            return false;
        }

        size_t pos = 0;
        out[pos++] = '"';

        for (const unsigned char *p = reinterpret_cast<const unsigned char *>(value); *p != '\0'; ++p) {
            unsigned char c = *p;
            const char *escape = nullptr;
            char buffer[7];

            switch (c) {
                case '"':
                    escape = "\\\"";
                    break;
                case '\\':
                    escape = "\\\\";
                    break;
                case '\b':
                    escape = "\\b";
                    break;
                case '\f':
                    escape = "\\f";
                    break;
                case '\n':
                    escape = "\\n";
                    break;
                case '\r':
                    escape = "\\r";
                    break;
                case '\t':
                    escape = "\\t";
                    break;
                default:
                    if (c < 0x20) {
                        std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                        escape = buffer;
                    }
                    break;
            }

            size_t len = escape != nullptr ? std::strlen(escape) : 1;
            if (pos + len + 1 >= outSize) {
                return false;
            }

            if (escape != nullptr) {
                std::memcpy(out + pos, escape, len);
                pos += len;
            } else {
                out[pos++] = static_cast<char>(c);
            }
        }

        out[pos++] = '"';
        out[pos] = '\0';
        return true;
    }

    void setStatusText(char *field, size_t fieldSize, const char *value) {
        std::snprintf(field, fieldSize, "%s", value != nullptr ? value : "");
    }

    bool buildStatusJson(const PortalStatus &status, char *out, size_t outSize) {
        char *cursor = out;
        size_t left = outSize;

        if (!appendFormat(cursor, left, "{")) {
            return false;
        }
        if (!appendFormat(cursor, left, "\"hostname\":") || !appendEscaped(status.hostname, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"version\":") || !appendEscaped(status.version, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"uptime\":%lu", static_cast<unsigned long>(status.uptimeSec))) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"localTime\":") || !appendEscaped(status.localTime, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"freeHeap\":%lu", static_cast<unsigned long>(status.freeHeap))) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"minFreeHeap\":%lu", static_cast<unsigned long>(status.minFreeHeap))) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"ip\":") || !appendEscaped(status.ip, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"ip6\":") || !appendEscaped(status.ip6, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"apIP\":") || !appendEscaped(status.apIp, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"mac\":") || !appendEscaped(status.mac, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"stations\":%d", status.stations)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"apActive\":%s", status.apActive ? "true" : "false")) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"apSsid\":") || !appendEscaped(status.apSsid, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"passwordConfigured\":%s", status.passwordConfigured ? "true" : "false")) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"otaRunning\":%s", status.otaRunning ? "true" : "false")) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"otaProgress\":%u", static_cast<unsigned>(status.otaProgress))) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"wifiState\":") || !appendEscaped(status.wifiState, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"connected\":%s", status.connected ? "true" : "false")) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"ssid\":") || !appendEscaped(status.ssid, cursor, left)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"rssi\":%d", status.rssi)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"channel\":%d", status.channel)) {
            return false;
        }
        if (!appendFormat(cursor, left, ",\"portal\":%s", status.apActive ? "true" : "false")) {
            return false;
        }
        return appendFormat(cursor, left, "}");
    }

    bool buildStatusPatch(const PortalStatus &current, const PortalStatus &previous,
                          const char *appJson, const char *previousAppJson,
                          char *out, size_t outSize) {
        char *cursor = out;
        size_t left = outSize;
        bool first = true;

        if (!appendFormat(cursor, left, "{")) {
            return false;
        }

        if (!appendChangedString(std::strcmp(current.hostname, previous.hostname) != 0,
                                 "hostname", current.hostname, first, cursor, left) ||
            !appendChangedString(std::strcmp(current.version, previous.version) != 0,
                                 "version", current.version, first, cursor, left) ||
            !appendChanged(current.uptimeSec != previous.uptimeSec, first, cursor, left,
                           "\"uptime\":%lu", static_cast<unsigned long>(current.uptimeSec)) ||
            !appendChangedString(std::strcmp(current.localTime, previous.localTime) != 0,
                                 "localTime", current.localTime, first, cursor, left) ||
            !appendChanged(current.freeHeap != previous.freeHeap, first, cursor, left,
                           "\"freeHeap\":%lu", static_cast<unsigned long>(current.freeHeap)) ||
            !appendChanged(current.minFreeHeap != previous.minFreeHeap, first, cursor, left,
                           "\"minFreeHeap\":%lu", static_cast<unsigned long>(current.minFreeHeap)) ||
            !appendChangedString(std::strcmp(current.ip, previous.ip) != 0,
                                 "ip", current.ip, first, cursor, left) ||
            !appendChangedString(std::strcmp(current.ip6, previous.ip6) != 0,
                                 "ip6", current.ip6, first, cursor, left) ||
            !appendChangedString(std::strcmp(current.apIp, previous.apIp) != 0,
                                 "apIP", current.apIp, first, cursor, left) ||
            !appendChangedString(std::strcmp(current.mac, previous.mac) != 0,
                                 "mac", current.mac, first, cursor, left) ||
            !appendChanged(current.stations != previous.stations, first, cursor, left,
                           "\"stations\":%d", current.stations) ||
            !appendChanged(current.apActive != previous.apActive, first, cursor, left,
                           "\"apActive\":%s", current.apActive ? "true" : "false") ||
            !appendChangedString(std::strcmp(current.apSsid, previous.apSsid) != 0,
                                 "apSsid", current.apSsid, first, cursor, left) ||
            !appendChanged(current.passwordConfigured != previous.passwordConfigured,
                           first, cursor, left, "\"passwordConfigured\":%s",
                           current.passwordConfigured ? "true" : "false") ||
            !appendChanged(current.otaRunning != previous.otaRunning, first, cursor, left,
                           "\"otaRunning\":%s", current.otaRunning ? "true" : "false") ||
            !appendChanged(current.otaProgress != previous.otaProgress, first, cursor, left,
                           "\"otaProgress\":%u", static_cast<unsigned>(current.otaProgress)) ||
            !appendChangedString(std::strcmp(current.wifiState, previous.wifiState) != 0,
                                 "wifiState", current.wifiState, first, cursor, left) ||
            !appendChanged(current.connected != previous.connected, first, cursor, left,
                           "\"connected\":%s", current.connected ? "true" : "false") ||
            !appendChangedString(std::strcmp(current.ssid, previous.ssid) != 0,
                                 "ssid", current.ssid, first, cursor, left) ||
            !appendChanged(current.rssi != previous.rssi, first, cursor, left,
                           "\"rssi\":%d", current.rssi) ||
            !appendChanged(current.channel != previous.channel, first, cursor, left,
                           "\"channel\":%d", current.channel) ||
            !appendChanged(current.apActive != previous.apActive, first, cursor, left,
                           "\"portal\":%s", current.apActive ? "true" : "false")) {
            return false;
        }

        if (appJson != nullptr && appJson[0] != '\0' &&
            (previousAppJson == nullptr || std::strcmp(appJson, previousAppJson) != 0)) {
            if (!appendFormat(cursor, left, "%s%s", first ? "" : ",", appJson)) {
                return false;
            }
        }

        return appendFormat(cursor, left, "}");
    }
}
