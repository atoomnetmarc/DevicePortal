/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace portal {

    constexpr size_t PORTAL_TEXT_LEN = 64;

    /* Room for four IPv6 addresses, one on each line. */
    constexpr size_t PORTAL_IP6_LEN = 4 * 40;

    /* Write a JSON string literal, including quotes, into out. */
    bool escapeJson(const char *value, char *out, size_t outSize);

    /* Copy text into a fixed status field. */
    void setStatusText(char *field, size_t fieldSize, const char *value);

    /* Values shared by /api/status and the state stream. */
    struct PortalStatus {
        char hostname[PORTAL_TEXT_LEN] = {};
        char version[PORTAL_TEXT_LEN] = {};
        uint32_t uptimeSec = 0;
        char localTime[PORTAL_TEXT_LEN] = {};
        uint32_t freeHeap = 0;
        uint32_t minFreeHeap = 0;
        char ip[PORTAL_TEXT_LEN] = {};
        char ip6[PORTAL_IP6_LEN] = {};
        char apIp[PORTAL_TEXT_LEN] = {};
        char mac[PORTAL_TEXT_LEN] = {};
        int stations = 0;
        bool apActive = false;
        char apSsid[PORTAL_TEXT_LEN] = {};
        bool passwordConfigured = false;
        bool otaRunning = false;
        uint8_t otaProgress = 0;
        char wifiState[PORTAL_TEXT_LEN] = {};
        bool connected = false;
        char ssid[PORTAL_TEXT_LEN] = {};
        int rssi = 0;
        int channel = 0;
    };

    /* Build the status JSON served by /api/status. */
    bool buildStatusJson(const PortalStatus &status, char *out, size_t outSize);

    /* Build a JSON object with only fields that differ from previous. */
    bool buildStatusPatch(const PortalStatus &current, const PortalStatus &previous,
                          const char *appJson, const char *previousAppJson,
                          char *out, size_t outSize);
}
