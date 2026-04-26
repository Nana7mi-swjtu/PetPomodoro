#include "LogtoAuthService.h"

#include <HTTPClient.h>
#include <stdarg.h>

namespace {
const uint32_t TOKEN_SKEW_SEC = 30;
const uint32_t LOGIN_POLL_SLEEP_MS = 250;
}

void LogtoAuthService::begin(Storage &storage,
                             const String &endpoint,
                             const String &clientId,
                             const String &scope,
                             uint8_t pollIntervalSec,
                             const String &resource) {
    this->storage = &storage;
    this->endpoint = endpoint;
    this->clientId = clientId;
    this->scope = scope;
    this->resource = resource;
    this->pollIntervalSec = pollIntervalSec < 5 ? 5 : pollIntervalSec;

    accessToken = "";
    accessExpireAtMs = 0;
    refreshToken = storage.loadLogtoRefreshToken();
    lastError = "";
}

bool LogtoAuthService::getToken(String &accessToken, bool forceRefresh) {
    if (!ensureAuthorized(forceRefresh)) {
        accessToken = "";
        return false;
    }

    accessToken = this->accessToken;
    return true;
}

bool LogtoAuthService::getUserInfo(String &userInfoJson) {
    String token;
    if (!getToken(token, false)) {
        userInfoJson = "";
        return false;
    }

    int statusCode = 0;
    if (fetchUserInfoWithToken(token, userInfoJson, statusCode)) {
        return true;
    }

    if (statusCode == 401) {
        if (!getToken(token, true)) {
            userInfoJson = "";
            return false;
        }

        if (fetchUserInfoWithToken(token, userInfoJson, statusCode)) {
            return true;
        }
    }

    lastError = statusCode > 0 ? ("userinfo_http_" + String(statusCode)) : "userinfo_failed";
    userInfoJson = "";
    return false;
}

void LogtoAuthService::logout() {
    clearSession();
    if (storage != NULL) {
        storage->saveLogtoRefreshToken("");
    }
    lastError = "";
}

bool LogtoAuthService::ensureAuthorized(bool forceRefresh) {
    if (storage == NULL) {
        lastError = "service_not_initialized";
        return false;
    }

    if (endpoint.length() == 0 || clientId.length() == 0) {
        lastError = "missing_endpoint_or_client_id";
        return false;
    }

    if (isTokenUsable(forceRefresh)) {
        return true;
    }

    if (tryRefreshToken()) {
        return true;
    }

    return interactiveLogin();
}

bool LogtoAuthService::tryRefreshToken() {
    if (refreshToken.length() == 0) {
        lastError = "missing_refresh_token";
        return false;
    }

    deviceFlow.begin(endpoint, clientId, scope, pollIntervalSec);
    deviceFlow.setRefreshToken(refreshToken);
    if (!deviceFlow.refreshWithStoredToken(resource)) {
        lastError = deviceFlow.getLastError();
        return false;
    }

    applyTokens(deviceFlow.getTokens());
    storage->saveLogtoRefreshToken(refreshToken);
    return true;
}

bool LogtoAuthService::interactiveLogin() {
    clearSession();

    deviceFlow.begin(endpoint, clientId, scope, pollIntervalSec);
    if (!deviceFlow.start()) {
        lastError = deviceFlow.getLastError();
        return false;
    }

    logLine("[logto] login required, open: %s",
            deviceFlow.getVerificationUriComplete().c_str());
    logLine("[logto] user_code: %s", deviceFlow.getUserCode().c_str());

    for (;;) {
        deviceFlow.update();
        LogtoAuthState state = deviceFlow.getState();
        if (state == LOGTO_AUTH_AUTHORIZED) {
            applyTokens(deviceFlow.getTokens());
            storage->saveLogtoRefreshToken(refreshToken);
            lastError = "";
            return true;
        }

        if (state == LOGTO_AUTH_EXPIRED || state == LOGTO_AUTH_ERROR) {
            lastError = deviceFlow.getLastError();
            return false;
        }

        delay(LOGIN_POLL_SLEEP_MS);
    }
}

bool LogtoAuthService::fetchUserInfoWithToken(const String &accessToken,
                                              String &userInfoJson,
                                              int &statusCode) {
    if (accessToken.length() == 0) {
        statusCode = 0;
        return false;
    }

    HTTPClient http;
    http.begin(endpoint + "/oidc/me");
    http.addHeader("Authorization", "Bearer " + accessToken);
    statusCode = http.GET();
    userInfoJson = http.getString();
    http.end();

    return statusCode >= 200 && statusCode < 300;
}

void LogtoAuthService::applyTokens(const LogtoTokenSet &tokens) {
    accessToken = tokens.accessToken;
    refreshToken = tokens.refreshToken;

    if (tokens.expiresIn > TOKEN_SKEW_SEC) {
        accessExpireAtMs = millis() + ((tokens.expiresIn - TOKEN_SKEW_SEC) * 1000UL);
    } else {
        accessExpireAtMs = millis();
    }
}

bool LogtoAuthService::isTokenUsable(bool forceRefresh) const {
    if (forceRefresh || accessToken.length() == 0) {
        return false;
    }

    return (int32_t)(millis() - accessExpireAtMs) < 0;
}

void LogtoAuthService::clearSession() {
    accessToken = "";
    accessExpireAtMs = 0;
    refreshToken = "";
}

void LogtoAuthService::logLine(const char *fmt, ...) const {
    char buf[192];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    Serial.println(buf);
}
