/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#pragma once

#include <Arduino.h>

#include <cstddef>
#include <cstdint>

namespace portal {

    /* Streams an uploaded firmware image into the OTA partition. */
    class WebOta {
    public:
        explicit WebOta(uint32_t rebootDelayMs = 2000);

        /* Start an update for the given image size. */
        bool begin(size_t total);

        /* Write one chunk of the image. */
        void write(uint8_t *data, size_t len, size_t index, size_t total);

        /* Finalize the image and schedule the reboot. */
        bool finish();

        /* Reboot when the scheduled time has passed. */
        void loop();

        /* Schedule a reboot after the configured delay. */
        void scheduleReboot();

        /* Return upload progress in percent. */
        uint8_t progress() const;

        /* Return true while an upload is in progress. */
        bool running() const;

        /* Return the last Update error code, or -1 for a bad image header. */
        int error() const;

    private:
        bool _runningFlag;
        uint8_t _progressValue;
        int _errorValue;
        uint32_t _rebootAtMs;
        uint32_t _rebootDelayMs;
    };
}
