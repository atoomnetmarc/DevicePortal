/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include "WebOta.h"

#include "PortalPlatform.h"

namespace portal {
    WebOta::WebOta(uint32_t rebootDelayMs)
        : _runningFlag(false), _progressValue(0), _errorValue(0), _rebootAtMs(0), _rebootDelayMs(rebootDelayMs) {
    }

    uint8_t WebOta::progress() const {
        return _progressValue;
    }

    bool WebOta::running() const {
        return _runningFlag;
    }

    int WebOta::error() const {
        return _errorValue;
    }

    bool WebOta::begin(size_t total) {
        if (!Update.begin(total, U_FLASH)) {
            _errorValue = Update.getError();
            _runningFlag = false;
            return false;
        }

        _runningFlag = true;
        _progressValue = 0;
        _errorValue = 0;
        _rebootAtMs = 0;
        return true;
    }

    void WebOta::write(uint8_t *data, size_t len, size_t index, size_t total) {
        if (!_runningFlag) {
            return;
        }

        if (index == 0 && (len == 0 || data[0] != 0xE9)) {
            _errorValue = -1;
            _runningFlag = false;
            platform::abortOta();
            return;
        }

        if (Update.write(data, len) != len) {
            _errorValue = Update.getError();
            _runningFlag = false;
            platform::abortOta();
            return;
        }

        if (total > 0) {
            _progressValue = static_cast<uint8_t>((index + len) * 100U / total);
        }
    }

    bool WebOta::finish() {
        if (!_runningFlag || Update.hasError()) {
            _errorValue = Update.getError();
            platform::abortOta();
            _runningFlag = false;
            return false;
        }

        if (!Update.end(true)) {
            _errorValue = Update.getError();
            _runningFlag = false;
            return false;
        }

        _runningFlag = false;
        _progressValue = 100;
        _rebootAtMs = millis() + _rebootDelayMs;
        return true;
    }

    void WebOta::loop() {
        if (_rebootAtMs != 0 && millis() >= _rebootAtMs) {
            platform::restart();
        }
    }

    void WebOta::scheduleReboot() {
        _rebootAtMs = millis() + _rebootDelayMs;
    }
}
