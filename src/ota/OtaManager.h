/**
 * @file OtaManager.h
 * @brief Firmware OTA update with automatic rollback.
 *
 * Processes chunked firmware uploads via WebServer. After a
 * successful update and reboot, a 30-second timer runs.
 * If confirmBoot() is called (system stable), the new
 * partition is marked as valid. Otherwise the ESP32
 * automatically boots back to the previous firmware.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <cstdint>
#include <cstddef>

/**
 * @class OtaManager
 * @brief Firmware update manager with rollback protection.
 */
class OtaManager {
public:
    /**
     * @brief Initialize OTA and start rollback timer if needed.
     *
     * If the ESP32 has just booted from new firmware
     * (OTA pending validation), the 30s timer is started.
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Confirm boot — mark new firmware as valid.
     *
     * Must be called within 30 seconds after boot,
     * otherwise automatic rollback occurs.
     */
    void confirmBoot();

    /**
     * @brief Process firmware chunk (from WebServer upload handler).
     * @param data Chunk data.
     * @param len Length of the chunk.
     * @param index Byte offset in the total upload.
     * @param total Total size of the upload.
     * @param isFinal true if this is the last chunk.
     * @return true on success, false on error.
     */
    bool handleChunk(uint8_t* data, size_t len, size_t index,
                     size_t total, bool isFinal);

    /** @brief Is an update currently in progress? */
    bool isUpdateInProgress() const { return updateInProgress_; }

    /** @brief Upload progress (0.0 - 1.0). */
    float getProgress() const;

    /** @brief Last error text. */
    const char* getLastError() const { return errorMsg_; }

private:
    /**
     * @brief Rollback timer callback.
     * @param xTimer Timer handle.
     */
    static void rollbackCallback(TimerHandle_t xTimer);

    bool updateInProgress_ = false;     ///< Update in progress
    size_t totalSize_ = 0;              ///< Total upload size
    size_t written_ = 0;                ///< Bytes written so far
    char errorMsg_[64] = {};            ///< Last error text
    TimerHandle_t rollbackTimer_ = nullptr;  ///< 30s rollback timer
    StaticTimer_t rollbackTimerBuf_;         ///< Static buffer for rollbackTimer_
    bool bootConfirmed_ = false;             ///< Boot has been confirmed
};
