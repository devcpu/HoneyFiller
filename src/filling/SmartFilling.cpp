/**
 * @file SmartFilling.cpp
 * @brief Implementation of the adaptive filling algorithm.
 */

#include "SmartFilling.h"
#include "config_defaults.h"
#include <cmath>
#include <Arduino.h>

SmartFilling::SmartFilling(ConfigManager& config)
    : config_(config)
    , dripEma_(0.0f)
    , dripInitialized_(false)
    , flowSampleCount_(0)
    , currentFillAngle_(0) {
    reset();
}

void SmartFilling::recordDrip(float dripAmountG) {
    float targetWeight = config_.getTargetWeight();

    // Safety clamping
    dripAmountG = clampDrip(dripAmountG, targetWeight);

    if (!dripInitialized_) {
        // First drip value: initialize EMA directly
        dripEma_ = dripAmountG;
        dripInitialized_ = true;
    } else {
        // EMA update: alpha * new_value + (1 - alpha) * old_value
        dripEma_ = DEFAULT_DRIP_ALPHA * dripAmountG
                 + (1.0f - DEFAULT_DRIP_ALPHA) * dripEma_;
    }

    // Clamp result
    dripEma_ = clampDrip(dripEma_, targetWeight);

    log_i("SmartFilling: drip=%.1fg, ema=%.1fg, cutoff=%.1fg",
          dripAmountG, dripEma_, getCutoffWeight(targetWeight));
}

float SmartFilling::getPredictedDripG() const {
    if (!dripInitialized_) {
        // Initial conservative estimate: 5% of target weight
        return config_.getTargetWeight() * DEFAULT_INITIAL_DRIP_PCT;
    }
    return dripEma_;
}

float SmartFilling::getCutoffWeight(float targetWeight) const {
    return targetWeight - getPredictedDripG();
}

void SmartFilling::recordFlowSample(float weightG, uint32_t elapsedMs) {
    if (flowSampleCount_ < MAX_FLOW_SAMPLES) {
        flowSamples_[flowSampleCount_].weightG = weightG;
        flowSamples_[flowSampleCount_].elapsedMs = elapsedMs;
        flowSampleCount_++;
    }
}

ConsistencyProfile SmartFilling::analyzeConsistency() const {
    ConsistencyProfile profile = {};
    profile.recommendedFillAngle = config_.getFillAngleMin();
    profile.recommendedFineAngle = config_.getFineAngle();
    profile.recommendedFineThreshold = config_.getFineThresholdPct();

    if (flowSampleCount_ < 2) {
        profile.flowRateGPerSec = 0.0f;
        return profile;
    }

    // Calculate flow rate from recent samples (sliding window)
    float recentRate = getRecentFlowRate(3);
    int lastIdx = flowSampleCount_ - 1;
    float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[0].elapsedMs) / 1000.0f;

    if (deltaTimeS < 0.1f) {
        profile.flowRateGPerSec = 0.0f;
        return profile;
    }

    profile.flowRateGPerSec = recentRate;

    // Angle optimization for target fill time
    float targetWeight = config_.getTargetWeight();
    float desiredFlowRate = targetWeight / DEFAULT_TARGET_FILL_TIME_S;

    if (profile.flowRateGPerSec > 0.5f) {
        float angleScale = desiredFlowRate / profile.flowRateGPerSec;
        // Use actual current angle as base, fall back to min if unknown
        int baseAngle = (currentFillAngle_ > 0) ? currentFillAngle_ : config_.getFillAngleMin();

        profile.recommendedFillAngle = static_cast<int>(baseAngle * angleScale);

        // Clamping to configured limits
        if (profile.recommendedFillAngle < config_.getFillAngleMin()) {
            profile.recommendedFillAngle = config_.getFillAngleMin();
        }
        if (profile.recommendedFillAngle > config_.getFillAngleMax()) {
            profile.recommendedFillAngle = config_.getFillAngleMax();
        }
    }

    // For very liquid honey: switch to fine filling earlier
    if (profile.flowRateGPerSec > 50.0f) {
        profile.recommendedFineThreshold = 0.80f;
    } else if (profile.flowRateGPerSec > 25.0f) {
        profile.recommendedFineThreshold = 0.85f;
    }

    return profile;
}

void SmartFilling::reset() {
    flowSampleCount_ = 0;
    currentFillAngle_ = 0;
    // Drip EMA is NOT reset — it learns across sessions
}

bool SmartFilling::shouldEmergencyFine(float filledPct, uint32_t elapsedMs,
                                        int readingCount) const {
    // Rule 1: Already >20% filled after the 3rd measurement
    if (readingCount >= 3 && filledPct > 0.20f) {
        return true;
    }

    // Rule 2: Already >30% filled after 1 second
    if (elapsedMs >= 1000 && filledPct > 0.30f) {
        return true;
    }

    return false;
}

int SmartFilling::suggestFillAngle(float targetTimeS) const {
    float flowRate = getCurrentFlowRate();
    if (flowRate < 0.5f) {
        // Not enough data — use cautious start angle
        return DEFAULT_CAUTIOUS_START_ANGLE;
    }

    float targetWeight = config_.getTargetWeight();
    float desiredFlowRate = targetWeight / targetTimeS;
    float angleScale = desiredFlowRate / flowRate;

    int currentAngle = (currentFillAngle_ > 0)
        ? currentFillAngle_
        : config_.getFillAngleMin();

    int suggested = static_cast<int>(currentAngle * angleScale);

    // Clamping
    if (suggested < config_.getFillAngleMin()) {
        suggested = config_.getFillAngleMin();
    }
    if (suggested > config_.getFillAngleMax()) {
        suggested = config_.getFillAngleMax();
    }

    return suggested;
}

float SmartFilling::getRecentFlowRate(int windowSize) const {
    if (flowSampleCount_ < 2) return 0.0f;

    // Use the last windowSize samples for a recent flow rate
    int lastIdx = flowSampleCount_ - 1;
    int firstIdx = lastIdx - windowSize;
    if (firstIdx < 0) firstIdx = 0;

    float deltaWeight = flowSamples_[lastIdx].weightG - flowSamples_[firstIdx].weightG;
    float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[firstIdx].elapsedMs) / 1000.0f;

    if (deltaTimeS < 0.1f) return 0.0f;
    return deltaWeight / deltaTimeS;
}

float SmartFilling::getCurrentFlowRate() const {
    return getRecentFlowRate(3);
}

float SmartFilling::clampDrip(float drip, float targetWeight) const {
    float minDrip = DEFAULT_DRIP_MIN_G;
    float maxDrip = targetWeight * DEFAULT_DRIP_MAX_PCT;

    if (drip < minDrip) drip = minDrip;
    if (drip > maxDrip) drip = maxDrip;

    return drip;
}
