/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include "WebSession.h"

#include "PortalPlatform.h"

#include <cstdio>
#include <cstring>
#include <utility>

namespace portal {
    WebSession::WebSession(config::ConfigStore &store, const char *cookieName,
                           PasswordVerifier verifier, PasswordWriter writer)
        : _store(store), _cookieName(cookieName != nullptr ? cookieName : "device_session"),
          _verifier(std::move(verifier)), _writer(std::move(writer)), _token{}, _tokenValid(false) {
        if (!_verifier) {
            _verifier = [](const char *, const char *) { return false; };
        }
        if (!_writer) {
            _writer = [](const char *) { return false; };
        }
    }

    bool WebSession::cookieToken(AsyncWebServerRequest *request, char *out, size_t outSize) const {
        if (request == nullptr || outSize == 0) {
            return false;
        }
        const AsyncWebHeader *header = request->getHeader("Cookie");
        if (header == nullptr) {
            return false;
        }

        String cookies = header->value();
        size_t nameLen = std::strlen(_cookieName);
        int start = cookies.indexOf(_cookieName);
        while (start >= 0) {
            bool atStart = start == 0 || cookies[start - 1] == ';' || cookies[start - 1] == ' ';
            int after = start + static_cast<int>(nameLen);
            bool hasEquals = after < cookies.length() && cookies[after] == '=';
            if (atStart && hasEquals) {
                break;
            }
            start = cookies.indexOf(_cookieName, start + 1);
        }
        if (start < 0) {
            return false;
        }

        start += static_cast<int>(nameLen) + 1;
        int end = cookies.indexOf(';', start);
        String value = end < 0 ? cookies.substring(start) : cookies.substring(start, end);
        value.trim();
        if (value.length() == 0 || static_cast<size_t>(value.length()) >= outSize) {
            return false;
        }
        std::snprintf(out, outSize, "%s", value.c_str());
        return true;
    }

    bool WebSession::tokenMatches(const char *candidate, const char *token) {
        if (candidate == nullptr || std::strlen(candidate) != TOKEN_LEN) {
            return false;
        }
        unsigned char diff = 0;
        for (size_t i = 0; i < TOKEN_LEN; ++i) {
            diff |= static_cast<unsigned char>(candidate[i] ^ token[i]);
        }
        return diff == 0;
    }

    bool WebSession::isUnlocked(AsyncWebServerRequest *request, bool apActive) const {
        if (apActive || !passwordConfigured()) {
            return true;
        }
        if (!_tokenValid) {
            return false;
        }
        char candidate[TOKEN_LEN + 1];
        if (!cookieToken(request, candidate, sizeof(candidate))) {
            return false;
        }
        return tokenMatches(candidate, _token);
    }

    void WebSession::addCookie(AsyncWebServerResponse *response, const char *value, bool expire) const {
        String header = String(_cookieName) + "=" + value + "; Path=/; HttpOnly; SameSite=Strict";
        if (expire) {
            header += "; Max-Age=0";
        }
        response->addHeader("Set-Cookie", header);
    }

    bool WebSession::login(AsyncWebServerRequest *request, const char *password) {
        if (password == nullptr || !_verifier(password, _store.passwordHash())) {
            return false;
        }
        if (!_tokenValid) {
            rotate();
        }
        if (request != nullptr) {
            AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
            addCookie(response, _token, false);
            request->send(response);
        }
        return true;
    }

    void WebSession::logout(AsyncWebServerRequest *request) const {
        if (request == nullptr) {
            return;
        }
        AsyncWebServerResponse *response = request->beginResponse(200, "text/plain", "OK");
        addCookie(response, "", true);
        request->send(response);
    }

    void WebSession::generateToken(char *out) {
        for (size_t i = 0; i < TOKEN_LEN; i += 8) {
            std::snprintf(out + i, TOKEN_LEN + 1 - i, "%08x", static_cast<unsigned>(platform::random32()));
        }
    }

    void WebSession::generatePassword(char *out) {
        for (size_t i = 0; i < 8; ++i) {
            out[i] = static_cast<char>('a' + platform::random32() % 26U);
        }
        for (size_t i = 8; i < 12; ++i) {
            out[i] = static_cast<char>('0' + platform::random32() % 10U);
        }
        out[12] = '\0';
    }

    bool WebSession::regenerate(AsyncWebServerRequest *request) {
        char password[13];
        generatePassword(password);
        if (!_writer(password)) {
            return false;
        }
        rotate();
        char json[64];
        std::snprintf(json, sizeof(json), "{\"ok\":true,\"password\":\"%s\"}", password);
        AsyncWebServerResponse *response = request->beginResponse(200, "application/json", json);
        addCookie(response, _token, false);
        request->send(response);
        return true;
    }

    void WebSession::rotate() {
        generateToken(_token);
        _tokenValid = true;
    }

    void WebSession::setVerifier(PasswordVerifier verifier) {
        _verifier = std::move(verifier);
        if (!_verifier) {
            _verifier = [](const char *, const char *) { return false; };
        }
    }

    void WebSession::setPasswordWriter(PasswordWriter writer) {
        _writer = std::move(writer);
        if (!_writer) {
            _writer = [](const char *) { return false; };
        }
    }

    bool WebSession::passwordConfigured() const {
        return _store.passwordConfigured();
    }
}
