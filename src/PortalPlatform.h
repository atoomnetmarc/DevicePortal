/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#if defined(ESP8266)
#include <ESP8266WiFi.h>
#include <Updater.h>
#include <osapi.h>
#else
#include <WiFi.h>
#include <Update.h>
#include <esp_mac.h>
#include <esp_netif.h>
#endif

namespace portal {
    namespace platform {

        /* Read the SoftAP MAC address. */
        inline void macAddress(uint8_t mac[6]) {
#if defined(ESP8266)
            WiFi.softAPmacAddress(mac);
#else
            esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
#endif
        }

        inline uint32_t random32() {
#if defined(ESP8266)
            return static_cast<uint32_t>(os_random());
#else
            return esp_random();
#endif
        }

        inline uint32_t minFreeHeap() {
#if defined(ESP8266)
            return ESP.getFreeHeap();
#else
            return ESP.getMinFreeHeap();
#endif
        }

        /* Write the station IPv6 addresses into out, one address on each line. */
        inline void stationIpv6(char *out, size_t outSize) {
            out[0] = '\0';
#if CONFIG_LWIP_IPV6
            esp_ip6_addr_t addrs[CONFIG_LWIP_IPV6_NUM_ADDRESSES];
            esp_netif_t *netif = WiFi.STA.netif();
            const int count = netif != nullptr ? esp_netif_get_all_ip6(netif, addrs) : 0;
            for (int i = 0; i < count; ++i) {
                String text = IPAddress(IPv6, reinterpret_cast<const uint8_t *>(addrs[i].addr)).toString();
                size_t used = strlen(out);
                if (used + text.length() + 1 >= outSize) {
                    break;
                }
                snprintf(out + used, outSize - used, "%s%s", used > 0 ? "\n" : "", text.c_str());
            }
#endif
        }

        inline WiFiMode_t apWifiMode() {
            return WIFI_AP_STA;
        }

        /* Start an OTA update that is written from the network context. */
        inline bool beginOta(size_t total) {
#if defined(ESP8266)
            // Without this, the updater calls yield(), which causes a crash in the network context.
            Update.runAsync(true);
#endif
            return Update.begin(total, U_FLASH);
        }

        inline void abortOta() {
#if defined(ESP8266)
            Update.end(false);
#else
            Update.abort();
#endif
        }

        inline void restart() {
            ESP.restart();
        }

        inline AsyncWebServerResponse *beginBinaryResponse(AsyncWebServerRequest *request, int code,
                                                           const String &type, const uint8_t *data, size_t len) {
#if defined(ESP8266)
            return request->beginResponse_P(code, type, data, len);
#else
            return request->beginResponse(code, type, data, len);
#endif
        }
    }
}
