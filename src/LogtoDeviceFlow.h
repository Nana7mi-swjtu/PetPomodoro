#ifndef LOGTO_DEVICE_FLOW_H
#define LOGTO_DEVICE_FLOW_H

#include <Arduino.h>

enum LogtoAuthState {
    LOGTO_AUTH_IDLE,
    LOGTO_AUTH_POLLING,
    LOGTO_AUTH_AUTHORIZED,
    LOGTO_AUTH_EXPIRED,
    LOGTO_AUTH_ERROR
};

struct LogtoTokenSet {
    String accessToken;
    String idToken;
    String refreshToken;
    String tokenType;
    String scope;
    uint32_t expiresIn;
};

class LogtoDeviceFlow {
public:
    void begin(const String &endpoint,
               const String &clientId,
               const String &scope,
               uint8_t pollIntervalSec = 5);

    bool start();
    void update();
    bool refreshWithStoredToken(const String &resource = "");

    void setRefreshToken(const String &refreshToken);

    LogtoAuthState getState() const;
    bool isAuthorized() const;

    const String &getUserCode() const;
    const String &getVerificationUri() const;
    const String &getVerificationUriComplete() const;

    const LogtoTokenSet &getTokens() const;
    const String &getLastError() const;

private:
    enum PollResult {
        POLL_SUCCESS,
        POLL_PENDING,
        POLL_SLOW_DOWN,
        POLL_EXPIRED,
        POLL_DENIED,
        POLL_ERROR
    };

    bool requestDeviceCode();
    PollResult pollToken();
    bool refreshTokenGrant(const String &resource);

    int postForm(const String &url, const String &body, String &payload);
    String normalizeEndpoint(const String &endpoint);
    String urlEncode(const String &value) const;

    bool extractJsonString(const String &json, const char *key, String &out) const;
    bool extractJsonUInt(const String &json, const char *key, uint32_t &out) const;

    String endpoint;
    String clientId;
    String scope;

    String deviceCode;
    String userCode;
    String verificationUri;
    String verificationUriComplete;

    uint32_t codeExpiresInSec;
    uint32_t codeExpireAtMs;
    uint32_t nextPollAtMs;
    uint8_t pollIntervalSec;

    LogtoTokenSet tokens;
    LogtoAuthState state;
    String lastError;
};

#endif // LOGTO_DEVICE_FLOW_H
