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

    /**
     * @brief Start an asynchronous WiFi network scan.
     *
     * Non-blocking — call isScanComplete() to check status,
     * then getScanResultCount()/getScanResult() for data.
     */
    void startScan();

    /**
     * @brief Check if async scan has completed.
     * @return true if results are ready, false if still scanning.
     */
    bool isScanComplete() const;

    /**
     * @brief Number of networks from last completed scan.
     * @return Network count, or 0 if no scan completed yet.
     */
    int getScanResultCount() const;

    /**
     * @brief Mark scan as complete (reset scanActive flag for next scan).
     */
    void scanDone();

    /**
     * @brief Get scan result for a specific network.
     * @param index Network index (0-based).
     * @param ssid Output: SSID (buffer must be at least 33 bytes).
     * @param rssi Output: Signal strength in dBm.
     * @param encType Output: Encryption type.
     */
    void getScanResult(int index, char* ssid, int& rssi, uint8_t& encType) const;

private:
    bool apMode_ = true;        ///< true = AP, false = Client
    bool connected_ = false;    ///< Connection status
    bool scanActive_ = false;   ///< Async scan is running

    /**
     * @brief Start access point.
     * @param config Configuration.
     * @param useFallbackDefaults If true, use DEFAULT_AP_SSID/PW instead of config
     *        (used after failed client connection to avoid confusing AP names).
     */
    void startAP(ConfigManager& config, bool useFallbackDefaults = false);

    /**
     * @brief Connect as client to WiFi network.
     * @param config Configuration.
     */
    void startClient(ConfigManager& config);
};
