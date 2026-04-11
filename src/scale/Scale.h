/**
 * @file Scale.h
 * @brief HX711-based scale abstraction.
 *
 * Encapsulates the HX711_ADC driver and provides thread-safe weight queries,
 * calibration, tare, and stability detection. Runs as a dedicated
 * FreeRTOS task (ScaleTask) on Core 1 at 80 Hz.
 *
 * ### Weight architecture
 *
 * getWeightGrams() always returns the real physical weight — the HX711 reading
 * after calibration factor and the ONE calibration tare (stored in NVS).
 * tare() is ONLY called during user calibration ('t' command, web API).
 * NEVER called automatically during filling or glass removal.
 *
 * Net honey weight (= filling progress) is computed in FillingStateMachine
 * as: getWeightGrams() - glassWeight_, where glassWeight_ is recorded once
 * per jar in processTaring(). No HX711 side effects.
 */

#pragma once

#include <HX711_ADC.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config/ConfigManager.h"

/**
 * @class Scale
 * @brief Thread-safe scale class for the HX711 load cell.
 *
 * The ScaleTask calls taskLoop(), which polls the HX711 non-blocking.
 * All getters (getWeightGrams etc.) are thread-safe via mutex.
 */
class Scale {
public:
    /**
     * @brief Constructor.
     * @param config Reference to the ConfigManager for persistent calibration.
     */
    explicit Scale(ConfigManager& config);

    /**
     * @brief Initialize the HX711 and load calibration from NVS.
     * @return true if HX711 is ready, false on error.
     */
    bool begin();

    /**
     * @brief Main loop for the ScaleTask. Polls the HX711 non-blocking.
     *
     * Must be called in an infinite loop from the FreeRTOS task.
     */
    void taskLoop();

    /**
     * @brief Physical weight in grams (thread-safe).
     *
     * Returns the HX711 reading after calibration factor and calibration tare.
     * This is the real physical weight at all times:
     * - ~0g: empty scale
     * - ~222g: empty jar on scale
     * - ~722g: jar filled with 500g honey
     *
     * This value is NEVER shifted by fill-tare or auto-tare operations.
     * @return Physical weight in grams.
     */
    float getWeightGrams() const;

    /**
     * @brief Check whether the scale is stable.
     *
     * Stability is determined internally using DEFAULT_SCALE_STABLE_TOL.
     * @return true if weight has been within tolerance for DEFAULT_SCALE_STABLE_MS.
     */
    bool isStable() const;

    /**
     * @brief Check whether the HX711 is operational.
     * @return true if initialized and data is available.
     */
    bool isReady() const;

    /**
     * @brief Calibration tare — sets current weight as zero point and saves to NVS.
     *
     * Call ONLY during user-initiated calibration (serial 't', web API).
     * NEVER call automatically during filling or glass removal.
     * @param saveAfter If true, persist tare offset to NVS once complete.
     */
    void tare(bool saveAfter = false);

    /**
     * @brief Calibrate with a known weight (step 2).
     * @param knownWeightG Weight of the calibration weight in grams.
     */
    void calibrate(float knownWeightG);

    /**
     * @brief Save calibration data to NVS.
     */
    void saveCalibration();

    /**
     * @brief Load calibration data from NVS.
     */
    void loadCalibration();

    /**
     * @brief Read the calibration factor.
     * @return Current calibration factor.
     */
    float getCalibrationFactor();

    /**
     * @brief Set the calibration factor (e.g. after loading from NVS).
     * @param factor New calibration factor.
     */
    void setCalibrationFactor(float factor);

private:
    HX711_ADC hx711_;               ///< HX711_ADC driver instance
    ConfigManager& config_;         ///< Reference to ConfigManager
    mutable SemaphoreHandle_t dataMutex_;  ///< Mutex for thread-safe access
    StaticSemaphore_t dataMutexBuf_;       ///< Static buffer for dataMutex_

    float currentWeight_;           ///< Smoothed physical weight (behind mutex)
    bool stable_;                   ///< Stability flag
    bool ready_;                    ///< HX711 operational

    float lastStableWeight_;        ///< Last stable weight
    uint32_t stableStartMs_;        ///< Timestamp since weight became stable
    bool tareRequested_;            ///< Flag for asynchronous tare
    bool saveTareAfterComplete_;    ///< If true, persist tare offset to NVS after tare
    bool calibrateRequested_;       ///< Flag for asynchronous calibration
    float calibrateKnownWeight_;    ///< Known weight for calibration
};
