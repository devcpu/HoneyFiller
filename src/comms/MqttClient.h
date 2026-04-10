/**
 * @file MqttClient.h
 * @brief Non-blocking MQTT-Client fuer Jar-Reporting.
 *
 * Veroeffentlicht das Ergebnis jeder abgeschlossenen Fuellung
 * als JSON auf dem konfigurierten MQTT-Topic. Unterstuetzt TLS
 * via WiFiClientSecure. Ausfall blockiert nicht — es wird nur
 * eine Fehlermeldung fuer die WebUI bereitgestellt.
 */

#pragma once

#include <PubSubClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "config/ConfigManager.h"
#include "filling/FillingTypes.h"

/**
 * @class MqttClient
 * @brief MQTT-Publisher fuer Fuell-Ergebnisse.
 */
class MqttClient {
public:
    /**
     * @brief Konstruktor.
     * @param config Referenz auf ConfigManager.
     */
    explicit MqttClient(ConfigManager& config);

    /**
     * @brief MQTT-Verbindung initialisieren (falls aktiviert).
     * @return true wenn MQTT deaktiviert oder Verbindung hergestellt.
     */
    bool begin();

    /**
     * @brief Verbindungsstatus pruefen.
     * @return true wenn verbunden.
     */
    bool isConnected();

    /**
     * @brief MQTT-Loop und ggf. Reconnect ausfuehren.
     *
     * Muss periodisch aufgerufen werden (aus CommsTask).
     */
    void loop();

    /**
     * @brief Fuell-Ergebnis als JSON publizieren.
     * @param result Das zu publizierende Ergebnis.
     * @return true bei Erfolg.
     */
    bool publish(const FillingResult& result);

    /**
     * @brief Letzter Fehlertext.
     * @return Fehlerstring oder leerer String.
     */
    const char* getLastError() const { return errorMsg_; }

    /**
     * @brief Fehlertext loeschen.
     */
    void clearError() { errorMsg_[0] = '\0'; }

private:
    /**
     * @brief Verbindung herstellen oder wiederherstellen.
     * @return true bei Erfolg.
     */
    bool reconnect();

    /**
     * @brief FillingResult als JSON in Buffer serialisieren.
     * @param result Ergebnis.
     * @param buf Zielbuffer.
     * @param bufLen Buffer-Laenge.
     * @return Laenge des serialisierten JSON.
     */
    int formatJson(const FillingResult& result, char* buf, size_t bufLen);

    ConfigManager& config_;         ///< Konfiguration
    WiFiClient wifiClient_;         ///< TCP-Client (unverschluesselt)
    WiFiClientSecure secureClient_; ///< TLS-Client
    PubSubClient mqttClient_;       ///< MQTT-Client
    char errorMsg_[64];             ///< Letzter Fehler
    char jsonBuf_[512];             ///< Pre-allokierter JSON-Buffer
    uint32_t lastReconnectMs_;      ///< Letzer Reconnect-Versuch
    bool enabled_;                  ///< MQTT in Config aktiviert?
};
