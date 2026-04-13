/**
 * @file SmartFilling.h
 * @brief Adaptive filling algorithm with drip learning and flow characterization.
 *
 * SmartFilling is the "brain" of the automatic filling process:
 * - Learns the post-closure drip via Exponential Moving Average (EMA)
 * - Provides emergency check for dangerously fast flow
 * - Persists empirically learned angles across jar fills within a session
 *
 * Not executed as a separate task, but called synchronously
 * by the FillingStateMachine.
 *
 * ### Angle control (empirical feedback, NOT mathematical extrapolation)
 *
 * Disc valve flow is NOT proportional to angle (nonlinear, at least 2 inflection
 * points). The FSM uses a ±5° feedback loop every 2s:
 *
 *   Phase 1 (<20% fill): increase only if flow < 0.5 g/s (thick honey start)
 *   Phase 2 (>=20% fill): ±5° to stay below targetFlow = targetWeight / 15s
 *   Fine fill: ±5° targeting targetFlow / 3
 *
 * At the end of each jar, the actual working angles are saved empirically
 * (mainAngle = angle when fine fill started, fineAngle = angle at close).
 * The next jar starts at the saved angles and the feedback loop takes over.
 */

#pragma once

#include "FillingTypes.h"
#include "config/ConfigManager.h"
#include <cstdint>

/**
 * @class SmartFilling
 * @brief Adaptive filling system with drip learning and flow characterization.
 *
 * Usage:
 * @code
 *   SmartFilling smart(config);
 *   // After valve opening:
 *   smart.recordFlowSample(weight, elapsedMs);
 *   if (smart.isFlowTooFast(filledPct, elapsedMs, readings)) { ... }
 *   // At 20% fill:
 *   if (smart.hasLearnedAngles()) currentAngles = smart.getLearnedAngles();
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

    // -------------------------------------------------------------------------
    // Drip learning
    // -------------------------------------------------------------------------

    /**
     * @brief Record drip amount after a filling (EMA update).
     *
     * Called after the 3s cooldown has elapsed and the final weight
     * has been determined.
     * @param dripAmountG Drip amount in grams (finalWeight - weightAtClose).
     */
    void recordDrip(float dripAmountG);

    /**
     * @brief Predicted drip amount in grams.
     * @return EMA-smoothed drip value, or DEFAULT_INITIAL_DRIP_G on first jar.
     */
    float getPredictedDripG() const;

    /**
     * @brief Calculate cutoff weight (when to close the valve).
     * @param targetWeight Target weight in grams.
     * @return Weight at which the valve should be closed.
     */
    float getCutoffWeight(float targetWeight) const;

    // -------------------------------------------------------------------------
    // Flow samples
    // -------------------------------------------------------------------------

    /**
     * @brief Record a flow sample during filling.
     *
     * Called after each stable weight measurement following valve opening.
     * @param weightG Current net weight in grams.
     * @param elapsedMs Milliseconds since valve opening.
     */
    void recordFlowSample(float weightG, uint32_t elapsedMs);

    /**
     * @brief Current flow rate in g/s using the last DEFAULT_FLOW_WINDOW_SIZE samples.
     * @return Flow rate in g/s, or 0 if insufficient data.
     */
    float getCurrentFlowRate() const;

    /**
     * @brief Number of recorded flow samples.
     * @return Sample count (0 to MAX_FLOW_SAMPLES).
     */
    int getFlowSampleCount() const { return flowSampleCount_; }

    // -------------------------------------------------------------------------
    // Angle learning
    // -------------------------------------------------------------------------

    /**
     * @brief Save an AngleProfile as learned angles for subsequent jars.
     * @param profile Profile calculated from characterization.
     */
    void saveAngles(const AngleProfile& profile);

    /**
     * @brief Calculate the fine fill switch threshold.
     *
     * Uses the larger of an absolute buffer (DEFAULT_FINE_FILL_BUFFER_G)
     * or a relative buffer (DEFAULT_FINE_FILL_BUFFER_PCT of targetWeight).
     * This ensures early fine fill entry for both small and large jars.
     *
     * @param targetWeight Target fill weight in grams.
     * @return Weight at which to switch from main fill to fine fill.
     */
    static float calcFineThreshold(float targetWeight);

    /**
     * @brief Whether learned angles are available from a previous jar.
     * @return true if at least one characterization has been saved.
     */
    bool hasLearnedAngles() const { return learnedAngles_.valid; }

    /**
     * @brief Access the learned angle profile.
     * @return Reference to the current learned AngleProfile.
     */
    const AngleProfile& getLearnedAngles() const { return learnedAngles_; }

    // -------------------------------------------------------------------------
    // Safety
    // -------------------------------------------------------------------------

    /**
     * @brief Check if flow is dangerously fast (> 5× expected rate).
     *
     * When triggered, the caller should reduce the servo angle rather than
     * jumping to fine filling. Guard against re-entry with a one-shot flag.
     *
     * @param filledPct Current fill percentage (0.0 – 1.0).
     * @param elapsedMs Milliseconds since valve opening.
     * @param readingCount Number of weight readings so far.
     * @return true if the main angle should be reduced immediately.
     */
    bool isFlowTooFast(float filledPct, uint32_t elapsedMs, int readingCount) const;

    // -------------------------------------------------------------------------
    // Reset
    // -------------------------------------------------------------------------

    /**
     * @brief Reset per-jar state (flow samples).
     *
     * Drip learning and learned angles are intentionally NOT reset — they
     * survive across jar fills within a session.
     */
    void reset();

private:
    ConfigManager& config_;           ///< Reference to configuration

    // --- Drip learning (direct, no EMA) ---
    float dripLast_;                  ///< Last measured drip — used directly as next cutoff offset
    bool dripInitialized_;            ///< True after first real drip measurement

    // --- Flow samples ---
    static constexpr int MAX_FLOW_SAMPLES = 16;

    struct FlowSample {
        float weightG;                ///< Net weight at this point in time
        uint32_t elapsedMs;           ///< ms since valve opening
    };

    FlowSample flowSamples_[MAX_FLOW_SAMPLES];  ///< Ring buffer
    int flowSampleCount_;             ///< Number of recorded samples

    // --- Learned angles (persist across jars) ---
    AngleProfile learnedAngles_;      ///< Calculated from last characterization

    /**
     * @brief Clamp drip value to configured [MIN_G, MAX_G] range.
     * @param drip Raw drip value.
     * @return Clamped drip value.
     */
    float clampDrip(float drip) const;
};
