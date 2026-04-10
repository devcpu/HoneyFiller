/**
 * @file WifiManager.cpp
 * @brief Implementierung der WiFi-Verwaltung.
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

    // Fallback auf Defaults wenn leer
    if (strlen(ssid) == 0) {
        ssid = DEFAULT_AP_SSID;
    }
    if (strlen(password) == 0) {
        password = DEFAULT_AP_PASSWORD;
    }

    WiFi.mode(WIFI_AP);
    WiFi.softAP(ssid, password);

    // AP-IP ist standardmaessig 192.168.4.1
    connected_ = true;

    log_i("WiFi AP gestartet: SSID=%s, IP=%s", ssid, WiFi.softAPIP().toString().c_str());
}

void WifiManager::startClient(ConfigManager& config) {
    apMode_ = false;

    const char* ssid = config.getSSID();
    const char* password = config.getPassword();

    if (strlen(ssid) == 0) {
        log_w("Keine SSID konfiguriert, starte AP stattdessen");
        startAP(config);
        return;
    }

    WiFi.mode(WIFI_STA);

    // Statische IP wenn konfiguriert
    if (!config.isDHCP() && config.getIP() != 0) {
        IPAddress ip(config.getIP());
        IPAddress gw(config.getGateway());
        IPAddress subnet(config.getSubnet());
        IPAddress dns(config.getDNS());
        WiFi.config(ip, gw, subnet, dns);
    }

    WiFi.begin(ssid, password);

    log_i("WiFi Client verbindet mit: %s", ssid);

    // Maximal 15 Sekunden auf Verbindung warten
    uint32_t startMs = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - startMs) < 15000) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        connected_ = true;
        log_i("WiFi verbunden: IP=%s", WiFi.localIP().toString().c_str());
    } else {
        log_w("WiFi-Verbindung fehlgeschlagen, starte AP als Fallback");
        startAP(config);
    }
}

bool WifiManager::isConnected() const {
    if (apMode_) {
        return true;  // AP ist immer "verbunden"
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
