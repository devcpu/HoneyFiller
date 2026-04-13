/**
 * @file FillingStateMachine.cpp
 * @brief Implementation of the filling state machine.
 */

#include "FillingStateMachine.h"
#include "config_defaults.h"
#include <Arduino.h>
#include <cstring>

FillingStateMachine::FillingStateMachine(Scale& scale, ValveServo& servo,
                                         SmartFilling& smart, SafetyManager& safety,
                                         ConfigManager& config, LedController& leds,
                                         BuzzerController& buzzer)
    : scale_(scale)
    , servo_(servo)
    , smart_(smart)
    , safety_(safety)
    , config_(config)
    , leds_(leds)
    , buzzer_(buzzer)
    , state_(FillingState::IDLE)
    , mode_(OperatingMode::STOPPED)
    , stateEntryMs_(0)
    , fillStartMs_(0)
    , weightAtClose_(0.0f)
    , cutoffWeight_(0.0f)
    , currentFillAngle_(0)
    , flowReadingCount_(0)
    , lastAngleAdjustMs_(0)
    , jarCount_(0)
    , bootEpoch_(0)
    , cmdOpen_(false)
    , cmdFine_(false)
    , cmdClose_(false)
    , cmdBook_(false) {
    memset(&lastResult_, 0, sizeof(lastResult_));
}

bool FillingStateMachine::begin() {
    resultQueue_ = xQueueCreateStatic(8, sizeof(FillingResult),
                                       resultQueueStorage_, &resultQueueBuf_);

    state_ = FillingState::IDLE;
    stateEntryMs_ = millis();

    log_i("FillingStateMachine initialized");
    return true;
}

void FillingStateMachine::taskLoop() {
    // Feed watchdog
    safety_.feedWatchdog();

    // Panic check takes priority
    if (safety_.isPanic() && state_ != FillingState::PANIC) {
        transitionTo(FillingState::PANIC);
    }

    // State processing
    switch (state_) {
        case FillingState::IDLE:          processIdle(); break;
        case FillingState::GLASS_DETECTED: processGlassDetected(); break;
        case FillingState::TARING:        processTaring(); break;
        case FillingState::FILLING_MAIN:  processFillingMain(); break;
        case FillingState::FILLING_FINE:  processFillingFine(); break;
        case FillingState::CLOSING:       processClosing(); break;
        case FillingState::COOLDOWN:      processCooldown(); break;
        case FillingState::COMPLETE:      processComplete(); break;
        case FillingState::GLASS_REMOVED: processGlassRemoved(); break;
        case FillingState::PANIC:         processPanic(); break;
        case FillingState::ERROR:         break;
    }

    vTaskDelay(pdMS_TO_TICKS(DEFAULT_TASK_CYCLE_FILLING_MS));
}

// ============================================================================
// State handlers
// ============================================================================

void FillingStateMachine::processIdle() {
    leds_.setGreen(false);

    if (mode_ == OperatingMode::STOPPED) {
        return;
    }

    // Manual control: react to explicit open command
    if (mode_ == OperatingMode::MANUAL && cmdOpen_) {
        cmdOpen_ = false;
        transitionTo(FillingState::TARING);
        return;
    }

    // Automatic: jar detection using absolute weight (unaffected by fill-tare)
    if (mode_ == OperatingMode::AUTOMATIC && isGlassPresent()) {
        transitionTo(FillingState::GLASS_DETECTED);
    }
}

void FillingStateMachine::processGlassDetected() {
    // Wait briefly for stable detection
    if ((millis() - stateEntryMs_) < DEFAULT_GLASS_DETECT_STABLE_MS) {
        return;
    }

    // Is the jar still present?
    if (!isGlassPresent()) {
        transitionTo(FillingState::IDLE);
        return;
    }

    transitionTo(FillingState::TARING);
}

void FillingStateMachine::processTaring() {
    // No HX711 tare — scale stays in physical reference frame.
    // Record current real weight as glassWeight_ (software net-weight zero point).
    // Glass presence was already verified in GLASS_DETECTED — just record stable reading.
    if (scale_.isStable()) {
        float weight = scale_.getWeightGrams();
        glassWeight_ = weight;
        log_i("Glass tare: %.1fg (net zero point set)", glassWeight_);

        smart_.reset();
            flowReadingCount_ = 0;

            if (smart_.hasLearnedAngles()) {
                currentFillAngles_ = smart_.getLearnedAngles();
                log_i("Learned angles: main=%d, fine=%d, fineAt=%.1fg",
                      currentFillAngles_.mainAngle, currentFillAngles_.fineAngle,
                      currentFillAngles_.fineThreshold);
            } else {
                currentFillAngles_ = {};
            }

            cutoffWeight_ = smart_.getCutoffWeight(config_.getTargetWeight());

            safety_.setFillingActive(true);
            // Physical overfill threshold = target honey + glass weight
            safety_.setTargetWeight(config_.getTargetWeight() + glassWeight_);

        transitionTo(FillingState::FILLING_MAIN);
    }

    if ((millis() - stateEntryMs_) > DEFAULT_TARE_TIMEOUT_MS) {
        log_w("Tare timeout");
        transitionTo(FillingState::IDLE);
    }
}

void FillingStateMachine::processFillingMain() {
    // On entry: open valve at starting angle
    if (fillStartMs_ == 0) {
        fillStartMs_ = millis();
        lastAngleAdjustMs_ = fillStartMs_;

        if (mode_ == OperatingMode::AUTOMATIC) {
            if (currentFillAngles_.valid) {
                // 2nd+ jar: start at learned main angle
                currentFillAngle_ = currentFillAngles_.mainAngle;
                log_i("Fill start (learned): angle=%d, cutoff=%.1fg",
                      currentFillAngle_, cutoffWeight_);
            } else {
                // 1st jar: cautious start at minimum angle
                currentFillAngle_ = config_.getFillAngleMin();
                log_i("Fill start (cautious): angle=%d, cutoff=%.1fg",
                      currentFillAngle_, cutoffWeight_);
            }
        } else {
            // Manual: use learned angle if available (same as auto), else configured max
            if (currentFillAngles_.valid) {
                currentFillAngle_ = currentFillAngles_.mainAngle;
                log_i("Fill start (manual, learned): angle=%d", currentFillAngle_);
            } else {
                currentFillAngle_ = config_.getFillAngleMax();
                log_i("Fill start (manual): angle=%d", currentFillAngle_);
            }
        }

        servo_.openToAngle(currentFillAngle_);
    }

    float weight = scale_.getWeightGrams() - glassWeight_;  // net honey weight
    uint32_t elapsed = millis() - fillStartMs_;
    float targetWeight = config_.getTargetWeight();
    if (targetWeight < 1.0f) {
        log_e("Invalid target weight (%.1f), aborting fill", targetWeight);
        transitionTo(FillingState::ERROR);
        return;
    }
    float filledPct = weight / targetWeight;

    // Record one flow sample per second
    if (flowReadingCount_ == 0 || elapsed > static_cast<uint32_t>(flowReadingCount_ * 1000)) {
        smart_.recordFlowSample(weight, elapsed);
        flowReadingCount_++;
    }

    if (mode_ == OperatingMode::AUTOMATIC) {
        // --- Emergency: flow way too fast (5× target rate), one-shot ---
        if (!emergencyHandled_
                && smart_.isFlowTooFast(filledPct, elapsed, flowReadingCount_)) {
            emergencyHandled_ = true;
            currentFillAngle_ -= DEFAULT_ANGLE_INCREMENT;
            if (currentFillAngle_ < config_.getFillAngleMin()) {
                currentFillAngle_ = config_.getFillAngleMin();
            }
            servo_.openToAngle(currentFillAngle_);
            log_w("Emergency: flow too fast, angle reduced to %d", currentFillAngle_);
        }

        uint32_t now = millis();
        float flowRate = smart_.getCurrentFlowRate();
        float targetFlow = targetWeight / DEFAULT_TARGET_FILL_TIME_S;

        if (filledPct < DEFAULT_FILL_CHARACTERIZATION_PCT) {
            // --- Phase 1 (<20%): thick honey cautious start ---
            // Only increase angle if flow is still negligible
            if (elapsed > DEFAULT_PHASE1_START_DELAY_MS
                    && (now - lastAngleAdjustMs_) >= DEFAULT_ANGLE_ADJUST_INTERVAL_MS) {
                if (flowRate < DEFAULT_MIN_FLOW_GRAMS_S) {
                    currentFillAngle_ += DEFAULT_ANGLE_INCREMENT;
                    if (currentFillAngle_ > config_.getFillAngleMax()) {
                        currentFillAngle_ = config_.getFillAngleMax();
                    }
                    servo_.openToAngle(currentFillAngle_);
                    log_i("Phase1: slow flow (%.1fg/s), angle increased to %d",
                          flowRate, currentFillAngle_);
                }
                lastAngleAdjustMs_ = now;
            }
        } else {
            // --- Phase 2 (>=20%): flow feedback loop ---
            // Target: stay below targetFlow (= targetWeight / DEFAULT_TARGET_FILL_TIME_S)
            if ((now - lastAngleAdjustMs_) >= DEFAULT_ANGLE_ADJUST_INTERVAL_MS) {
                if (flowRate > targetFlow) {
                    // Too fast: reduce angle
                    currentFillAngle_ -= DEFAULT_ANGLE_INCREMENT;
                    if (currentFillAngle_ < config_.getFillAngleMin()) {
                        currentFillAngle_ = config_.getFillAngleMin();
                    }
                    servo_.openToAngle(currentFillAngle_);
                    log_i("Phase2: flow=%.1fg/s > target=%.1fg/s, angle reduced to %d",
                          flowRate, targetFlow, currentFillAngle_);
                } else if (flowRate < targetFlow * DEFAULT_FLOW_TOLERANCE_BAND
                           && filledPct < DEFAULT_FILL_INCREASE_STOP_PCT) {
                    // Too slow: increase angle — but only below 70% fill
                    currentFillAngle_ += DEFAULT_ANGLE_INCREMENT;
                    if (currentFillAngle_ > config_.getFillAngleMax()) {
                        currentFillAngle_ = config_.getFillAngleMax();
                    }
                    servo_.openToAngle(currentFillAngle_);
                    log_i("Phase2: flow=%.1fg/s < target*%.2f=%.1fg/s, angle increased to %d",
                          flowRate, DEFAULT_FLOW_TOLERANCE_BAND,
                          targetFlow * DEFAULT_FLOW_TOLERANCE_BAND, currentFillAngle_);
                }
                lastAngleAdjustMs_ = now;
            }
        }

        // --- Switch to fine fill ---
        float fineThreshold = SmartFilling::calcFineThreshold(targetWeight);

        if (weight >= fineThreshold) {
            log_i("Fine fill threshold reached: %.1fg (threshold=%.1fg)", weight, fineThreshold);
            transitionTo(FillingState::FILLING_FINE);
            return;
        }
    }

    // Manual commands
    if (cmdFine_) {
        cmdFine_ = false;
        transitionTo(FillingState::FILLING_FINE);
        return;
    }
    if (cmdClose_) {
        cmdClose_ = false;
        transitionTo(FillingState::CLOSING);
        return;
    }
}

void FillingStateMachine::processFillingFine() {
    // On entry: switch to fine fill angle and record the main fill angle
    if (!fineEntered_) {
        // Save current angle as empirical main fill angle for next jar
        currentFillAngles_.mainAngle = currentFillAngle_;

        // Start at learned fine angle (from previous jar), or derive from main angle:
        // fineAngle = mainAngle / 3, minimum = configured fine angle
        int fineAngle;
        if (currentFillAngles_.valid) {
            fineAngle = currentFillAngles_.fineAngle;
        } else {
            fineAngle = currentFillAngle_ / 2;  // currentFillAngle_ = main angle here
            if (fineAngle < config_.getFineAngle()) {
                fineAngle = config_.getFineAngle();
            }
        }

        currentFillAngle_ = fineAngle;
        servo_.openToAngle(currentFillAngle_);
        fineEntered_ = true;
        fineStartMs_ = millis();
        log_i("Fine fill: angle=%d, net=%.1fg, cutoff=%.1fg",
              currentFillAngle_, scale_.getWeightGrams() - glassWeight_, cutoffWeight_);
    }

    float weight = scale_.getWeightGrams() - glassWeight_;  // net honey weight

    // Cutoff reached? Close valve
    if (weight >= cutoffWeight_) {
        fineEntered_ = false;
        transitionTo(FillingState::CLOSING);
        return;
    }

    // Manual commands
    if (cmdClose_) {
        cmdClose_ = false;
        fineEntered_ = false;
        transitionTo(FillingState::CLOSING);
        return;
    }
}

void FillingStateMachine::processClosing() {
    servo_.close();
    weightAtClose_ = scale_.getWeightGrams() - glassWeight_;

    // Deactivate safety now — valve is closed, drip during cooldown is expected
    safety_.setFillingActive(false);

    log_i("Valve closed at net=%.1fg (cutoff was %.1fg)",
          weightAtClose_, cutoffWeight_);

    transitionTo(FillingState::COOLDOWN);
}

void FillingStateMachine::processCooldown() {
    // Wait 3 seconds for post-closure drip
    if ((millis() - stateEntryMs_) < DEFAULT_COOLDOWN_MS) {
        return;
    }

    // Determine final net honey weight
    float finalWeight = scale_.getWeightGrams() - glassWeight_;
    float dripAmount = finalWeight - weightAtClose_;  // both net → correct drip
    uint32_t fillTime = millis() - fillStartMs_;

    // Report drip to SmartFilling (only positive drip — not drop)
    if (dripAmount > 0) {
        smart_.recordDrip(dripAmount);
    }

    // Save empirically learned angles for the next jar:
    // mainAngle = saved at fine fill entry (actual main fill angle)
    // fineAngle = currentFillAngle_ at close (actual fine fill angle)
    if (mode_ == OperatingMode::AUTOMATIC) {
        AngleProfile learned;
        learned.mainAngle    = currentFillAngles_.mainAngle;
        learned.fineAngle    = currentFillAngle_;

        // If fine fill was too slow, open 5° more next time
        uint32_t fineDurationMs = stateEntryMs_ - fineStartMs_;
        if (fineDurationMs > DEFAULT_FINE_FILL_MAX_TIME_MS) {
            learned.fineAngle += DEFAULT_ANGLE_INCREMENT;
            if (learned.fineAngle > config_.getFillAngleMax()) {
                learned.fineAngle = config_.getFillAngleMax();
            }
            log_i("Fine fill slow (%ums > %ums), fineAngle increased to %d for next jar",
                  fineDurationMs, DEFAULT_FINE_FILL_MAX_TIME_MS, learned.fineAngle);
        }

        learned.fineThreshold = SmartFilling::calcFineThreshold(config_.getTargetWeight());
        learned.valid = true;
        smart_.saveAngles(learned);
        log_i("Learned angles: main=%d, fine=%d, fineAt=%.1fg, fineDuration=%ums",
              learned.mainAngle, learned.fineAngle, learned.fineThreshold, fineDurationMs);
    }

    // Capture cutoff used for THIS jar before updating to next-jar value
    float usedCutoff = cutoffWeight_;

    // New cutoff for next jar (EMA-updated drip prediction)
    cutoffWeight_ = smart_.getCutoffWeight(config_.getTargetWeight());

    log_i("Cooldown done: final=%.1fg, drip=%.1fg, time=%dms, next_cutoff=%.1fg",
          finalWeight, dripAmount, fillTime, cutoffWeight_);

    // Assemble result
    lastResult_.targetWeight = config_.getTargetWeight();
    lastResult_.actualWeight = finalWeight;
    lastResult_.dripAmount = dripAmount;
    lastResult_.fillTimeMs = fillTime;
    lastResult_.jarNumber = jarCount_ + 1;
    lastResult_.bootTs = bootEpoch_;
    lastResult_.bucketNumber = config_.getBucketNumber();
    strncpy(lastResult_.batchNumber, config_.getBatchNumber(), sizeof(lastResult_.batchNumber) - 1);
    strncpy(lastResult_.fillDate, config_.getFillDate(), sizeof(lastResult_.fillDate) - 1);
    strncpy(lastResult_.harvestDate, config_.getHarvestDate(), sizeof(lastResult_.harvestDate) - 1);
    strncpy(lastResult_.honeyType, config_.getHoneyType(), sizeof(lastResult_.honeyType) - 1);
    lastResult_.fillAngle = currentFillAngle_;
    lastResult_.fineThresholdWeight = SmartFilling::calcFineThreshold(config_.getTargetWeight());
    lastResult_.cutoffWeight = usedCutoff;

    // Only count and report automatic fills — manual fills are booked explicitly via button
    if (mode_ == OperatingMode::AUTOMATIC) {
        jarCount_++;
        publishResult();
    }

    // Reset fill start
    fillStartMs_ = 0;

    transitionTo(FillingState::COMPLETE);
}

void FillingStateMachine::processComplete() {
    // On entry: signal completion
    if (!completeSignaled_) {
        buzzer_.beepComplete();
        leds_.setGreen(true);
        completeSignaled_ = true;
    }

    // Jar removal: net weight drops below 50% of filled honey weight
    float weight = scale_.getWeightGrams() - glassWeight_;
    float expectedWeight = lastResult_.actualWeight;  // net honey weight

    if (weight < (expectedWeight * DEFAULT_COMPLETE_REMOVE_RATIO)) {
        transitionTo(FillingState::GLASS_REMOVED);
    }

    // Manual booking — counts and reports the jar
    if (cmdBook_) {
        cmdBook_ = false;
        jarCount_++;
        lastResult_.jarNumber = jarCount_;
        publishResult();
        buzzer_.beepOnce();
    }
}

void FillingStateMachine::processGlassRemoved() {
    leds_.setGreen(false);

    // Wait briefly until scale is settled (tare was triggered in transitionTo)
    if ((millis() - stateEntryMs_) < DEFAULT_GLASS_DETECT_STABLE_MS) {
        return;
    }

    transitionTo(FillingState::IDLE);
}

void FillingStateMachine::processPanic() {
    // Ensure valve is closed
    servo_.close();
    safety_.setFillingActive(false);
    fillStartMs_ = 0;

    // Wait until panic is cleared
    if (!safety_.isPanic()) {
        transitionTo(FillingState::IDLE);
    }
}

// ============================================================================
// Helper methods
// ============================================================================

void FillingStateMachine::transitionTo(FillingState newState) {
    if (state_ == newState) return;

    // Reset per-fill entry-action flags on every state transition
    fineEntered_ = false;
    completeSignaled_ = false;
    emergencyHandled_ = false;

    // Reset net weight zero point when starting a clean cycle
    // NOT on PANIC — glass is still on scale, net weight stays meaningful
    if (newState == FillingState::GLASS_REMOVED
            || newState == FillingState::IDLE) {
        glassWeight_ = 0.0f;
    }

    log_i("State: %d -> %d", static_cast<int>(state_), static_cast<int>(newState));
    state_ = newState;
    stateEntryMs_ = millis();
}

bool FillingStateMachine::isGlassPresent() const {
    // Use real physical weight — always correct, no offset calculation.
    float weight = scale_.getWeightGrams();
    float emptyGlass = config_.getEmptyGlassWeight();
    float tolerance = config_.getGlassTolerance();

    return (weight >= (emptyGlass - tolerance)) && (weight <= (emptyGlass + tolerance));
}

void FillingStateMachine::publishResult() {
    if (resultQueue_) {
        xQueueSend(resultQueue_, &lastResult_, 0);
    }
}

FillingState FillingStateMachine::getState() const {
    return state_;
}

void FillingStateMachine::setMode(OperatingMode mode) {
    if (mode_ == mode) return;

    log_i("Mode: %d -> %d", static_cast<int>(mode_), static_cast<int>(mode));
    mode_ = mode;

    // MANUAL or AUTOMATIC clears panic and returns to IDLE
    if (mode == OperatingMode::MANUAL || mode == OperatingMode::AUTOMATIC) {
        if (safety_.isPanic()) {
            safety_.clearPanic();
            log_i("Panic cleared by mode switch");
        }
        servo_.close();
        fillStartMs_ = 0;
        transitionTo(FillingState::IDLE);
        return;
    }

    // STOPPED: close servo and go idle (unless already in panic)
    if (mode == OperatingMode::STOPPED) {
        servo_.close();
        safety_.setFillingActive(false);
        fillStartMs_ = 0;
        if (state_ != FillingState::PANIC) {
            transitionTo(FillingState::IDLE);
        }
    }
}

void FillingStateMachine::manualOpen() {
    if (mode_ != OperatingMode::MANUAL) return;
    cmdOpen_ = true;
}

void FillingStateMachine::manualFine() {
    if (mode_ != OperatingMode::MANUAL) return;
    cmdFine_ = true;
}

void FillingStateMachine::manualClose() {
    cmdClose_ = true;
}

void FillingStateMachine::manualBook() {
    cmdBook_ = true;
}

float FillingStateMachine::getProgress() const {
    if (state_ == FillingState::IDLE || state_ == FillingState::GLASS_DETECTED
        || state_ == FillingState::TARING) {
        return 0.0f;
    }

    float target = config_.getTargetWeight();
    if (target <= 0) return 0.0f;

    float weight = scale_.getWeightGrams() - glassWeight_;
    float progress = weight / target;

    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    return progress;
}

float FillingStateMachine::getNetWeight() const {
    return scale_.getWeightGrams() - glassWeight_;
}

void FillingStateMachine::expertAdjustAngles(int mainDelta, int fineDelta) {
    // Build adjusted profile from current learned angles (or current fill state)
    AngleProfile adj = currentFillAngles_;
    if (!adj.valid) {
        adj.mainAngle    = currentFillAngle_;
        adj.fineAngle    = config_.getFineAngle();
        adj.fineThreshold = SmartFilling::calcFineThreshold(config_.getTargetWeight());
        adj.valid = true;
    }

    if (mainDelta != 0) {
        adj.mainAngle += mainDelta;
        if (adj.mainAngle < config_.getFillAngleMin()) adj.mainAngle = config_.getFillAngleMin();
        if (adj.mainAngle > config_.getFillAngleMax()) adj.mainAngle = config_.getFillAngleMax();
    }
    if (fineDelta != 0) {
        adj.fineAngle += fineDelta;
        if (adj.fineAngle < DEFAULT_FINE_ANGLE_MIN) adj.fineAngle = DEFAULT_FINE_ANGLE_MIN;
        if (adj.fineAngle > config_.getFillAngleMax()) adj.fineAngle = config_.getFillAngleMax();
    }

    // Persist for next jar
    currentFillAngles_ = adj;
    smart_.saveAngles(adj);

    // Apply immediately if currently filling
    FillingState s = state_;
    if (mainDelta != 0 && s == FillingState::FILLING_MAIN) {
        currentFillAngle_ = adj.mainAngle;
        servo_.openToAngle(currentFillAngle_);
    }
    if (fineDelta != 0 && s == FillingState::FILLING_FINE) {
        currentFillAngle_ = adj.fineAngle;
        servo_.openToAngle(currentFillAngle_);
    }

    log_i("Expert adjust: main=%d (%+d), fine=%d (%+d)",
          adj.mainAngle, mainDelta, adj.fineAngle, fineDelta);
}
