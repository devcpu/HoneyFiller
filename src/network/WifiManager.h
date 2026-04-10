/**
 * @file WifiManager.h
 * @brief WiFi management for AP and client mode.
 *
 * Manages the WiFi connection based on the configuration
 * in ConfigManager. On first startup, an access point is
 * launched (SSID/PW from config_defaults.h). No dedicated task —
 * uses the Arduino WiFi event system.
 */

#pragma once

#include <WiFi.h>
#include "config/ConfigManager.h"

/**
 * @class WifiManager
 * @brief WiFi AP/Client Management.
 */
class WifiManager {
public:
    /**
     * @brief Initialize WiFi based on ConfigManager settings.
     * @param config Reference to ConfigManager.
     * @return true on successful start.
     */
    bool begin(ConfigManager& config);

    /** @brief Is WiFi connected (client mode) or AP active? */
    bool isConnected() const;

    /** @brief Current IP address as String. */
    String getIP() const;

    /** @brief Current SSID. */
    String getSSID() const;

    /** @brief Running in AP mode? */
    bool isAPMode() const { return apMode_; }

    /**
     * @brief Write IP address into char buffer (no String allocation).
     * @param buf Destination buffer (at least 16 bytes).
     * @param bufLen Length of the buffer.
     */
    void getIPStr(char* buf, size_t bufLen) const;

private:
    bool apMode_ = true;        ///< true = AP, false = Client
    bool connected_ = false;    ///< Connection status

    /**
     * @brief Start access point.
     * @param config Configuration.
     */
    void startAP(ConfigManager& config);

    /**
     * @brief Connect as client to WiFi network.
     * @param config Configuration.
     */
    void startClient(ConfigManager& config);
};
