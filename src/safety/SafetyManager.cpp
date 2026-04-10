/**
 * @file SafetyManager.cpp
 * @brief Implementation of the safety system.
 */

#include "SafetyManager.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

/// Static singleton pointer for ISR access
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
    , armed_(false)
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

    // Create event group
    safetyEvents_ = xEventGroupCreate();
    if (!safetyEvents_) {
        log_e("SafetyManager: Failed to create event group");
        return false;
    }

    // Touch interrupt registered but NOT armed yet — arm after grace period
    // to prevent false triggers from floating pins at boot
    touchAttachInterrupt(PIN_TOUCH_PANIC, panicISR, DEFAULT_TOUCH_THRESHOLD);
    log_i("Panic touch interrupt on pin %d (threshold %d) — arming in 5s",
          PIN_TOUCH_PANIC, DEFAULT_TOUCH_THRESHOLD);

    // Create software watchdog timer
    watchdogTimer_ = xTimerCreate(
        "SafetyWDT",
        pdMS_TO_TICKS(DEFAULT_WATCHDOG_TIMEOUT_S * 1000),
        pdTRUE,    // Auto-Reload
        this,
        watchdogCallback
    );

    if (!watchdogTimer_) {
        log_e("SafetyManager: Failed to create watchdog timer");
        return false;
    }

    xTimerStart(watchdogTimer_, 0);

    lastWeightChangeMs_ = millis();
    log_i("SafetyManager initialized");
    return true;
}

void SafetyManager::taskLoop() {
    // Arm touch interrupt after 5 second grace period
    if (!armed_ && millis() > 5000) {
        armed_ = true;
        log_i("Safety: Touch interrupt armed");
    }

    // Early return if already in panic
    if (panicActive_) {
        servo_.emergencyClose();
        leds_.setRed(true);
        vTaskDelay(pdMS_TO_TICKS(50));
        return;
    }

    // Weight monitoring only during active filling
    if (fillingActive_) {
        float currentWeight = scale_.getWeightGrams();
        uint32_t now = millis();

        // 1. Weight drop detection (jar removed?)
        if (currentWeight < (lastWeight_ - DEFAULT_WEIGHT_DROP_LIMIT)) {
            log_w("Safety: Weight drop detected (%.1f -> %.1f)",
                  lastWeight_, currentWeight);
            triggerPanic(PanicReason::WEIGHT_DROP);
            return;
        }

        // 2. Overfill detection
        if (targetWeight_ > 0 && currentWeight > (targetWeight_ + DEFAULT_OVERSHOOT_LIMIT)) {
            log_w("Safety: Overfill detected (%.1f > %.1f + %.1f)",
                  currentWeight, targetWeight_, DEFAULT_OVERSHOOT_LIMIT);
            triggerPanic(PanicReason::WEIGHT_OVERSHOOT);
            return;
        }

        // 3. Stall detection (no flow)
        float weightDiff = fabsf(currentWeight - lastWeight_);
        if (weightDiff > 0.5f) {
            // Weight is changing — reset timer
            lastWeight_ = currentWeight;
            lastWeightChangeMs_ = now;
        } else if ((now - lastWeightChangeMs_) >= DEFAULT_STALL_TIMEOUT_MS) {
            // No weight change for 5 seconds despite open valve
            if (!servo_.isClosed()) {
                log_w("Safety: No flow for %d ms", DEFAULT_STALL_TIMEOUT_MS);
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

    // Close valve immediately
    servo_.emergencyClose();

    // Alarm signals
    leds_.setRed(true);
    buzzer_.beepError();

    // Signal event group (for FillingTask)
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
    if (!instance_ || !instance_->armed_) return;

    {
        portENTER_CRITICAL_ISR(&instance_->spinlock_);
        instance_->panicActive_ = true;
        instance_->panicReason_ = PanicReason::TOUCH_PANIC;
        portEXIT_CRITICAL_ISR(&instance_->spinlock_);

        // Close servo immediately (ISR-safe via portMUX in servo)
        instance_->servo_.emergencyClose();

        // Signal event group from ISR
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

    if (!self->watchdogFed_ && self->fillingActive_ && self->armed_) {
        // FillingTask has not fed the watchdog
        log_e("Watchdog timeout — FillingTask not responding");
        self->triggerPanic(PanicReason::WATCHDOG);
    }

    // Reset flag for next cycle
    self->watchdogFed_ = false;
}
