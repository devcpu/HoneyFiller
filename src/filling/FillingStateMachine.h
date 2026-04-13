/**
 * @file FillingStateMachine.h
 * @brief Core state machine for the filling process.
 *
 * Orchestrates scale, servo, SmartFilling, and safety into a
 * complete filling cycle. Supports manual and automatic modes.
 * Runs as FillingTask on Core 1 at 50 Hz.
 *
 * State flow:
 * IDLE -> GLASS_DETECTED -> TARING -> FILLING_MAIN -> FILLING_FINE
 *      -> CLOSING -> COOLDOWN -> COMPLETE -> GLASS_REMOVED -> IDLE
 *
 * PANIC can be reached from any state.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/event_groups.h>

#include "FillingTypes.h"
#include "SmartFilling.h"
#include "scale/Scale.h"
#include "servo/ValveServo.h"
#include "safety/SafetyManager.h"
#include "config/ConfigManager.h"
#include "output/LedController.h"
#include "output/BuzzerController.h"

/**
 * @class FillingStateMachine
 * @brief Filling state machine with adaptive cutoff learning.
 *
 * Usage:
 * @code
 *   FillingStateMachine fsm(scale, servo, smart, safety, config, leds, buzzer);
 *   fsm.begin();
 *   // In FillingTask:
 *   fsm.taskLoop();
 *   // Set mode:
 *   fsm.setMode(OperatingMode::AUTOMATIC);
 * @endcode
 */
class FillingStateMachine {
public:
    /**
     * @brief Constructor.
     * @param scale Reference to the scale.
     * @param servo Reference to the servo.
     * @param smart Reference to the SmartFilling algorithm.
     * @param safety Reference to the SafetyManager.
     * @param config Reference to the ConfigManager.
     * @param leds Reference to the LedController.
     * @param buzzer Reference to the BuzzerController.
     */
    FillingStateMachine(Scale& scale, ValveServo& servo, SmartFilling& smart,
                        SafetyManager& safety, ConfigManager& config,
                        LedController& leds, BuzzerController& buzzer);

    /**
     * @brief Initialization (create queue, set initial state).
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Main loop for the FillingTask (50 Hz).
     */
    void taskLoop();

    /**
     * @brief Current state.
     * @return FillingState.
     */
    FillingState getState() const;

    /**
     * @brief Current operating mode.
     * @return OperatingMode.
     */
    OperatingMode getMode() const { return mode_; }

    /**
     * @brief Set operating mode.
     * @param mode New mode (STOPPED, MANUAL, AUTOMATIC).
     */
    void setMode(OperatingMode mode);

    // --- Manual control ---

    /** @brief Open valve (main filling) in manual mode. */
    void manualOpen();

    /** @brief Switch valve to fine filling in manual mode. */
    void manualFine();

    /** @brief Close valve in manual mode. */
    void manualClose();

    /** @brief Manually "book" the current jar (enqueue into ResultQueue). */
    void manualBook();

    /**
     * @brief Expert mode: adjust learned fill and fine fill angles by a delta.
     *
     * Updates SmartFilling learned angles immediately (next jar) and moves
     * the servo right away if a fill is currently in progress.
     * @param mainDelta  Delta for main fill angle in degrees (e.g. +5 or -5).
     * @param fineDelta  Delta for fine fill angle in degrees.
     */
    void expertAdjustAngles(int mainDelta, int fineDelta);

    // --- Status queries ---

    /** @brief Number of successfully filled jars. */
    uint32_t getJarCount() const { return jarCount_; }

    /** @brief Last filling result. */
    const FillingResult& getLastResult() const { return lastResult_; }

    /** @brief Queue for completed fillings (consumer: CommsTask). */
    QueueHandle_t getResultQueue() const { return resultQueue_; }

    /** @brief Current filling progress (0.0 - 1.0). */
    float getProgress() const;

    /** @brief Current net weight (honey without jar). */
    float getNetWeight() const;

    /**
     * @brief Set boot epoch for session identification in fill reports.
     * @param ts Unix epoch at boot from NTP, 0 if unavailable.
     */
    void setBootEpoch(uint32_t ts) { bootEpoch_ = ts; }

private:
    // --- State handlers ---
    void processIdle();
    void processGlassDetected();
    void processTaring();
    void processFillingMain();
    void processFillingFine();
    void processClosing();
    void processCooldown();
    void processComplete();
    void processGlassRemoved();
    void processPanic();

    /**
     * @brief State transition with logging.
     * @param newState New state.
     */
    void transitionTo(FillingState newState);

    /**
     * @brief Check whether a jar is present on the scale.
     * @return true if weight is within the empty jar range.
     */
    bool isGlassPresent() const;

    /**
     * @brief Assemble FillingResult and enqueue it.
     */
    void publishResult();

    // --- Module references ---
    Scale& scale_;
    ValveServo& servo_;
    SmartFilling& smart_;
    SafetyManager& safety_;
    ConfigManager& config_;
    LedController& leds_;
    BuzzerController& buzzer_;

    // --- State ---
    volatile FillingState state_;
    OperatingMode mode_;
    uint32_t stateEntryMs_;         ///< Timestamp of the last state transition
    uint32_t fillStartMs_;          ///< Timestamp of main filling start

    // --- Filling data ---
    float weightAtClose_;           ///< Weight at valve closure
    float cutoffWeight_;            ///< Calculated cutoff weight
    int currentFillAngle_;          ///< Current fill angle
    int flowReadingCount_;          ///< Number of flow readings since valve opening
    uint32_t lastAngleAdjustMs_;    ///< Last timestamp of ±5° angle adjustment (feedback loop)

    // --- Results ---
    uint32_t jarCount_;
    uint32_t bootEpoch_;             ///< Unix epoch at boot (NTP), 0 if unavailable
    FillingResult lastResult_;
    QueueHandle_t resultQueue_;
    StaticQueue_t resultQueueBuf_;                                    ///< Static buffer for resultQueue_
    uint8_t resultQueueStorage_[8 * sizeof(FillingResult)] = {};      ///< Static storage for resultQueue_ items

    // --- Manual commands (atomic flags) ---
    volatile bool cmdOpen_;
    volatile bool cmdFine_;
    volatile bool cmdClose_;
    volatile bool cmdBook_;

    // --- Entry-action flags ---
    bool fineEntered_ = false;
    bool completeSignaled_ = false;
    bool emergencyHandled_ = false;       ///< Emergency angle reduction already fired (one-shot)

    // --- Weight tracking ---
    float glassWeight_ = 0.0f;           ///< Physical glass weight recorded in processTaring() — net weight zero point
    uint32_t fineStartMs_ = 0;          ///< Timestamp when FILLING_FINE was entered — used to measure fine fill duration

    // --- Active angle profile for the current fill ---
    AngleProfile currentFillAngles_;      ///< Loaded from SmartFilling after tare; updated at 20%
};
