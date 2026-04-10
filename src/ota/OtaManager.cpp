/**
 * @file OtaManager.cpp
 * @brief Implementierung des OTA-Update Managers.
 */

#include "OtaManager.h"
#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <cstring>

bool OtaManager::begin() {
    // Rollback-Timer erstellen
    rollbackTimer_ = xTimerCreate(
        "OtaRollback",
        pdMS_TO_TICKS(30000),  // 30 Sekunden
        pdFALSE,               // Einmalig
        this,
        rollbackCallback
    );

    // Pruefen ob wir von einem OTA-Update gestartet sind
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t otaState;

    if (esp_ota_get_state_partition(running, &otaState) == ESP_OK) {
        if (otaState == ESP_OTA_IMG_PENDING_VERIFY) {
            // Neue Firmware — Rollback-Timer starten
            log_w("OTA: Neue Firmware, 30s Rollback-Timer gestartet");
            if (rollbackTimer_) {
                xTimerStart(rollbackTimer_, 0);
            }
        } else {
            // Bereits validierte Firmware
            bootConfirmed_ = true;
        }
    } else {
        // Kein OTA-Status — Factory-Partition oder Erstinstallation
        bootConfirmed_ = true;
    }

    log_i("OtaManager initialized (confirmed=%d)", bootConfirmed_);
    return true;
}

void OtaManager::confirmBoot() {
    if (bootConfirmed_) return;

    esp_ota_mark_app_valid_cancel_rollback();
    bootConfirmed_ = true;

    if (rollbackTimer_) {
        xTimerStop(rollbackTimer_, 0);
    }

    log_i("OTA: Boot bestaetigt, Rollback deaktiviert");
}

bool OtaManager::handleChunk(uint8_t* data, size_t len, size_t index,
                              size_t total, bool isFinal) {
    // Erster Chunk: Update starten
    if (index == 0) {
        log_i("OTA: Update gestartet, Groesse=%u", total);
        memset(errorMsg_, 0, sizeof(errorMsg_));
        totalSize_ = total;
        written_ = 0;
        updateInProgress_ = true;

        if (!Update.begin(total, U_FLASH)) {
            snprintf(errorMsg_, sizeof(errorMsg_), "Update.begin fehlgeschlagen: %s",
                     Update.errorString());
            log_e("OTA: %s", errorMsg_);
            updateInProgress_ = false;
            return false;
        }
    }

    // Chunk schreiben
    if (Update.write(data, len) != len) {
        snprintf(errorMsg_, sizeof(errorMsg_), "Write fehlgeschlagen: %s",
                 Update.errorString());
        log_e("OTA: %s", errorMsg_);
        updateInProgress_ = false;
        return false;
    }

    written_ += len;

    // Letzter Chunk: Update abschliessen
    if (isFinal) {
        if (Update.end(true)) {
            log_i("OTA: Update erfolgreich, %u bytes geschrieben", written_);
            updateInProgress_ = false;
            return true;
        } else {
            snprintf(errorMsg_, sizeof(errorMsg_), "Update.end fehlgeschlagen: %s",
                     Update.errorString());
            log_e("OTA: %s", errorMsg_);
            updateInProgress_ = false;
            return false;
        }
    }

    return true;
}

float OtaManager::getProgress() const {
    if (totalSize_ == 0) return 0.0f;
    return static_cast<float>(written_) / static_cast<float>(totalSize_);
}

void OtaManager::rollbackCallback(TimerHandle_t xTimer) {
    (void)xTimer;
    log_e("OTA: Rollback-Timer abgelaufen — Neustart zur vorherigen Firmware");
    esp_restart();
}
