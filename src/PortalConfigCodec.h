/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#pragma once

#include <ConfigStore.h>

#include <cstddef>

namespace portal {

    /* Serialize stored WiFi networks. Passwords are write-only, so each network carries only hasPass. */
    void wifiNetworksToJson(const config::ConfigStore &store, char *out, size_t outSize);

    /* Serialize a time configuration. */
    void timeConfigToJson(const config::TimeConfig &time, char *out, size_t outSize);

    /*
     * Parse {"networks":[{"ssid":"...","pass":"..."},...]} into slots. A network without a pass key
     * keeps the password of the stored network with the same SSID; "pass":"" clears it.
     */
    bool parseWifiNetworks(const char *body, config::WifiNetwork *networks, size_t maxCount, size_t *outCount,
                           const config::ConfigStore *stored = nullptr);

    /* Parse {"timezone":"...","servers":[...]} into a time configuration. */
    bool parseTimeConfig(const char *body, config::TimeConfig &time);
}
