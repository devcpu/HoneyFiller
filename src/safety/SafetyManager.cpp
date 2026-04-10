/**
 * @file SafetyManager.cpp
 * @brief Implementierung des Sicherheitssystems.
 */

#include "SafetyManager.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

/// Statischer Singleton-Pointer fuer ISR-Zugriff
SafetyManager* SafetyManager::instance_ = nullptr;

SafetyManager::SafetyManager(ValveServo& servo, Scale& scale,
                             LedController& leds, BuzzerController& buzzer)
    : servo_(servo)
    , scale_(scale)
    , leds_(leds)
    , buzzer_(buzzer)
    , panicActive_(false)
    , panicReason_(PanicReason::NONE)
    , spinlock_(portMUX_INITIALIZER_UNLOCKED)
    , fillingActive_(false)
    , targetWeight_(0.0f)
    , lastWeight_(0.0f)
    , lastWeightChangeMs_(0)
    , watchdogTimer_(nullptr)
    , watchdogFed_(true)
    , safetyEvents_(nullptr) {
}

bool SafetyManager::begin() {
    instance_ = this;

    // Event-Group erstellen
    safetyEvents_ = xEventGroupCreate();
    if (!safetyEvents_) {
        log_e("SafetyManager: EventGroup-Erstellung fehlgeschlagen");
        return false;
    }

    // Panic-Touch Interrupt registrieren
    touchAttachInterrupt(PIN_TOUCH_PANIC, panicISR, DEFAULT_TOUCH_THRESHOLD);
    log_i("Panic touch interrupt on pin %d (threshold %d)", PIN_TOUCH_PANIC, DEFAULT_TOUCH_THRESHOLD);

    // Software-Watchdog Timer erstellen
    watchdogTimer_ = xTimerCreate(
        "SafetyWDT",
        pdMS_TO_TICKS(DEFAULT_WATCHDOG_TIMEOUT_S * 1000),
        pdTRUE,    // Auto-Reload
        this,
        watchdogCallback
    );

    if (!watchdogTimer_) {
        log_e("SafetyManager: Watchdog-Timer-Erstellung fehlgeschlagen");
        return false;
    }

    xTimerStart(watchdogTimer_, 0);

    lastWeightChangeMs_ = millis();
    log_i("SafetyManager initialized");
    return true;
}

void SafetyManager::taskLoop() {
    // Fruehzeitiger Abbruch wenn bereits in Panic
    if (panicActive_) {
        // Sicherstellen dass Servo zu ist
        servo_.emergencyClose();
        leds_.setRed(true);
        vTaskDelay(pdMS_TO_TICKS(50));
        return;
    }

    // Gewichtsueberwachung nur waehrend aktiver Fuellung
    if (fillingActive_) {
        float currentWeight = scale_.getWeightGrams();
        uint32_t now = millis();

        // 1. Gewichtsabfall-Erkennung (Glas entfernt?)
        if (currentWeight < (lastWeight_ - DEFAULT_WEIGHT_DROP_LIMIT)) {
            log_w("Safety: Gewichtsabfall erkannt (%.1f -> %.1f)",
                  lastWeight_, currentWeight);
            triggerPanic(PanicReason::WEIGHT_DROP);
            return;
        }

        // 2. Ueberfuellungs-Erkennung
        if (targetWeight_ > 0 && currentWeight > (targetWeight_ + DEFAULT_OVERSHOOT_LIMIT)) {
            log_w("Safety: Ueberfuellung erkannt (%.1f > %.1f + %.1f)",
                  currentWeight, targetWeight_, DEFAULT_OVERSHOOT_LIMIT);
            triggerPanic(PanicReason::WEIGHT_OVERSHOOT);
            return;
        }

        // 3. Stall-Erkennung (kein Durchfluss)
        float weightDiff = fabsf(currentWeight - lastWeight_);
        if (weightDiff > 0.5f) {
            // Gewicht aendert sich — Timer zuruecksetzen
            lastWeight_ = currentWeight;
            lastWeightChangeMs_ = now;
        } else if ((now - lastWeightChangeMs_) >= DEFAULT_STALL_TIMEOUT_MS) {
            // Seit 5 Sekunden keine Gewichtsaenderung trotz offenem Ventil
            if (!servo_.isClosed()) {
                log_w("Safety: Kein Durchfluss seit %d ms", DEFAULT_STALL_TIMEOUT_MS);
                triggerPanic(PanicReason::NO_WEIGHT_CHANGE);
                return;
            }
        }
    }

    vTaskDelay(pdMS_TO_TICKS(50));  // 20 Hz
}

bool SafetyManager::isPanic() const {
    return panicActive_;
}

PanicReason SafetyManager::getPanicReason() const {
    return panicReason_;
}

void SafetyManager::clearPanic() {
    portENTER_CRITICAL(&spinlock_);
    panicActive_ = false;
    panicReason_ = PanicReason::NONE;
    portEXIT_CRITICAL(&spinlock_);

    xEventGroupClearBits(safetyEvents_, SAFETY_EVT_PANIC);

    leds_.setRed(false);
    buzzer_.stop();

    log_i("Panic cleared");
}

void SafetyManager::triggerPanic(PanicReason reason) {
    portENTER_CRITICAL(&spinlock_);
    if (!panicActive_) {
        panicActive_ = true;
        panicReason_ = reason;
    }
    portEXIT_CRITICAL(&spinlock_);

    // Sofort Ventil schliessen
    servo_.emergencyClose();

    // Alarm-Signale
    leds_.setRed(true);
    buzzer_.beepError();

    // Event-Group signalisieren (fuer FillingTask)
    if (safetyEvents_) {
        xEventGroupSetBits(safetyEvents_, SAFETY_EVT_PANIC);
    }

    log_e("PANIC triggered: reason=%d", static_cast<int>(reason));
}

void SafetyManager::setFillingActive(bool active) {
    fillingActive_ = active;
    if (active) {
        lastWeight_ = scale_.getWeightGrams();
        lastWeightChangeMs_ = millis();
    }
}

void SafetyManager::setTargetWeight(float target) {
    targetWeight_ = target;
}

void SafetyManager::feedWatchdog() {
    watchdogFed_ = true;
}

void IRAM_ATTR SafetyManager::panicISR() {
    if (instance_) {
        // ISR-sicher: Spinlock + emergencyClose (portMUX intern)
        portENTER_CRITICAL_ISR(&instance_->spinlock_);
        instance_->panicActive_ = true;
        instance_->panicReason_ = PanicReason::TOUCH_PANIC;
        portEXIT_CRITICAL_ISR(&instance_->spinlock_);

        // Servo sofort schliessen (ISR-sicher via portMUX im Servo)
        instance_->servo_.emergencyClose();

        // Event-Group aus ISR signalisieren
        if (instance_->safetyEvents_) {
            BaseType_t xHigherPriorityTaskWoken = pdFALSE;
            xEventGroupSetBitsFromISR(
                instance_->safetyEvents_,
                SAFETY_EVT_PANIC,
                &xHigherPriorityTaskWoken
            );
            if (xHigherPriorityTaskWoken) {
                portYIELD_FROM_ISR();
            }
        }
    }
}

void SafetyManager::watchdogCallback(TimerHandle_t xTimer) {
    SafetyManager* self = static_cast<SafetyManager*>(pvTimerGetTimerID(xTimer));

    if (!self->watchdogFed_ && self->fillingActive_) {
        // FillingTask hat den Watchdog nicht gefuettert
        log_e("Watchdog timeout — FillingTask reagiert nicht");
        self->triggerPanic(PanicReason::WATCHDOG);
    }

    // Flag zuruecksetzen fuer naechsten Zyklus
    self->watchdogFed_ = false;
}
