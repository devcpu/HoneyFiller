/**
 * @file FillingStateMachine.cpp
 * @brief Implementierung der Fuell-State-Machine.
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
    , resultQueue_(nullptr)
    , cmdOpen_(false)
    , cmdFine_(false)
    , cmdClose_(false)
    , cmdBook_(false) {
    memset(&lastResult_, 0, sizeof(lastResult_));
}

bool FillingStateMachine::begin() {
    resultQueue_ = xQueueCreate(8, sizeof(FillingResult));
    if (!resultQueue_) {
        log_e("FillingStateMachine: ResultQueue-Erstellung fehlgeschlagen");
        return false;
    }

    state_ = FillingState::IDLE;
    stateEntryMs_ = millis();

    log_i("FillingStateMachine initialized");
    return true;
}

void FillingStateMachine::taskLoop() {
    // Watchdog fuettern
    safety_.feedWatchdog();

    // Panic-Check hat Vorrang
    if (safety_.isPanic() && state_ != FillingState::PANIC) {
        transitionTo(FillingState::PANIC);
    }

    // State-Verarbeitung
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

    // 50 Hz Zykluszeit
    vTaskDelay(pdMS_TO_TICKS(20));
}

// ============================================================================
// State-Handler
// ============================================================================

void FillingStateMachine::processIdle() {
    leds_.setGreen(false);

    if (mode_ == OperatingMode::STOPPED) {
        return;
    }

    // Manuelle Steuerung: auf expliziten Open-Befehl reagieren
    if (mode_ == OperatingMode::MANUAL && cmdOpen_) {
        cmdOpen_ = false;
        // Im manuellen Modus kein Glas-Check noetig
        transitionTo(FillingState::TARING);
        return;
    }

    // Automatik: Glas-Erkennung
    if (mode_ == OperatingMode::AUTOMATIC && isGlassPresent()) {
        transitionTo(FillingState::GLASS_DETECTED);
    }
}

void FillingStateMachine::processGlassDetected() {
    // Kurz warten fuer stabile Erkennung (500ms)
    if ((millis() - stateEntryMs_) < 500) {
        return;
    }

    // Immer noch Glas da?
    if (!isGlassPresent()) {
        transitionTo(FillingState::IDLE);
        return;
    }

    // Tara einleiten
    transitionTo(FillingState::TARING);
}

void FillingStateMachine::processTaring() {
    // Tara beim Eintritt starten
    if ((millis() - stateEntryMs_) < 100) {
        scale_.tare();
        return;
    }

    // Warten bis Waage stabil bei ~0g
    if (scale_.isStable()) {
        float weight = scale_.getWeightGrams();
        if (fabsf(weight) < 2.0f) {
            // Tara erfolgreich — Fuellung starten
            smart_.reset();  // Flow-Samples zuruecksetzen
            flowReadingCount_ = 0;

            // Cutoff aus SmartFilling berechnen
            cutoffWeight_ = smart_.getCutoffWeight(config_.getTargetWeight());

            // Safety informieren
            safety_.setFillingActive(true);
            safety_.setTargetWeight(config_.getTargetWeight());

            transitionTo(FillingState::FILLING_MAIN);
        }
    }

    // Timeout: nach 5 Sekunden abbrechen
    if ((millis() - stateEntryMs_) > 5000) {
        log_w("Tare timeout");
        transitionTo(FillingState::IDLE);
    }
}

void FillingStateMachine::processFillingMain() {
    // Beim Eintritt: Ventil oeffnen
    if (fillStartMs_ == 0) {
        fillStartMs_ = millis();
        lastAngleIncreaseMs_ = fillStartMs_;

        if (mode_ == OperatingMode::AUTOMATIC) {
            // Vorsichtiger Start oder berechneter Winkel
            currentFillAngle_ = smart_.suggestFillAngle();
        } else {
            currentFillAngle_ = config_.getFillAngleMax();
        }

        servo_.openToAngle(currentFillAngle_);
        log_i("Filling started: angle=%d, cutoff=%.1f",
              currentFillAngle_, cutoffWeight_);
    }

    float weight = scale_.getWeightGrams();
    uint32_t elapsed = millis() - fillStartMs_;
    float targetWeight = config_.getTargetWeight();
    float filledPct = weight / targetWeight;

    // Flow-Samples aufzeichnen (max 1 pro 200ms)
    if (flowReadingCount_ == 0 || (elapsed > (uint32_t)(flowReadingCount_ * 200))) {
        smart_.recordFlowSample(weight, elapsed);
        flowReadingCount_++;

        // Automatik: Konsistenz-basierte Anpassung nach 3 Samples
        if (mode_ == OperatingMode::AUTOMATIC && flowReadingCount_ == 3) {
            ConsistencyProfile profile = smart_.analyzeConsistency();
            if (profile.flowRateGPerSec > 0.5f) {
                currentFillAngle_ = profile.recommendedFillAngle;
                servo_.openToAngle(currentFillAngle_);
                log_i("Consistency detected: %.1f g/s -> angle=%d",
                      profile.flowRateGPerSec, currentFillAngle_);
            }
        }
    }

    // Automatik: Cautious-Start Winkel-Erhoehung bei langsamem Flow
    if (mode_ == OperatingMode::AUTOMATIC && elapsed > 5000) {
        if (smart_.getCurrentFlowRate() < 2.0f
            && (millis() - lastAngleIncreaseMs_) > 5000) {
            currentFillAngle_ += DEFAULT_ANGLE_INCREMENT;
            if (currentFillAngle_ > config_.getFillAngleMax()) {
                currentFillAngle_ = config_.getFillAngleMax();
            }
            servo_.openToAngle(currentFillAngle_);
            lastAngleIncreaseMs_ = millis();
            log_i("Cautious start: slow flow, angle increased to %d", currentFillAngle_);
        }
    }

    // Safety-Check: zu schnelle Fuellung?
    if (smart_.shouldEmergencyFine(filledPct, elapsed, flowReadingCount_)) {
        log_w("Emergency fine-fill: filledPct=%.0f%%, elapsed=%dms, readings=%d",
              filledPct * 100.0f, elapsed, flowReadingCount_);
        transitionTo(FillingState::FILLING_FINE);
        return;
    }

    // Normale Umschaltung auf Feinfuellung
    float fineThreshold = config_.getFineThresholdPct();
    if (weight >= (targetWeight * fineThreshold)) {
        transitionTo(FillingState::FILLING_FINE);
        return;
    }

    // Manuelle Befehle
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
    // Beim Eintritt: auf Feinfuell-Winkel wechseln
    static bool fineEntered = false;
    if (!fineEntered) {
        servo_.openFine();
        fineEntered = true;
        log_i("Fine fill at %.1f g", scale_.getWeightGrams());
    }

    float weight = scale_.getWeightGrams();

    // Cutoff erreicht? Ventil schliessen
    if (weight >= cutoffWeight_) {
        fineEntered = false;
        transitionTo(FillingState::CLOSING);
        return;
    }

    // Flow-Samples weiter aufzeichnen
    uint32_t elapsed = millis() - fillStartMs_;
    if (flowReadingCount_ == 0 || (elapsed > (uint32_t)(flowReadingCount_ * 200))) {
        smart_.recordFlowSample(weight, elapsed);
        flowReadingCount_++;
    }

    // Manuelle Befehle
    if (cmdClose_) {
        cmdClose_ = false;
        fineEntered = false;
        transitionTo(FillingState::CLOSING);
        return;
    }
}

void FillingStateMachine::processClosing() {
    // Ventil schliessen und Gewicht merken
    servo_.close();
    weightAtClose_ = scale_.getWeightGrams();

    log_i("Valve closed at %.1f g (cutoff was %.1f g)",
          weightAtClose_, cutoffWeight_);

    transitionTo(FillingState::COOLDOWN);
}

void FillingStateMachine::processCooldown() {
    // 3 Sekunden warten fuer Nachlauf
    if ((millis() - stateEntryMs_) < DEFAULT_COOLDOWN_MS) {
        return;
    }

    // Endgewicht ermitteln
    float finalWeight = scale_.getWeightGrams();
    float dripAmount = finalWeight - weightAtClose_;
    uint32_t fillTime = millis() - fillStartMs_;

    // Drip an SmartFilling melden
    if (dripAmount > 0) {
        smart_.recordDrip(dripAmount);
    }

    // Neues Cutoff fuer naechstes Glas
    cutoffWeight_ = smart_.getCutoffWeight(config_.getTargetWeight());

    log_i("Cooldown done: final=%.1f g, drip=%.1f g, time=%d ms, next_cutoff=%.1f g",
          finalWeight, dripAmount, fillTime, cutoffWeight_);

    // Ergebnis zusammenbauen
    lastResult_.targetWeight = config_.getTargetWeight();
    lastResult_.actualWeight = finalWeight;
    lastResult_.dripAmount = dripAmount;
    lastResult_.fillTimeMs = fillTime;
    lastResult_.jarNumber = jarCount_ + 1;
    strncpy(lastResult_.batchNumber, config_.getBatchNumber(), sizeof(lastResult_.batchNumber) - 1);
    strncpy(lastResult_.fillDate, config_.getFillDate(), sizeof(lastResult_.fillDate) - 1);
    strncpy(lastResult_.honeyType, config_.getHoneyType(), sizeof(lastResult_.honeyType) - 1);

    // Safety deaktivieren (Fuellung abgeschlossen)
    safety_.setFillingActive(false);

    // Zaehler erhoehen
    jarCount_++;

    // Ergebnis in Queue einstellen (fuer MQTT/API)
    publishResult();

    // Fuellstart zuruecksetzen
    fillStartMs_ = 0;

    transitionTo(FillingState::COMPLETE);
}

void FillingStateMachine::processComplete() {
    // Beim Eintritt: Signal
    static bool signaled = false;
    if (!signaled) {
        buzzer_.beepComplete();
        leds_.setGreen(true);
        signaled = true;
    }

    // Warten bis Glas entnommen wird
    float grossWeight = scale_.getRawWeightGrams() + config_.getEmptyGlassWeight();
    (void)grossWeight;

    // Glas-Entnahme: Gewicht faellt deutlich ab
    float weight = scale_.getWeightGrams();
    float expectedWeight = lastResult_.actualWeight;

    if (weight < (expectedWeight * 0.5f)) {
        signaled = false;
        transitionTo(FillingState::GLASS_REMOVED);
    }

    // Manuelle Buchung
    if (cmdBook_) {
        cmdBook_ = false;
        // Ergebnis nochmal publishen (fuer manuelles Buchen)
        publishResult();
        buzzer_.beepOnce();
    }
}

void FillingStateMachine::processGlassRemoved() {
    leds_.setGreen(false);

    // Kurz warten bis Waage leer
    if ((millis() - stateEntryMs_) < 500) {
        return;
    }

    transitionTo(FillingState::IDLE);
}

void FillingStateMachine::processPanic() {
    // Sicherstellen dass Ventil zu ist
    servo_.close();
    safety_.setFillingActive(false);
    fillStartMs_ = 0;

    // Warten bis Panic geloescht wird
    if (!safety_.isPanic()) {
        transitionTo(FillingState::IDLE);
    }
}

// ============================================================================
// Hilfsmethoden
// ============================================================================

void FillingStateMachine::transitionTo(FillingState newState) {
    if (state_ == newState) return;

    log_i("State: %d -> %d", static_cast<int>(state_), static_cast<int>(newState));
    state_ = newState;
    stateEntryMs_ = millis();
}

bool FillingStateMachine::isGlassPresent() const {
    float weight = scale_.getRawWeightGrams();
    float emptyGlass = config_.getEmptyGlassWeight();
    float tolerance = config_.getGlassTolerance();

    // Gewicht muss im Bereich [emptyGlass - tolerance, emptyGlass + tolerance] liegen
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

    // Bei Moduswechsel: Servo sicher schliessen wenn nicht im Fuellvorgang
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
