/**
 * @file SystemInfo.h
 * @brief System-Informationen (Version, Chip, Heap, Uptime etc.).
 *
 * Sammelt und formatiert alle Systeminformationen fuer die
 * System-Info Seite im Webinterface. Kein eigener Task —
 * wird on-demand vom WebServer aufgerufen.
 */

#pragma once

#include <ArduinoJson.h>

/**
 * @class SystemInfo
 * @brief Stellt Systeminformationen als JSON bereit.
 */
class SystemInfo {
public:
    /**
     * @brief Alle Systeminformationen als JSON serialisieren.
     * @param doc JsonDocument zum Befuellen.
     */
    void toJson(JsonDocument& doc) const;

    /** @brief Firmware-Version (Git-Tag). */
    const char* getVersion() const;

    /** @brief Build-Zeitstempel. */
    const char* getBuildDate() const;

    /** @brief Git-Commit-Hash. */
    const char* getGitHash() const;

    /** @brief Freier Heap in Bytes. */
    uint32_t getFreeHeap() const;

    /** @brief Minimal freier Heap seit Boot. */
    uint32_t getMinFreeHeap() const;

    /** @brief Heap-Fragmentierung in Prozent. */
    uint8_t getHeapFragmentation() const;

    /** @brief Uptime in Sekunden. */
    uint32_t getUptimeSeconds() const;
};
