/**
 * @file Scale.cpp
 * @brief Implementation of the HX711-based scale class.
 */

#include "Scale.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

Scale::Scale(ConfigManager& config)
    : hx711_(PIN_HX711_DOUT, PIN_HX711_SCK)
    , config_(config)
    , currentWeight_(0.0f)
    , stable_(false)
    , ready_(false)
    , lastStableWeight_(0.0f)
    , stableStartMs_(0)
    , tareRequested_(false)
    , saveTareAfterComplete_(false)
    , calibrateRequested_(false)
    , calibrateKnownWeight_(0.0f) {
}

bool Scale::begin() {
    dataMutex_ = xSemaphoreCreateMutexStatic(&dataMutexBuf_);

    hx711_.begin();

    // Skip startup tare if calibration has been saved — restores zero point from NVS
    bool hasSavedCal = (config_.getCalibrationFactor() != 1.0f
                        && config_.getTareOffset() != 0);
    hx711_.start(DEFAULT_HX711_INIT_MS, !hasSavedCal);

    if (hx711_.getTareTimeoutFlag()) {
        log_e("HX711 tare timeout");
        return false;
    }

    loadCalibration();

    ready_ = true;
    log_i("Scale initialized, cal factor: %.2f", hx711_.getCalFactor());
    return true;
}

void Scale::taskLoop() {
    if (!ready_) {
        vTaskDelay(pdMS_TO_TICKS(100));
        return;
    }

    // Process asynchronous tare request (only from user calibration)
    if (tareRequested_) {
        hx711_.tareNoDelay();
        tareRequested_ = false;
    }

    // Process asynchronous calibration request
    if (calibrateRequested_) {
        hx711_.refreshDataSet();
        float newCalFactor = hx711_.getNewCalibration(calibrateKnownWeight_);
        hx711_.setCalFactor(newCalFactor);
        log_i("New calibration factor: %.2f", newCalFactor);
        calibrateRequested_ = false;
    }

    // Non-blocking update: check if new data from HX711 is available
    if (hx711_.update()) {
        float smoothed = hx711_.getData();

        // Stability detection
        float diff = fabsf(smoothed - lastStableWeight_);
        uint32_t now = millis();

        if (diff > DEFAULT_SCALE_STABLE_TOL) {
            lastStableWeight_ = smoothed;
            stableStartMs_ = now;
        }

        bool currentlyStable = (now - stableStartMs_) >= DEFAULT_SCALE_STABLE_MS;

        // Thread-safe update
        if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
            currentWeight_ = smoothed;
            stable_ = currentlyStable;
            xSemaphoreGive(dataMutex_);
        }
    }

    // Check tare status (non-blocking)
    if (hx711_.getTareStatus()) {
        log_i("Tare complete");
        if (saveTareAfterComplete_) {
            saveCalibration();
            saveTareAfterComplete_ = false;
        }
    }

    // ~80 Hz sampling rate (12.5ms cycle)
    vTaskDelay(pdMS_TO_TICKS(12));
}

float Scale::getWeightGrams() const {
    float w = 0.0f;
    if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        w = currentWeight_;
        xSemaphoreGive(dataMutex_);
    } else {
        log_w("Scale: mutex timeout in getWeightGrams()");
    }
    return w;
}

bool Scale::isStable() const {
    bool s = false;
    if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        s = stable_;
        xSemaphoreGive(dataMutex_);
    } else {
        log_w("Scale: mutex timeout in isStable()");
    }
    return s;
}

bool Scale::isReady() const {
    return ready_;
}

void Scale::tare(bool saveAfter) {
    // Calibration tare only — call exclusively via 't' command or web API.
    // Sets HX711 zero point and optionally saves to NVS.
    saveTareAfterComplete_ = saveAfter;
    tareRequested_ = true;
}

void Scale::calibrate(float knownWeightG) {
    calibrateKnownWeight_ = knownWeightG;
    calibrateRequested_ = true;
}

void Scale::saveCalibration() {
    float factor = hx711_.getCalFactor();
    long offset = hx711_.getTareOffset();
    config_.setCalibrationFactor(factor);
    config_.setTareOffset(offset);
    log_i("Calibration saved: factor=%.2f, offset=%ld", factor, offset);
}

void Scale::loadCalibration() {
    float factor = config_.getCalibrationFactor();
    long offset = config_.getTareOffset();

    if (factor != 0.0f && factor != 1.0f) {
        hx711_.setCalFactor(factor);
        log_i("Cal factor loaded: %.2f", factor);
    }
    if (offset != 0) {
        hx711_.setTareOffset(offset);
        log_i("Tare offset loaded: %ld", offset);
    }
}

float Scale::getCalibrationFactor() {
    return hx711_.getCalFactor();
}

void Scale::setCalibrationFactor(float factor) {
    hx711_.setCalFactor(factor);
}
