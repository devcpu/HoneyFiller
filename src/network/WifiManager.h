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
     * @brief Scan for available WiFi networks.
     *
     * Triggers an asynchronous WiFi scan. Results are available
     * via getScanResultCount() and getScanResult() after completion.
     * @return Number of networks found, or -1 on error.
     */
    int scanNetworks();

    /**
     * @brief Number of networks from last scan.
     * @return Network count.
     */
    int getScanResultCount() const { return scanCount_; }

    /**
     * @brief Get scan result for a specific network.
     * @param index Network index (0 to getScanResultCount()-1).
     * @param ssid Output: SSID (max 33 bytes).
     * @param rssi Output: Signal strength in dBm.
     * @param encType Output: Encryption type.
     */
    void getScanResult(int index, char* ssid, int& rssi, uint8_t& encType) const;

    /**
     * @brief Parse a WiFi QR code string (WIFI:T:WPA;S:ssid;P:pass;;).
     * @param qrString The QR code content string.
     * @param ssid Output: Parsed SSID.
     * @param ssidLen SSID buffer length.
     * @param password Output: Parsed password.
     * @param passLen Password buffer length.
     * @return true if parsing was successful.
     */
    static bool parseWifiQR(const char* qrString, char* ssid, size_t ssidLen,
                             char* password, size_t passLen);

private:
    bool apMode_ = true;        ///< true = AP, false = Client
    bool connected_ = false;    ///< Connection status
    int scanCount_ = 0;         ///< Number of networks from last scan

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
