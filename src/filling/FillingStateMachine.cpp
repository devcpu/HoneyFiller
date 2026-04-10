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
    , lastAngleIncreaseMs_(0)
    , jarCount_(0)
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

    // 50 Hz cycle time
    vTaskDelay(pdMS_TO_TICKS(20));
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
        // In manual mode, no jar check required
        transitionTo(FillingState::TARING);
        return;
    }

    // Automatic: jar detection
    if (mode_ == OperatingMode::AUTOMATIC && isGlassPresent()) {
        transitionTo(FillingState::GLASS_DETECTED);
    }
}

void FillingStateMachine::processGlassDetected() {
    // Wait briefly for stable detection (500ms)
    if ((millis() - stateEntryMs_) < 500) {
        return;
    }

    // Is the jar still present?
    if (!isGlassPresent()) {
        transitionTo(FillingState::IDLE);
        return;
    }

    // Initiate tare
    transitionTo(FillingState::TARING);
}

void FillingStateMachine::processTaring() {
    // Start tare on entry
    if ((millis() - stateEntryMs_) < 100) {
        scale_.tare();
        return;
    }

    // Wait until scale is stable at ~0g
    if (scale_.isStable()) {
        float weight = scale_.getWeightGrams();
        if (fabsf(weight) < 2.0f) {
            // Tare successful — start filling
            smart_.reset();  // Reset flow samples
            flowReadingCount_ = 0;

            // Calculate cutoff from SmartFilling
            cutoffWeight_ = smart_.getCutoffWeight(config_.getTargetWeight());

            // Notify safety
            safety_.setFillingActive(true);
            safety_.setTargetWeight(config_.getTargetWeight());

            transitionTo(FillingState::FILLING_MAIN);
        }
    }

    // Timeout: abort after 5 seconds
    if ((millis() - stateEntryMs_) > 5000) {
        log_w("Tare timeout");
        transitionTo(FillingState::IDLE);
    }
}

void FillingStateMachine::processFillingMain() {
    // On entry: open valve
    if (fillStartMs_ == 0) {
        fillStartMs_ = millis();
        lastAngleIncreaseMs_ = fillStartMs_;

        if (mode_ == OperatingMode::AUTOMATIC) {
            // Cautious start or calculated angle
            currentFillAngle_ = smart_.suggestFillAngle();
        } else {
            currentFillAngle_ = config_.getFillAngleMax();
        }

        servo_.openToAngle(currentFillAngle_);
        smart_.setCurrentFillAngle(currentFillAngle_);
        log_i("Filling started: angle=%d, cutoff=%.1f",
              currentFillAngle_, cutoffWeight_);
    }

    float weight = scale_.getWeightGrams();
    uint32_t elapsed = millis() - fillStartMs_;
    float targetWeight = config_.getTargetWeight();
    if (targetWeight < 1.0f) {
        log_e("Invalid target weight (%.1f), aborting fill", targetWeight);
        transitionTo(FillingState::ERROR);
        return;
    }
    float filledPct = weight / targetWeight;

    // Record flow samples (max 1 per 200ms)
    if (flowReadingCount_ == 0 || (elapsed > (uint32_t)(flowReadingCount_ * 200))) {
        smart_.recordFlowSample(weight, elapsed);
        flowReadingCount_++;

        // Automatic: consistency-based adjustment after 3 samples
        if (mode_ == OperatingMode::AUTOMATIC && flowReadingCount_ == 3) {
            ConsistencyProfile profile = smart_.analyzeConsistency();
            if (profile.flowRateGPerSec > 0.5f) {
                currentFillAngle_ = profile.recommendedFillAngle;
                servo_.openToAngle(currentFillAngle_);
                smart_.setCurrentFillAngle(currentFillAngle_);
                log_i("Consistency detected: %.1f g/s -> angle=%d",
                      profile.flowRateGPerSec, currentFillAngle_);
            }
        }
    }

    // Automatic: cautious start angle increase on slow flow
    if (mode_ == OperatingMode::AUTOMATIC && elapsed > 5000) {
        if (smart_.getCurrentFlowRate() < 2.0f
            && (millis() - lastAngleIncreaseMs_) > 5000) {
            currentFillAngle_ += DEFAULT_ANGLE_INCREMENT;
            if (currentFillAngle_ > config_.getFillAngleMax()) {
                currentFillAngle_ = config_.getFillAngleMax();
            }
            servo_.openToAngle(currentFillAngle_);
            smart_.setCurrentFillAngle(currentFillAngle_);
            lastAngleIncreaseMs_ = millis();
            log_i("Cautious start: slow flow, angle increased to %d", currentFillAngle_);
        }
    }

    // Safety check: filling too fast?
    if (smart_.shouldEmergencyFine(filledPct, elapsed, flowReadingCount_)) {
        log_w("Emergency fine-fill: filledPct=%.0f%%, elapsed=%dms, readings=%d",
              filledPct * 100.0f, elapsed, flowReadingCount_);
        transitionTo(FillingState::FILLING_FINE);
        return;
    }

    // Normal switch to fine filling
    float fineThreshold = config_.getFineThresholdPct();
    if (weight >= (targetWeight * fineThreshold)) {
        transitionTo(FillingState::FILLING_FINE);
        return;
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
    // On entry: switch to fine fill angle
    if (!fineEntered_) {
        servo_.openFine();
        fineEntered_ = true;
        log_i("Fine fill at %.1f g", scale_.getWeightGrams());
    }

    float weight = scale_.getWeightGrams();

    // Cutoff reached? Close valve
    if (weight >= cutoffWeight_) {
        fineEntered_ = false;
        transitionTo(FillingState::CLOSING);
        return;
    }

    // Continue recording flow samples
    uint32_t elapsed = millis() - fillStartMs_;
    if (flowReadingCount_ == 0 || (elapsed > (uint32_t)(flowReadingCount_ * 200))) {
        smart_.recordFlowSample(weight, elapsed);
        flowReadingCount_++;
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
    // Close valve and record weight
    servo_.close();
    weightAtClose_ = scale_.getWeightGrams();

    log_i("Valve closed at %.1f g (cutoff was %.1f g)",
          weightAtClose_, cutoffWeight_);

    transitionTo(FillingState::COOLDOWN);
}

void FillingStateMachine::processCooldown() {
    // Wait 3 seconds for post-closure drip
    if ((millis() - stateEntryMs_) < DEFAULT_COOLDOWN_MS) {
        return;
    }

    // Determine final weight
    float finalWeight = scale_.getWeightGrams();
    float dripAmount = finalWeight - weightAtClose_;
    uint32_t fillTime = millis() - fillStartMs_;

    // Report drip to SmartFilling
    if (dripAmount > 0) {
        smart_.recordDrip(dripAmount);
    }

    // New cutoff for next jar
    cutoffWeight_ = smart_.getCutoffWeight(config_.getTargetWeight());

    log_i("Cooldown done: final=%.1f g, drip=%.1f g, time=%d ms, next_cutoff=%.1f g",
          finalWeight, dripAmount, fillTime, cutoffWeight_);

    // Assemble result
    lastResult_.targetWeight = config_.getTargetWeight();
    lastResult_.actualWeight = finalWeight;
    lastResult_.dripAmount = dripAmount;
    lastResult_.fillTimeMs = fillTime;
    lastResult_.jarNumber = jarCount_ + 1;
    strncpy(lastResult_.batchNumber, config_.getBatchNumber(), sizeof(lastResult_.batchNumber) - 1);
    strncpy(lastResult_.fillDate, config_.getFillDate(), sizeof(lastResult_.fillDate) - 1);
    strncpy(lastResult_.honeyType, config_.getHoneyType(), sizeof(lastResult_.honeyType) - 1);

    // Deactivate safety (filling complete)
    safety_.setFillingActive(false);

    // Increment counter
    jarCount_++;

    // Enqueue result (for MQTT/API)
    publishResult();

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

    // Jar removal: weight drops significantly
    float weight = scale_.getWeightGrams();
    float expectedWeight = lastResult_.actualWeight;

    if (weight < (expectedWeight * 0.5f)) {
        transitionTo(FillingState::GLASS_REMOVED);  // transitionTo resets completeSignaled_
    }

    // Manual booking
    if (cmdBook_) {
        cmdBook_ = false;
        // Publish result again (for manual booking)
        publishResult();
        buzzer_.beepOnce();
    }
}

void FillingStateMachine::processGlassRemoved() {
    leds_.setGreen(false);

    // Wait briefly until scale is empty
    if ((millis() - stateEntryMs_) < 500) {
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

    // Reset entry-action flags on any state transition (Finding #5)
    fineEntered_ = false;
    completeSignaled_ = false;

    log_i("State: %d -> %d", static_cast<int>(state_), static_cast<int>(newState));
    state_ = newState;
    stateEntryMs_ = millis();
}

bool FillingStateMachine::isGlassPresent() const {
    float weight = scale_.getRawWeightGrams();
    float emptyGlass = config_.getEmptyGlassWeight();
    float tolerance = config_.getGlassTolerance();

    // Weight must be within [emptyGlass - tolerance, emptyGlass + tolerance]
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

    // On mode change: safely close servo if not in a filling operation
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

    float weight = scale_.getWeightGrams();
    float progress = weight / target;

    if (progress < 0.0f) progress = 0.0f;
    if (progress > 1.0f) progress = 1.0f;

    return progress;
}

float FillingStateMachine::getNetWeight() const {
    return scale_.getWeightGrams();
}
