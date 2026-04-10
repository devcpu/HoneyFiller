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

void WifiManager::startAP(ConfigManager& config) {
    apMode_ = true;

    const char* ssid = config.getSSID();
    const char* password = config.getPassword();

    // Fall back to defaults if empty
    if (strlen(ssid) == 0) {
        ssid = DEFAULT_AP_SSID;
    }
    if (strlen(password) == 0) {
        password = DEFAULT_AP_PASSWORD;
    }

    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid, password);

    // AP IP defaults to 192.168.4.1
    connected_ = true;

    log_i("WiFi AP started: SSID=%s, IP=%s", ssid, WiFi.softAPIP().toString().c_str());
}

void WifiManager::startClient(ConfigManager& config) {
    apMode_ = false;

    const char* ssid = config.getSSID();
    const char* password = config.getPassword();

    if (strlen(ssid) == 0) {
        log_w("No SSID configured, starting AP instead");
        startAP(config);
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

    log_i("WiFi client connecting to: %s", ssid);

    // Wait up to 15 seconds for connection
    uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < 15000) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        connected_ = true;
        log_i("WiFi connected: IP=%s", WiFi.localIP().toString().c_str());
    } else {
        log_w("WiFi connection failed, starting AP as fallback");
        startAP(config);
    }
}

bool WifiManager::isConnected() const {
    if (apMode_) {
        return true;  // AP is always "connected"
    }
    return WiFi.status() == WL_CONNECTED;
}

String WifiManager::getIP() const {
    if (apMode_) {
        return WiFi.softAPIP().toString();
    }
    return WiFi.localIP().toString();
}

String WifiManager::getSSID() const {
    if (apMode_) {
        return WiFi.softAPSSID();
    }
    return WiFi.SSID();
}

void WifiManager::getIPStr(char* buf, size_t bufLen) const {
    IPAddress ip = apMode_ ? WiFi.softAPIP() : WiFi.localIP();
    snprintf(buf, bufLen, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
}

int WifiManager::scanNetworks() {
    // Scan works in both AP and STA mode on ESP32
    // In AP mode, WiFi.scanNetworks() temporarily enables STA for scanning
    log_i("Starting WiFi scan...");
    scanCount_ = WiFi.scanNetworks(false, false, false, 300);
    log_i("WiFi scan complete: %d networks found", scanCount_);
    return scanCount_;
}

void WifiManager::getScanResult(int index, char* ssid, int& rssi, uint8_t& encType) const {
    if (index < 0 || index >= scanCount_) {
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

bool WifiManager::parseWifiQR(const char* qrString, char* ssid, size_t ssidLen,
                                char* password, size_t passLen) {
    // Format: WIFI:T:WPA;S:MySSID;P:MyPassword;;
    // or:     WIFI:S:MySSID;T:WPA;P:MyPassword;;
    if (strncmp(qrString, "WIFI:", 5) != 0) {
        return false;
    }

    ssid[0] = '\0';
    password[0] = '\0';

    const char* p = qrString + 5;
    while (*p && *p != ';' && *(p+1) != ';') {
        if (strncmp(p, "S:", 2) == 0) {
            p += 2;
            size_t i = 0;
            while (*p && *p != ';' && i < ssidLen - 1) {
                ssid[i++] = *p++;
            }
            ssid[i] = '\0';
        } else if (strncmp(p, "P:", 2) == 0) {
            p += 2;
            size_t i = 0;
            while (*p && *p != ';' && i < passLen - 1) {
                password[i++] = *p++;
            }
            password[i] = '\0';
        } else if (strncmp(p, "T:", 2) == 0) {
            // Skip encryption type field
            p += 2;
            while (*p && *p != ';') p++;
        } else if (strncmp(p, "H:", 2) == 0) {
            // Skip hidden field
            p += 2;
            while (*p && *p != ';') p++;
        } else {
            // Skip unknown field
            while (*p && *p != ';') p++;
        }

        if (*p == ';') p++;
    }

    return strlen(ssid) > 0;
}
