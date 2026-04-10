/**
 * @file ApiClient.h
 * @brief Non-blocking REST-API Client fuer Jar-Reporting.
 *
 * Sendet einen HTTP POST mit dem Fuell-Ergebnis als JSON an den
 * konfigurierten API-Endpoint. Unterstuetzt TLS, Token-Auth und
 * Basic-Auth. Ausfall blockiert nicht — es wird nur eine
 * Fehlermeldung fuer die WebUI bereitgestellt.
 */

#pragma once

#include <HTTPClient.h>
#include "config/ConfigManager.h"
#include "filling/FillingTypes.h"

/**
 * @class ApiClient
 * @brief REST-API Publisher fuer Fuell-Ergebnisse.
 */
class ApiClient {
public:
    /**
     * @brief Konstruktor.
     * @param config Referenz auf ConfigManager.
     */
    explicit ApiClient(ConfigManager& config);

    /**
     * @brief API-Client initialisieren (falls aktiviert).
     * @return true wenn API deaktiviert oder bereit.
     */
    bool begin();

    /**
     * @brief Fuell-Ergebnis per HTTP POST senden.
     * @param result Das zu sendende Ergebnis.
     * @return true bei HTTP 2xx Antwort.
     */
    bool postResult(const FillingResult& result);

    /**
     * @brief Letzter Fehlertext.
     */
    const char* getLastError() const { return errorMsg_; }

    /**
     * @brief Fehlertext loeschen.
     */
    void clearError() { errorMsg_[0] = '\0'; }

private:
    /**
     * @brief Vollstaendige URL zusammenbauen.
     * @param buf Zielbuffer.
     * @param bufLen Buffer-Laenge.
     */
    void buildUrl(char* buf, size_t bufLen);

    /**
     * @brief FillingResult als JSON serialisieren.
     * @param result Ergebnis.
     * @param buf Zielbuffer.
     * @param bufLen Buffer-Laenge.
     * @return Laenge des JSON.
     */
    int formatJson(const FillingResult& result, char* buf, size_t bufLen);

    ConfigManager& config_;     ///< Konfiguration
    char errorMsg_[64];         ///< Letzter Fehler
    char jsonBuf_[512];         ///< Pre-allokierter JSON-Buffer
    char urlBuf_[192];          ///< Pre-allokierter URL-Buffer
    bool enabled_;              ///< API in Config aktiviert?
};
