/**
 * @file SmartFilling.cpp
 * @brief Implementierung des adaptiven Fuell-Algorithmus.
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

    // Sicherheits-Clamping
    dripAmountG = clampDrip(dripAmountG, targetWeight);

    if (!dripInitialized_) {
        // Erster Drip-Wert: EMA direkt initialisieren
        dripEma_ = dripAmountG;
        dripInitialized_ = true;
    } else {
        // EMA-Update: alpha * neuer_wert + (1 - alpha) * alter_wert
        dripEma_ = DEFAULT_DRIP_ALPHA * dripAmountG
                 + (1.0f - DEFAULT_DRIP_ALPHA) * dripEma_;
    }

    // Ergebnis clampen
    dripEma_ = clampDrip(dripEma_, targetWeight);

    log_i("SmartFilling: drip=%.1fg, ema=%.1fg, cutoff=%.1fg",
          dripAmountG, dripEma_, getCutoffWeight(targetWeight));
}

float SmartFilling::getPredictedDripG() const {
    if (!dripInitialized_) {
        // Initiale konservative Schaetzung: 5% des Zielgewichts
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

    // Flow-Rate aus den letzten verfuegbaren Samples berechnen
    int lastIdx = flowSampleCount_ - 1;
    float deltaWeight = flowSamples_[lastIdx].weightG - flowSamples_[0].weightG;
    float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[0].elapsedMs) / 1000.0f;

    if (deltaTimeS < 0.1f) {
        profile.flowRateGPerSec = 0.0f;
        return profile;
    }

    profile.flowRateGPerSec = deltaWeight / deltaTimeS;

    // Winkel-Optimierung auf Ziel-Fuellzeit
    float targetWeight = config_.getTargetWeight();
    float desiredFlowRate = targetWeight / DEFAULT_TARGET_FILL_TIME_S;

    if (profile.flowRateGPerSec > 0.5f) {
        float angleScale = desiredFlowRate / profile.flowRateGPerSec;
        int currentAngle = config_.getFillAngleMin();

        profile.recommendedFillAngle = static_cast<int>(currentAngle * angleScale);

        // Clamping auf konfigurierte Grenzen
        if (profile.recommendedFillAngle < config_.getFillAngleMin()) {
            profile.recommendedFillAngle = config_.getFillAngleMin();
        }
        if (profile.recommendedFillAngle > config_.getFillAngleMax()) {
            profile.recommendedFillAngle = config_.getFillAngleMax();
        }
    }

    // Bei sehr fluessigem Honig: frueher auf Feinfuellung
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
    // Drip-EMA wird NICHT zurueckgesetzt — lernt ueber Sessions hinweg
}

bool SmartFilling::shouldEmergencyFine(float filledPct, uint32_t elapsedMs,
                                        int readingCount) const {
    // Regel 1: Nach der 3. Messung bereits >20% gefuellt
    if (readingCount >= 3 && filledPct > 0.20f) {
        return true;
    }

    // Regel 2: Nach 1 Sekunde bereits >30% gefuellt
    if (elapsedMs >= 1000 && filledPct > 0.30f) {
        return true;
    }

    return false;
}

int SmartFilling::suggestFillAngle(float targetTimeS) const {
    float flowRate = getCurrentFlowRate();
    if (flowRate < 0.5f) {
        // Nicht genug Daten — vorsichtigen Start-Winkel verwenden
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

float SmartFilling::getCurrentFlowRate() const {
    if (flowSampleCount_ < 2) return 0.0f;

    int lastIdx = flowSampleCount_ - 1;
    float deltaWeight = flowSamples_[lastIdx].weightG - flowSamples_[0].weightG;
    float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[0].elapsedMs) / 1000.0f;

    if (deltaTimeS < 0.1f) return 0.0f;
    return deltaWeight / deltaTimeS;
}

float SmartFilling::clampDrip(float drip, float targetWeight) const {
    float minDrip = DEFAULT_DRIP_MIN_G;
    float maxDrip = targetWeight * DEFAULT_DRIP_MAX_PCT;

    if (drip < minDrip) drip = minDrip;
    if (drip > maxDrip) drip = maxDrip;

    return drip;
}
