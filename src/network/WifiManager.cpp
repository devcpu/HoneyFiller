/**
 * @file WifiManager.cpp
 * @brief Implementation of WiFi management.
 */

#include "WifiManager.h"
#include "config_defaults.h"
#include <Arduino.h>

bool WifiManager::begin(ConfigManager& config) {
    WiFi.mode(WIFI_OFF);
    delay(100);

    if (config.isAPMode()) {
        startAP(config);
    } else {
        startClient(config);
    }

    return true;
}

void WifiManager::startAP(ConfigManager& config, bool useFallbackDefaults) {
    apMode_ = true;

    const char* ssid;
    const char* password;

    if (useFallbackDefaults) {
        // Fallback after failed client connection — always use safe defaults
        ssid = DEFAULT_AP_SSID;
        password = DEFAULT_AP_PASSWORD;
    } else {
        // Normal AP mode — use configured SSID/password
        ssid = config.getSSID();
        password = config.getPassword();
        if (strlen(ssid) == 0) ssid = DEFAULT_AP_SSID;
        if (strlen(password) == 0) password = DEFAULT_AP_PASSWORD;
    }

    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid, password);
    connected_ = true;

    IPAddress apIp = WiFi.softAPIP();
    char apIpStr[16];
    snprintf(apIpStr, sizeof(apIpStr), "%d.%d.%d.%d", apIp[0], apIp[1], apIp[2], apIp[3]);
    log_i("WiFi AP started: SSID=%s, IP=%s%s", ssid, apIpStr,
          useFallbackDefaults ? " (fallback)" : "");
}

void WifiManager::startClient(ConfigManager& config) {
    apMode_ = false;

    const char* ssid = config.getSSID();
    const char* password = config.getPassword();

    if (strlen(ssid) == 0) {
        log_w("No SSID configured, starting AP instead");
        startAP(config, true);
        return;
    }

    WiFi.mode(WIFI_STA);

    // Static IP if configured
    if (!config.isDHCP() && config.getIP() != 0) {
        IPAddress ip(config.getIP());
        IPAddress gw(config.getGateway());
        IPAddress subnet(config.getSubnet());
        IPAddress dns(config.getDNS());
        WiFi.config(ip, gw, subnet, dns);
    }

    WiFi.begin(ssid, password);

    log_i("WiFi client connecting to: '%s' (password length: %d)", ssid, strlen(password));

    // Wait up to 15 seconds for connection
    uint32_t startMs = millis();
    int retries = 0;
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < DEFAULT_WIFI_CONNECT_TIMEOUT_MS) {
        delay(500);
        retries++;
        if (retries % 6 == 0) {
            log_i("WiFi connecting... (%ds)", retries / 2);
        } else {
            Serial.print(".");
        }
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        connected_ = true;
        IPAddress staIp = WiFi.localIP();
        char staIpStr[16];
        snprintf(staIpStr, sizeof(staIpStr), "%d.%d.%d.%d", staIp[0], staIp[1], staIp[2], staIp[3]);
        log_i("WiFi connected: IP=%s", staIpStr);

        // NTP sync — provides boot timestamp for fill reports
        configTime(0, 0, "pool.ntp.org", "time.nist.gov");
        uint32_t ntpStart = millis();
        while (time(nullptr) < DEFAULT_VALID_EPOCH_THRESHOLD && (millis() - ntpStart) < DEFAULT_NTP_SYNC_TIMEOUT_MS) {
            delay(200);
        }
        if (time(nullptr) > DEFAULT_VALID_EPOCH_THRESHOLD) {
            log_i("NTP synced: epoch=%lu", (unsigned long)time(nullptr));
        } else {
            log_w("NTP sync timeout — boot timestamp will be 0");
        }
    } else {
        log_w("WiFi connection failed, starting AP as fallback");
        startAP(config, true);  // Use default SSID/PW, not the client SSID
    }
}

bool WifiManager::isConnected() const {
    if (apMode_) {
        return true;
    }
    return WiFi.status() == WL_CONNECTED;
}

void WifiManager::getIPStr(char* buf, size_t bufLen) const {
    IPAddress ip = apMode_ ? WiFi.softAPIP() : WiFi.localIP();
    snprintf(buf, bufLen, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
}

void WifiManager::startScan() {
    // Delete previous results before starting new scan
    WiFi.scanDelete();
    scanActive_ = true;

    // AP mode needs STA enabled for scanning
    if (apMode_) {
        WiFi.mode(WIFI_AP_STA);
        delay(100);  // Allow WiFi stack to initialize STA interface
    }

    WiFi.scanNetworks(true);  // async=true
    log_i("WiFi async scan started (mode=%d)", WiFi.getMode());
}

bool WifiManager::isScanComplete() const {
    if (!scanActive_) return false;
    int16_t result = WiFi.scanComplete();
    // WIFI_SCAN_RUNNING = -1, WIFI_SCAN_FAILED = -2, >= 0 = done
    return result >= 0 || result == WIFI_SCAN_FAILED;
}

void WifiManager::scanDone() {
    scanActive_ = false;
    // Restore AP-only mode after scan
    if (apMode_) {
        WiFi.mode(WIFI_AP);
    }
}

int WifiManager::getScanResultCount() const {
    int16_t result = WiFi.scanComplete();
    if (result < 0) return 0;
    return result;
}

void WifiManager::getScanResult(int index, char* ssid, int& rssi, uint8_t& encType) const {
    int count = getScanResultCount();
    if (index < 0 || index >= count) {
        ssid[0] = '\0';
        rssi = -100;
        encType = 0;
        return;
    }
    strncpy(ssid, WiFi.SSID(index).c_str(), 32);
    ssid[32] = '\0';
    rssi = WiFi.RSSI(index);
    encType = WiFi.encryptionType(index);
}
