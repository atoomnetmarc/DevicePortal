/*
 *
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

#include <ConfigStore.h>

#include <cstddef>
#include <functional>

namespace portal {

    using PasswordVerifier = std::function<bool(const char *password, const char *hash)>;
    using PasswordWriter = std::function<bool(const char *password)>;

    /* Guards web UI writes with a session cookie. */
    class WebSession {
    public:
        WebSession(config::ConfigStore &store, const char *cookieName, PasswordVerifier verifier, PasswordWriter writer);

        /* Return true when the config AP is active, no password is stored, or the request carries a valid cookie. */
        bool isUnlocked(AsyncWebServerRequest *request, bool apActive) const;

        /* Verify the password and set the session cookie on success. */
        bool login(AsyncWebServerRequest *request, const char *password);

        /* Expire the session cookie in the browser. */
        void logout(AsyncWebServerRequest *request) const;

        /* Generate a new password, persist it, rotate the token and send the password and the new cookie. */
        bool regenerate(AsyncWebServerRequest *request);

        /* Replace the in-memory token. */
        void rotate();

        /* Replace the password verifier. */
        void setVerifier(PasswordVerifier verifier);

        /* Replace the password writer. */
        void setPasswordWriter(PasswordWriter writer);

        /* Return true when a password hash is stored. */
        bool passwordConfigured() const;

    private:
        static constexpr size_t TOKEN_LEN = 32;

        bool cookieToken(AsyncWebServerRequest *request, char *out, size_t outSize) const;
        static bool tokenMatches(const char *candidate, const char *token);
        void addCookie(AsyncWebServerResponse *response, const char *value, bool expire) const;
        static void generateToken(char *out);
        static void generatePassword(char *out);

        config::ConfigStore &_store;
        const char *_cookieName;
        PasswordVerifier _verifier;
        PasswordWriter _writer;
        char _token[TOKEN_LEN + 1];
        bool _tokenValid;
    };
}
