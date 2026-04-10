/**
 * @file ApiClient.cpp
 * @brief Implementierung des REST-API Clients.
 */

#include "ApiClient.h"
#include <Arduino.h>
#include <cstdio>
#include <cstring>

ApiClient::ApiClient(ConfigManager& config)
    : config_(config)
    , enabled_(false) {
    memset(errorMsg_, 0, sizeof(errorMsg_));
    memset(jsonBuf_, 0, sizeof(jsonBuf_));
    memset(urlBuf_, 0, sizeof(urlBuf_));
}

bool ApiClient::begin() {
    enabled_ = config_.isApiEnabled();
    if (!enabled_) {
        log_i("API-Reporting deaktiviert");
        return true;
    }

    log_i("API-Reporting konfiguriert: %s (TLS=%d)",
          config_.getApiEndpoint(), config_.isApiTLS());
    return true;
}

bool ApiClient::postResult(const FillingResult& result) {
    if (!enabled_) return false;

    int jsonLen = formatJson(result, jsonBuf_, sizeof(jsonBuf_));
    if (jsonLen <= 0) {
        snprintf(errorMsg_, sizeof(errorMsg_), "JSON-Serialisierung fehlgeschlagen");
        return false;
    }

    buildUrl(urlBuf_, sizeof(urlBuf_));

    HTTPClient http;
    http.setTimeout(5000);  // 5 Sekunden Timeout

    if (!http.begin(urlBuf_)) {
        snprintf(errorMsg_, sizeof(errorMsg_), "HTTP begin fehlgeschlagen");
        log_w("API: begin failed for %s", urlBuf_);
        return false;
    }

    http.addHeader("Content-Type", "application/json");

    // Authentifizierung
    const char* user = config_.getApiUser();
    const char* token = config_.getApiToken();

    if (strlen(user) > 0 && strlen(token) > 0) {
        // Basic-Auth
        http.setAuthorization(user, token);
    } else if (strlen(token) > 0) {
        // Token-Auth (Bearer)
        char authHeader[160];
        snprintf(authHeader, sizeof(authHeader), "Bearer %s", token);
        http.addHeader("Authorization", authHeader);
    }

    int httpCode = http.POST((uint8_t*)jsonBuf_, jsonLen);
    http.end();

    if (httpCode >= 200 && httpCode < 300) {
        clearError();
        log_i("API POST erfolgreich: %s (HTTP %d, %d bytes)",
              urlBuf_, httpCode, jsonLen);
        return true;
    } else if (httpCode > 0) {
        snprintf(errorMsg_, sizeof(errorMsg_), "API HTTP %d", httpCode);
        log_w("API POST failed: HTTP %d", httpCode);
        return false;
    } else {
        snprintf(errorMsg_, sizeof(errorMsg_), "API Verbindung fehlgeschlagen");
        log_w("API POST failed: %s", http.errorToString(httpCode).c_str());
        return false;
    }
}

void ApiClient::buildUrl(char* buf, size_t bufLen) {
    const char* protocol = config_.isApiTLS() ? "https" : "http";
    const char* endpoint = config_.getApiEndpoint();
    snprintf(buf, bufLen, "%s://%s", protocol, endpoint);
}

int ApiClient::formatJson(const FillingResult& result, char* buf, size_t bufLen) {
    return snprintf(buf, bufLen,
        "{\"jar\":%u,\"target\":%.1f,\"actual\":%.1f,\"drip\":%.1f,"
        "\"time_ms\":%u,\"batch\":\"%s\",\"date\":\"%s\",\"type\":\"%s\"}",
        (unsigned)result.jarNumber,
        result.targetWeight,
        result.actualWeight,
        result.dripAmount,
        (unsigned)result.fillTimeMs,
        result.batchNumber,
        result.fillDate,
        result.honeyType);
}
