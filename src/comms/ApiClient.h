/**
 * @file ApiClient.h
 * @brief Non-blocking REST API client for jar reporting.
 *
 * Sends an HTTP POST with the filling result as JSON to the
 * configured API endpoint. Supports TLS, token auth, and
 * basic auth. Failure does not block — only an error
 * message is provided for the WebUI.
 */

#pragma once

#include <HTTPClient.h>
#include "config/ConfigManager.h"
#include "filling/FillingTypes.h"

/**
 * @class ApiClient
 * @brief REST API publisher for filling results.
 */
class ApiClient {
public:
    /**
     * @brief Constructor.
     * @param config Reference to ConfigManager.
     */
    explicit ApiClient(ConfigManager& config);

    /**
     * @brief Initialize API client (if enabled).
     * @return true if API is disabled or ready.
     */
    bool begin();

    /**
     * @brief Send filling result via HTTP POST.
     * @param result The result to send.
     * @return true on HTTP 2xx response.
     */
    bool postResult(const FillingResult& result);

    /**
     * @brief Last error text.
     */
    const char* getLastError() const { return errorMsg_; }

    /**
     * @brief Clear error text.
     */
    void clearError() { errorMsg_[0] = '\0'; }

private:
    /**
     * @brief Build the complete URL.
     * @param buf Destination buffer.
     * @param bufLen Buffer length.
     */
    void buildUrl(char* buf, size_t bufLen);

    /**
     * @brief Serialize FillingResult as JSON.
     * @param result Result.
     * @param buf Destination buffer.
     * @param bufLen Buffer length.
     * @return Length of the JSON.
     */
    int formatJson(const FillingResult& result, char* buf, size_t bufLen);

    ConfigManager& config_;     ///< Configuration
    char errorMsg_[64];         ///< Last error
    char jsonBuf_[512];         ///< Pre-allocated JSON buffer
    char urlBuf_[192];          ///< Pre-allocated URL buffer
    bool enabled_;              ///< API enabled in config?
};
