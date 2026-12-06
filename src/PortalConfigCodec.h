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

    /* Serialize stored WiFi networks. Passwords stay empty unless includePass is true. */
    void wifiNetworksToJson(const config::ConfigStore &store, bool includePass, char *out, size_t outSize);

    /* Serialize a time configuration. */
    void timeConfigToJson(const config::TimeConfig &time, char *out, size_t outSize);

    /* Parse {"networks":[{"ssid":"...","pass":"..."},...]} into slots. */
    bool parseWifiNetworks(const char *body, config::WifiNetwork *networks, size_t maxCount, size_t *outCount);

    /* Parse {"timezone":"...","servers":[...]} into a time configuration. */
    bool parseTimeConfig(const char *body, config::TimeConfig &time);
}
