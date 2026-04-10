/**
 * @file WifiManager.h
 * @brief WiFi-Verwaltung fuer AP- und Client-Modus.
 *
 * Verwaltet die WiFi-Verbindung basierend auf der Konfiguration
 * im ConfigManager. Bei Erstinbetriebnahme wird ein Access-Point
 * gestartet (SSID/PW aus config_defaults.h). Kein eigener Task —
 * nutzt das Arduino WiFi-Event-System.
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
     * @brief WiFi initialisieren basierend auf ConfigManager-Einstellungen.
     * @param config Referenz auf ConfigManager.
     * @return true bei erfolgreichem Start.
     */
    bool begin(ConfigManager& config);

    /** @brief Ist WiFi verbunden (Client-Modus) oder AP aktiv? */
    bool isConnected() const;

    /** @brief Aktuelle IP-Adresse als String. */
    String getIP() const;

    /** @brief Aktuelle SSID. */
    String getSSID() const;

    /** @brief Laeuft im AP-Modus? */
    bool isAPMode() const { return apMode_; }

    /**
     * @brief IP-Adresse in char-Buffer schreiben (kein String-Allokation).
     * @param buf Zielbuffer (mind. 16 Bytes).
     * @param bufLen Laenge des Buffers.
     */
    void getIPStr(char* buf, size_t bufLen) const;

private:
    bool apMode_ = true;        ///< true = AP, false = Client
    bool connected_ = false;    ///< Verbindungsstatus

    /**
     * @brief Access-Point starten.
     * @param config Konfiguration.
     */
    void startAP(ConfigManager& config);

    /**
     * @brief Als Client mit WLAN verbinden.
     * @param config Konfiguration.
     */
    void startClient(ConfigManager& config);
};
