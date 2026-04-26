#ifndef LOGTO_AUTH_SERVICE_H
#define LOGTO_AUTH_SERVICE_H

#include <Arduino.h>

#include "LogtoDeviceFlow.h"
#include "Storage.h"

class LogtoAuthService {
public:
    void begin(Storage &storage,
               const String &endpoint,
               const String &clientId,
               const String &scope,
               uint8_t pollIntervalSec,
               const String &resource);

    bool getToken(String &accessToken, bool forceRefresh = false);
    bool getUserInfo(String &userInfoJson);
    void logout();

private:
    bool ensureAuthorized(bool forceRefresh);
    bool tryRefreshToken();
    bool interactiveLogin();
    bool fetchUserInfoWithToken(const String &accessToken, String &userInfoJson, int &statusCode);
    void applyTokens(const LogtoTokenSet &tokens);
    bool isTokenUsable(bool forceRefresh) const;
    void clearSession();
    void logLine(const char *fmt, ...) const;

    Storage *storage = nullptr;
    LogtoDeviceFlow deviceFlow;

    String endpoint;
    String clientId;
    String scope;
    String resource;
    uint8_t pollIntervalSec = 5;

    String accessToken;
    uint32_t accessExpireAtMs = 0;
    String refreshToken;
    String lastError;
};

#endif // LOGTO_AUTH_SERVICE_H
