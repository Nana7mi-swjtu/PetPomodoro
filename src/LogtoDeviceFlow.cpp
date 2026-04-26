#include "LogtoDeviceFlow.h"

#include <HTTPClient.h>

void LogtoDeviceFlow::begin(const String &endpoint,
                            const String &clientId,
                            const String &scope,
                            uint8_t pollIntervalSec) {
    this->endpoint = normalizeEndpoint(endpoint);
    this->clientId = clientId;
    this->scope = scope;
    this->pollIntervalSec = pollIntervalSec < 5 ? 5 : pollIntervalSec;

    deviceCode = "";
    userCode = "";
    verificationUri = "";
    verificationUriComplete = "";
    codeExpiresInSec = 0;
    codeExpireAtMs = 0;
    nextPollAtMs = 0;
    tokens = LogtoTokenSet();
    lastError = "";
    state = LOGTO_AUTH_IDLE;
}

bool LogtoDeviceFlow::start() {
    if (endpoint.length() == 0 || clientId.length() == 0) {
        lastError = "missing_endpoint_or_client_id";
        state = LOGTO_AUTH_ERROR;
        return false;
    }

    tokens = LogtoTokenSet();
    lastError = "";

    if (!requestDeviceCode()) {
        if (state != LOGTO_AUTH_ERROR) {
            state = LOGTO_AUTH_ERROR;
        }
        return false;
    }

    codeExpireAtMs = millis() + (codeExpiresInSec * 1000UL);
    nextPollAtMs = millis() + (pollIntervalSec * 1000UL);
    state = LOGTO_AUTH_POLLING;
    return true;
}

bool LogtoDeviceFlow::refreshWithStoredToken(const String &resource) {
    if (tokens.refreshToken.length() == 0) {
        lastError = "missing_refresh_token";
        return false;
    }
    return refreshTokenGrant(resource);
}

void LogtoDeviceFlow::setRefreshToken(const String &refreshToken) {
    tokens.refreshToken = refreshToken;
}

void LogtoDeviceFlow::update() {
    if (state != LOGTO_AUTH_POLLING) {
        return;
    }

    uint32_t now = millis();
    if ((int32_t)(now - codeExpireAtMs) >= 0) {
        state = LOGTO_AUTH_EXPIRED;
        lastError = "expired_token";
        return;
    }

    if ((int32_t)(now - nextPollAtMs) < 0) {
        return;
    }

    PollResult result = pollToken();
    switch (result) {
        case POLL_SUCCESS:
            state = LOGTO_AUTH_AUTHORIZED;
            break;
        case POLL_PENDING:
            nextPollAtMs = millis() + (pollIntervalSec * 1000UL);
            break;
        case POLL_SLOW_DOWN:
            if (pollIntervalSec <= 250) {
                pollIntervalSec += 5;
            }
            nextPollAtMs = millis() + (pollIntervalSec * 1000UL);
            break;
        case POLL_EXPIRED:
            state = LOGTO_AUTH_EXPIRED;
            break;
        case POLL_DENIED:
        case POLL_ERROR:
        default:
            state = LOGTO_AUTH_ERROR;
            break;
    }
}

LogtoAuthState LogtoDeviceFlow::getState() const {
    return state;
}

bool LogtoDeviceFlow::isAuthorized() const {
    return state == LOGTO_AUTH_AUTHORIZED;
}

const String &LogtoDeviceFlow::getUserCode() const {
    return userCode;
}

const String &LogtoDeviceFlow::getVerificationUri() const {
    return verificationUri;
}

const String &LogtoDeviceFlow::getVerificationUriComplete() const {
    return verificationUriComplete;
}

const LogtoTokenSet &LogtoDeviceFlow::getTokens() const {
    return tokens;
}

const String &LogtoDeviceFlow::getLastError() const {
    return lastError;
}

bool LogtoDeviceFlow::requestDeviceCode() {
    String body = "client_id=" + urlEncode(clientId);
    if (scope.length() > 0) {
        body += "&scope=" + urlEncode(scope);
    }

    String payload;
    int statusCode = postForm(endpoint + "/oidc/device/auth", body, payload);
    if (statusCode < 200 || statusCode >= 300) {
        String err;
        if (extractJsonString(payload, "error", err)) {
            lastError = err;
        } else {
            lastError = "device_auth_http_" + String(statusCode);
        }
        return false;
    }

    if (!extractJsonString(payload, "device_code", deviceCode) ||
        !extractJsonString(payload, "user_code", userCode) ||
        !extractJsonString(payload, "verification_uri", verificationUri) ||
        !extractJsonString(payload, "verification_uri_complete", verificationUriComplete) ||
        !extractJsonUInt(payload, "expires_in", codeExpiresInSec)) {
        lastError = "invalid_device_auth_response";
        return false;
    }

    uint32_t interval = 0;
    if (extractJsonUInt(payload, "interval", interval) && interval >= 5) {
        pollIntervalSec = static_cast<uint8_t>(interval > 255 ? 255 : interval);
    }

    return true;
}

LogtoDeviceFlow::PollResult LogtoDeviceFlow::pollToken() {
    String body = "client_id=" + urlEncode(clientId) +
                  "&grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code" +
                  "&device_code=" + urlEncode(deviceCode);

    String payload;
    int statusCode = postForm(endpoint + "/oidc/token", body, payload);

    if (statusCode >= 200 && statusCode < 300) {
        tokens = LogtoTokenSet();
        extractJsonString(payload, "access_token", tokens.accessToken);
        extractJsonString(payload, "id_token", tokens.idToken);
        extractJsonString(payload, "refresh_token", tokens.refreshToken);
        extractJsonString(payload, "token_type", tokens.tokenType);
        extractJsonString(payload, "scope", tokens.scope);
        extractJsonUInt(payload, "expires_in", tokens.expiresIn);
        return POLL_SUCCESS;
    }

    String err;
    if (!extractJsonString(payload, "error", err)) {
        lastError = "token_http_" + String(statusCode);
        return POLL_ERROR;
    }

    if (err == "authorization_pending") {
        return POLL_PENDING;
    }
    if (err == "slow_down") {
        return POLL_SLOW_DOWN;
    }
    if (err == "expired_token") {
        lastError = err;
        return POLL_EXPIRED;
    }
    if (err == "access_denied") {
        lastError = err;
        return POLL_DENIED;
    }

    lastError = err;
    return POLL_ERROR;
}

bool LogtoDeviceFlow::refreshTokenGrant(const String &resource) {
    String body = "client_id=" + urlEncode(clientId) +
                  "&grant_type=refresh_token" +
                  "&refresh_token=" + urlEncode(tokens.refreshToken);

    if (resource.length() > 0) {
        body += "&resource=" + urlEncode(resource);
    }

    String payload;
    int statusCode = postForm(endpoint + "/oidc/token", body, payload);

    if (statusCode < 200 || statusCode >= 300) {
        String err;
        if (extractJsonString(payload, "error", err)) {
            lastError = err;
        } else {
            lastError = "refresh_http_" + String(statusCode);
        }
        return false;
    }

    String newAccessToken;
    if (!extractJsonString(payload, "access_token", newAccessToken)) {
        lastError = "invalid_refresh_response";
        return false;
    }

    tokens.accessToken = newAccessToken;
    extractJsonString(payload, "id_token", tokens.idToken);
    extractJsonString(payload, "token_type", tokens.tokenType);
    extractJsonString(payload, "scope", tokens.scope);
    extractJsonUInt(payload, "expires_in", tokens.expiresIn);

    String rotatedRefreshToken;
    if (extractJsonString(payload, "refresh_token", rotatedRefreshToken) &&
        rotatedRefreshToken.length() > 0) {
        tokens.refreshToken = rotatedRefreshToken;
    }

    state = LOGTO_AUTH_AUTHORIZED;
    lastError = "";
    return true;
}

int LogtoDeviceFlow::postForm(const String &url, const String &body, String &payload) {
    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    int statusCode = http.POST(body);
    payload = http.getString();
    http.end();
    return statusCode;
}

String LogtoDeviceFlow::normalizeEndpoint(const String &endpoint) {
    String normalized = endpoint;
    while (normalized.endsWith("/")) {
        normalized.remove(normalized.length() - 1);
    }
    return normalized;
}

String LogtoDeviceFlow::urlEncode(const String &value) const {
    const char *hex = "0123456789ABCDEF";
    String encoded;

    for (size_t i = 0; i < value.length(); ++i) {
        const char c = value.charAt(i);
        const bool isAlphaNum = (c >= 'a' && c <= 'z') ||
                                (c >= 'A' && c <= 'Z') ||
                                (c >= '0' && c <= '9');
        const bool isSafe = c == '-' || c == '_' || c == '.' || c == '~';

        if (isAlphaNum || isSafe) {
            encoded += c;
        } else if (c == ' ') {
            encoded += "%20";
        } else {
            encoded += '%';
            encoded += hex[(c >> 4) & 0x0F];
            encoded += hex[c & 0x0F];
        }
    }

    return encoded;
}

bool LogtoDeviceFlow::extractJsonString(const String &json, const char *key, String &out) const {
    const String needle = String("\"") + key + "\"";
    int keyPos = json.indexOf(needle);
    if (keyPos < 0) {
        return false;
    }

    int colonPos = json.indexOf(':', keyPos + needle.length());
    if (colonPos < 0) {
        return false;
    }

    int quoteStart = json.indexOf('"', colonPos + 1);
    if (quoteStart < 0) {
        return false;
    }

    int quoteEnd = quoteStart + 1;
    while (quoteEnd < json.length()) {
        quoteEnd = json.indexOf('"', quoteEnd);
        if (quoteEnd < 0) {
            return false;
        }
        if (json.charAt(quoteEnd - 1) != '\\') {
            break;
        }
        quoteEnd += 1;
    }

    out = json.substring(quoteStart + 1, quoteEnd);
    return true;
}

bool LogtoDeviceFlow::extractJsonUInt(const String &json, const char *key, uint32_t &out) const {
    const String needle = String("\"") + key + "\"";
    int keyPos = json.indexOf(needle);
    if (keyPos < 0) {
        return false;
    }

    int colonPos = json.indexOf(':', keyPos + needle.length());
    if (colonPos < 0) {
        return false;
    }

    int valueStart = colonPos + 1;
    while (valueStart < json.length()) {
        char c = json.charAt(valueStart);
        if (c != ' ' && c != '\n' && c != '\r' && c != '\t') {
            break;
        }
        valueStart++;
    }

    int valueEnd = valueStart;
    while (valueEnd < json.length()) {
        char c = json.charAt(valueEnd);
        if (c < '0' || c > '9') {
            break;
        }
        valueEnd++;
    }

    if (valueEnd == valueStart) {
        return false;
    }

    out = static_cast<uint32_t>(json.substring(valueStart, valueEnd).toInt());
    return true;
}
