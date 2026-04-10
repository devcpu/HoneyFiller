/**
 * @file SystemInfo.h
 * @brief System information (version, chip, heap, uptime, etc.).
 *
 * Collects and formats all system information for the
 * system info page in the web interface. No dedicated task —
 * called on-demand by the WebServer.
 */

#pragma once

#include <ArduinoJson.h>

/**
 * @class SystemInfo
 * @brief Provides system information as JSON.
 */
class SystemInfo {
public:
    /**
     * @brief Serialize all system information as JSON.
     * @param doc JsonDocument to populate.
     */
    void toJson(JsonDocument& doc) const;

    /** @brief Firmware version (Git tag). */
    const char* getVersion() const;

    /** @brief Build timestamp. */
    const char* getBuildDate() const;

    /** @brief Git commit hash. */
    const char* getGitHash() const;

    /** @brief Free heap in bytes. */
    uint32_t getFreeHeap() const;

    /** @brief Minimum free heap since boot. */
    uint32_t getMinFreeHeap() const;

    /** @brief Heap fragmentation in percent. */
    uint8_t getHeapFragmentation() const;

    /** @brief Uptime in seconds. */
    uint32_t getUptimeSeconds() const;
};
