/**
 * @file OtaManager.h
 * @brief Firmware OTA-Update mit automatischem Rollback.
 *
 * Verarbeitet chunked Firmware-Uploads via WebServer. Nach einem
 * erfolgreichen Update und Neustart laeuft ein 30-Sekunden-Timer.
 * Wird confirmBoot() aufgerufen (System stabil), wird die neue
 * Partition als gueltig markiert. Andernfalls bootet der ESP32
 * automatisch zur vorherigen Firmware zurueck.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <cstdint>
#include <cstddef>

/**
 * @class OtaManager
 * @brief Firmware-Update Manager mit Rollback-Schutz.
 */
class OtaManager {
public:
    /**
     * @brief OTA initialisieren und ggf. Rollback-Timer starten.
     *
     * Wenn der ESP32 gerade von einer neuen Firmware gestartet ist
     * (OTA pending validation), wird der 30s-Timer gestartet.
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Boot bestaetigen — neue Firmware als gueltig markieren.
     *
     * Muss innerhalb von 30 Sekunden nach Boot aufgerufen werden,
     * sonst erfolgt automatischer Rollback.
     */
    void confirmBoot();

    /**
     * @brief Firmware-Chunk verarbeiten (von WebServer Upload-Handler).
     * @param data Chunk-Daten.
     * @param len Laenge des Chunks.
     * @param index Byte-Offset im Gesamtupload.
     * @param total Gesamtgroesse des Uploads.
     * @param isFinal true wenn dies der letzte Chunk ist.
     * @return true bei Erfolg, false bei Fehler.
     */
    bool handleChunk(uint8_t* data, size_t len, size_t index,
                     size_t total, bool isFinal);

    /** @brief Ist gerade ein Update aktiv? */
    bool isUpdateInProgress() const { return updateInProgress_; }

    /** @brief Upload-Fortschritt (0.0 - 1.0). */
    float getProgress() const;

    /** @brief Letzter Fehlertext. */
    const char* getLastError() const { return errorMsg_; }

private:
    /**
     * @brief Rollback-Timer Callback.
     * @param xTimer Timer-Handle.
     */
    static void rollbackCallback(TimerHandle_t xTimer);

    bool updateInProgress_ = false;     ///< Update laeuft
    size_t totalSize_ = 0;              ///< Gesamtgroesse des Uploads
    size_t written_ = 0;                ///< Bereits geschriebene Bytes
    char errorMsg_[64] = {};            ///< Letzter Fehlertext
    TimerHandle_t rollbackTimer_ = nullptr;  ///< 30s Rollback-Timer
    bool bootConfirmed_ = false;        ///< Boot wurde bestaetigt
};
