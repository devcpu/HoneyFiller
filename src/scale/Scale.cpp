/**
 * @file Scale.cpp
 * @brief Implementierung der HX711-basierten Waagen-Klasse.
 */

#include "Scale.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

Scale::Scale(ConfigManager& config)
    : hx711_(PIN_HX711_DOUT, PIN_HX711_SCK)
    , config_(config)
    , dataMutex_(nullptr)
    , currentWeight_(0.0f)
    , rawWeight_(0.0f)
    , stable_(false)
    , ready_(false)
    , lastStableWeight_(0.0f)
    , stableStartMs_(0)
    , tareRequested_(false)
    , calibrateRequested_(false)
    , calibrateKnownWeight_(0.0f) {
}

bool Scale::begin() {
    dataMutex_ = xSemaphoreCreateMutex();
    if (!dataMutex_) {
        return false;
    }

    hx711_.begin();
    hx711_.start(2000, true);  // 2 Sekunden Stabilisierung, Tara

    if (hx711_.getTareTimeoutFlag()) {
        log_e("HX711 Tara Timeout");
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

    // Asynchrone Tara-Anfrage verarbeiten
    if (tareRequested_) {
        hx711_.tareNoDelay();
        tareRequested_ = false;
    }

    // Asynchrone Kalibrierung verarbeiten
    if (calibrateRequested_) {
        hx711_.refreshDataSet();
        float newCalFactor = hx711_.getNewCalibration(calibrateKnownWeight_);
        hx711_.setCalFactor(newCalFactor);
        log_i("New calibration factor: %.2f", newCalFactor);
        calibrateRequested_ = false;
    }

    // Non-blocking Update: prueft ob neue Daten vom HX711 verfuegbar
    if (hx711_.update()) {
        float smoothed = hx711_.getData();
        float raw = hx711_.getData();  // HX711_ADC gibt immer den letzten Wert

        // Stabilitaetserkennung
        float diff = fabsf(smoothed - lastStableWeight_);
        uint32_t now = millis();

        if (diff > DEFAULT_SCALE_STABLE_TOL) {
            // Gewicht hat sich geaendert
            lastStableWeight_ = smoothed;
            stableStartMs_ = now;
        }

        bool currentlyStable = (now - stableStartMs_) >= DEFAULT_SCALE_STABLE_MS;

        // Thread-sicheres Update
        if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
            currentWeight_ = smoothed;
            rawWeight_ = raw;
            stable_ = currentlyStable;
            xSemaphoreGive(dataMutex_);
        }
    }

    // Tara-Zustand pruefen (non-blocking)
    if (hx711_.getTareStatus()) {
        log_i("Tare complete");
    }

    // ~80 Hz Abtastrate (12.5ms Zyklus)
    vTaskDelay(pdMS_TO_TICKS(12));
}

float Scale::getWeightGrams() const {
    float w = 0.0f;
    if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        w = currentWeight_;
        xSemaphoreGive(dataMutex_);
    }
    return w;
}

float Scale::getRawWeightGrams() const {
    float w = 0.0f;
    if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        w = rawWeight_;
        xSemaphoreGive(dataMutex_);
    }
    return w;
}

bool Scale::isStable(float toleranceG) const {
    (void)toleranceG;  // Toleranz wird in taskLoop via DEFAULT_SCALE_STABLE_TOL verwendet
    bool s = false;
    if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        s = stable_;
        xSemaphoreGive(dataMutex_);
    }
    return s;
}

bool Scale::isReady() const {
    return ready_;
}

void Scale::tare() {
    tareRequested_ = true;
}

void Scale::calibrate(float knownWeightG) {
    calibrateKnownWeight_ = knownWeightG;
    calibrateRequested_ = true;
}

void Scale::saveCalibration() {
    float factor = hx711_.getCalFactor();
    config_.setCalibrationFactor(factor);
    log_i("Calibration saved: %.2f", factor);
}

void Scale::loadCalibration() {
    float factor = config_.getCalibrationFactor();
    if (factor != 0.0f && factor != 1.0f) {
        hx711_.setCalFactor(factor);
        log_i("Calibration loaded: %.2f", factor);
    }
}

float Scale::getCalibrationFactor() {
    return hx711_.getCalFactor();
}

void Scale::setCalibrationFactor(float factor) {
    hx711_.setCalFactor(factor);
}
