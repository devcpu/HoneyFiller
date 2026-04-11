/**
 * @file SmartFilling.cpp
 * @brief Implementation of the adaptive filling algorithm.
 */

#include "SmartFilling.h"
#include "config_defaults.h"
#include <algorithm>
#include <cmath>
#include <Arduino.h>

SmartFilling::SmartFilling(ConfigManager& config)
    : config_(config)
    , dripEma_(0.0f)
    , dripInitialized_(false)
    , flowSampleCount_(0)
    , learnedAngles_{} {
}

// ============================================================================
// Drip learning
// ============================================================================

void SmartFilling::recordDrip(float dripAmountG) {
    dripAmountG = clampDrip(dripAmountG);

    if (!dripInitialized_) {
        dripEma_ = dripAmountG;
        dripInitialized_ = true;
    } else {
        dripEma_ = DEFAULT_DRIP_ALPHA * dripAmountG
                 + (1.0f - DEFAULT_DRIP_ALPHA) * dripEma_;
    }

    dripEma_ = clampDrip(dripEma_);

    log_i("SmartFilling: drip=%.1fg, ema=%.1fg, next_cutoff=%.1fg",
          dripAmountG, dripEma_, getCutoffWeight(config_.getTargetWeight()));
}

float SmartFilling::getPredictedDripG() const {
    if (!dripInitialized_) {
        return DEFAULT_INITIAL_DRIP_G;
    }
    return dripEma_;
}

float SmartFilling::getCutoffWeight(float targetWeight) const {
    return targetWeight - getPredictedDripG();
}

// ============================================================================
// Flow samples
// ============================================================================

void SmartFilling::recordFlowSample(float weightG, uint32_t elapsedMs) {
    if (flowSampleCount_ < MAX_FLOW_SAMPLES) {
        flowSamples_[flowSampleCount_].weightG = weightG;
        flowSamples_[flowSampleCount_].elapsedMs = elapsedMs;
        flowSampleCount_++;
    }
}

float SmartFilling::getCurrentFlowRate() const {
    if (flowSampleCount_ < 2) return 0.0f;

    int lastIdx = flowSampleCount_ - 1;
    int firstIdx = std::max(0, lastIdx - DEFAULT_FLOW_WINDOW_SIZE);

    float deltaWeight = flowSamples_[lastIdx].weightG - flowSamples_[firstIdx].weightG;
    float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[firstIdx].elapsedMs) / 1000.0f;

    if (deltaTimeS < 0.1f) return 0.0f;
    return deltaWeight / deltaTimeS;
}

// ============================================================================
// Angle learning
// ============================================================================

void SmartFilling::saveAngles(const AngleProfile& profile) {
    learnedAngles_ = profile;
    log_i("SmartFilling: angles saved — main=%d, fine=%d, fineAt=%.1fg",
          profile.mainAngle, profile.fineAngle, profile.fineThreshold);
}

float SmartFilling::calcFineThreshold(float targetWeight) {
    float buf = std::max(DEFAULT_FINE_FILL_BUFFER_G,
                         targetWeight * DEFAULT_FINE_FILL_BUFFER_PCT);
    return targetWeight - buf;
}

// ============================================================================
// Safety
// ============================================================================

bool SmartFilling::isFlowTooFast(float filledPct, uint32_t elapsedMs,
                                   int readingCount) const {
    if (readingCount < 3 || elapsedMs < 400) return false;

    // Fire when actual fill fraction is more than DEFAULT_EMERGENCY_FLOW_FACTOR × expected.
    // expected = elapsedMs / targetFillTime — caller must guard re-entry (one-shot).
    float expectedPct = static_cast<float>(elapsedMs)
                        / (DEFAULT_TARGET_FILL_TIME_S * 1000.0f);
    return filledPct > DEFAULT_EMERGENCY_FLOW_FACTOR * expectedPct;
}

// ============================================================================
// Reset
// ============================================================================

void SmartFilling::reset() {
    flowSampleCount_ = 0;
    // Drip EMA and learnedAngles_ are intentionally NOT reset —
    // they survive jar changes and correct themselves across fills.
}

// ============================================================================
// Private
// ============================================================================

float SmartFilling::clampDrip(float drip) const {
    if (drip < DEFAULT_DRIP_MIN_G) drip = DEFAULT_DRIP_MIN_G;
    if (drip > DEFAULT_DRIP_MAX_G) drip = DEFAULT_DRIP_MAX_G;
    return drip;
}
