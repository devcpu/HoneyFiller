/**
 * @file OtaManager.cpp
 * @brief Implementation of the OTA update manager.
 */

#include "OtaManager.h"
#include "config_defaults.h"
#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <cstring>

bool OtaManager::begin() {
    // Create rollback timer (static allocation)
    rollbackTimer_ = xTimerCreateStatic(
        "OtaRollback",
        pdMS_TO_TICKS(DEFAULT_OTA_ROLLBACK_MS),
        pdFALSE,               // One-shot
        this,
        rollbackCallback,
        &rollbackTimerBuf_
    );

    // Check if we booted from an OTA update
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t otaState;

    if (esp_ota_get_state_partition(running, &otaState) == ESP_OK) {
        if (otaState == ESP_OTA_IMG_PENDING_VERIFY) {
            // New firmware — start rollback timer
            log_w("OTA: New firmware, 30s rollback timer started");
            if (rollbackTimer_) {
                xTimerStart(rollbackTimer_, 0);
            }
        } else {
            // Already validated firmware
            bootConfirmed_ = true;
        }
    } else {
        // No OTA state — factory partition or first installation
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

    log_i("OTA: Boot confirmed, rollback disabled");
}

bool OtaManager::handleChunk(uint8_t* data, size_t len, size_t index,
                              size_t total, bool isFinal) {
    // First chunk: start update
    if (index == 0) {
        log_i("OTA: Update started, size=%u", total);
        memset(errorMsg_, 0, sizeof(errorMsg_));
        totalSize_ = total;
        written_ = 0;
        updateInProgress_ = true;

        if (!Update.begin(total, U_FLASH)) {
            snprintf(errorMsg_, sizeof(errorMsg_), "Update.begin failed: %s",
                     Update.errorString());
            log_e("OTA: %s", errorMsg_);
            updateInProgress_ = false;
            return false;
        }
    }

    // Write chunk
    if (Update.write(data, len) != len) {
        snprintf(errorMsg_, sizeof(errorMsg_), "Write failed: %s",
                 Update.errorString());
        log_e("OTA: %s", errorMsg_);
        updateInProgress_ = false;
        return false;
    }

    written_ += len;

    // Last chunk: finalize update
    if (isFinal) {
        if (Update.end(true)) {
            log_i("OTA: Update successful, %u bytes written", written_);
            updateInProgress_ = false;
            return true;
        } else {
            snprintf(errorMsg_, sizeof(errorMsg_), "Update.end failed: %s",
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
    log_e("OTA: Rollback timer expired — restarting to previous firmware");
    esp_restart();
}
