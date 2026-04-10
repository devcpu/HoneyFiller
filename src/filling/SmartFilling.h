/**
 * @file SmartFilling.h
 * @brief Adaptive filling algorithm with drip learning and consistency detection.
 *
 * SmartFilling is the "brain" of the automatic filling process:
 * - Learns the post-closure drip via Exponential Moving Average (EMA)
 * - Detects the honey consistency from the first measurements
 * - Calculates optimal fill angles for ~15s fill time
 * - Provides safety checks (too fast filling -> immediate fine fill)
 *
 * Not executed as a separate task, but called synchronously
 * by the FillingStateMachine.
 */

#pragma once

#include "FillingTypes.h"
#include "config/ConfigManager.h"
#include <cstdint>

/**
 * @class SmartFilling
 * @brief Adaptive filling system with learning capability.
 *
 * Usage:
 * @code
 *   SmartFilling smart(config);
 *   // After valve opening:
 *   smart.recordFlowSample(weight, elapsedMs);
 *   if (smart.shouldEmergencyFine(filledPct, elapsedMs, readings)) { ... }
 *   // After valve closure + 3s cooldown:
 *   smart.recordDrip(dripAmount);
 *   float cutoff = smart.getCutoffWeight(targetWeight);
 * @endcode
 */
class SmartFilling {
public:
    /**
     * @brief Constructor.
     * @param config Reference to ConfigManager.
     */
    explicit SmartFilling(ConfigManager& config);

    /**
     * @brief Record drip amount after a filling (EMA update).
     *
     * Called after the 3s cooldown has elapsed and
     * the final weight has been determined.
     * @param dripAmountG Drip amount in grams (finalWeight - weightAtClose).
     */
    void recordDrip(float dripAmountG);

    /**
     * @brief Predicted drip amount in grams.
     * @return EMA-smoothed drip value.
     */
    float getPredictedDripG() const;

    /**
     * @brief Calculate cutoff weight (when to close the valve).
     * @param targetWeight Target weight in grams.
     * @return Weight at which the valve should be closed.
     */
    float getCutoffWeight(float targetWeight) const;

    /**
     * @brief Record a flow sample during filling.
     *
     * Called after each stable weight measurement following valve opening.
     * @param weightG Current net weight in grams.
     * @param elapsedMs Milliseconds since valve opening.
     */
    void recordFlowSample(float weightG, uint32_t elapsedMs);

    /**
     * @brief Analyze consistency from the collected flow samples.
     * @return Consistency profile with recommended angles and thresholds.
     */
    ConsistencyProfile analyzeConsistency() const;

    /**
     * @brief Reset all learning data (after restart/reset).
     */
    void reset();

    /**
     * @brief Set the current fill angle (for angle-based optimization).
     * @param angle Current servo angle during filling.
     */
    void setCurrentFillAngle(int angle) { currentFillAngle_ = angle; }

    /**
     * @brief Safety check: Switch to fine filling immediately?
     *
     * Checks whether the honey is flowing too fast:
     * - >20% filled after the 3rd measurement
     * - >30% filled after 1 second
     *
     * @param filledPct Current fill percentage (0.0 - 1.0).
     * @param elapsedMs Milliseconds since valve opening.
     * @param readingCount Number of weight readings so far.
     * @return true if fine filling should be activated immediately.
     */
    bool shouldEmergencyFine(float filledPct, uint32_t elapsedMs, int readingCount) const;

    /**
     * @brief Calculate optimal fill angle for the target fill time.
     * @param targetTimeS Desired fill time in seconds (default: 15s).
     * @return Recommended servo angle.
     */
    int suggestFillAngle(float targetTimeS = 15.0f) const;

    /**
     * @brief Recent flow rate in g/s using a sliding window.
     * @param windowSize Number of samples to consider (default: 3).
     * @return Flow rate, or 0 if insufficient data.
     */
    float getRecentFlowRate(int windowSize = 3) const;

    /**
     * @brief Current flow rate in g/s (shorthand for getRecentFlowRate(3)).
     * @return Flow rate, or 0 if insufficient data.
     */
    float getCurrentFlowRate() const;

    /**
     * @brief Number of recorded flow samples.
     * @return Sample count (0 to MAX_FLOW_SAMPLES).
     */
    int getFlowSampleCount() const { return flowSampleCount_; }

    /**
     * @brief Has at least one drip been recorded?
     * @return true if drip data is available.
     */
    bool hasDripData() const { return dripInitialized_; }

private:
    ConfigManager& config_;         ///< Reference to configuration

    // --- Drip learning (EMA) ---
    float dripEma_;                 ///< Exponential Moving Average of the drip
    bool dripInitialized_;          ///< Has the EMA been initialized with real data?

    // --- Flow samples (consistency detection) ---
    static constexpr int MAX_FLOW_SAMPLES = 16;

    struct FlowSample {
        float weightG;              ///< Net weight at this point in time
        uint32_t elapsedMs;         ///< ms since valve opening
    };

    FlowSample flowSamples_[MAX_FLOW_SAMPLES];  ///< Ring buffer
    int flowSampleCount_;           ///< Number of recorded samples
    int currentFillAngle_;          ///< Current angle during measurement

    /**
     * @brief Clamp drip value to a reasonable range.
     * @param drip Raw drip value.
     * @param targetWeight Current target weight.
     * @return Clamped drip value.
     */
    float clampDrip(float drip, float targetWeight) const;
};
