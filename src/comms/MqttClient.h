/**
 * @file MqttClient.h
 * @brief Non-blocking MQTT client for jar reporting.
 *
 * Publishes the result of each completed filling as JSON
 * on the configured MQTT topic. Supports TLS via
 * WiFiClientSecure. Failure does not block — only an error
 * message is provided for the WebUI.
 */

#pragma once

#include <PubSubClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "config/ConfigManager.h"
#include "filling/FillingTypes.h"

/**
 * @class MqttClient
 * @brief MQTT publisher for filling results.
 */
class MqttClient {
public:
    /**
     * @brief Constructor.
     * @param config Reference to ConfigManager.
     */
    explicit MqttClient(ConfigManager& config);

    /**
     * @brief Initialize MQTT connection (if enabled).
     * @return true if MQTT is disabled or connection established.
     */
    bool begin();

    /**
     * @brief Check connection status.
     * @return true if connected.
     */
    bool isConnected();

    /**
     * @brief Execute MQTT loop and reconnect if needed.
     *
     * Must be called periodically (from CommsTask).
     */
    void loop();

    /**
     * @brief Publish filling result as JSON.
     * @param result The result to publish.
     * @return true on success.
     */
    bool publish(const FillingResult& result);

    /**
     * @brief Last error text.
     * @return Error string or empty string.
     */
    const char* getLastError() const { return errorMsg_; }

    /**
     * @brief Clear error text.
     */
    void clearError() { errorMsg_[0] = '\0'; }

private:
    /**
     * @brief Establish or re-establish connection.
     * @return true on success.
     */
    bool reconnect();

    /**
     * @brief Serialize FillingResult as JSON into buffer.
     * @param result Result.
     * @param buf Destination buffer.
     * @param bufLen Buffer length.
     * @return Length of the serialized JSON.
     */
    int formatJson(const FillingResult& result, char* buf, size_t bufLen);

    ConfigManager& config_;         ///< Configuration
    WiFiClient wifiClient_;         ///< TCP client (unencrypted)
    WiFiClientSecure secureClient_; ///< TLS client
    PubSubClient mqttClient_;       ///< MQTT client
    char errorMsg_[64];             ///< Last error
    char jsonBuf_[512];             ///< Pre-allocated JSON buffer
    uint32_t lastReconnectMs_;      ///< Last reconnect attempt
    bool enabled_;                  ///< MQTT enabled in config?
};
