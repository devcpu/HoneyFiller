/**
 * @file LedController.cpp
 * @brief Implementation of the LED control.
 */

#include "LedController.h"
#include "pins.h"
#include <Arduino.h>

void LedController::begin() {
    pinMode(PIN_LED_GREEN, OUTPUT);
    pinMode(PIN_LED_RED, OUTPUT);
    allOff();

    blinkTimer_ = xTimerCreateStatic(
        "LedBlink",
        pdMS_TO_TICKS(200),
        pdTRUE,    // Auto-Reload
        this,
        blinkCallback,
        &blinkTimerBuf_
    );

    log_i("LedController initialized (green=%d, red=%d)", PIN_LED_GREEN, PIN_LED_RED);
}

void LedController::setGreen(bool on) {
    digitalWrite(PIN_LED_GREEN, on ? HIGH : LOW);
}

void LedController::setRed(bool on) {
    digitalWrite(PIN_LED_RED, on ? HIGH : LOW);
}

void LedController::blinkRed(int count, int intervalMs) {
    if (!blinkTimer_) return;

    // Stop any running pattern
    xTimerStop(blinkTimer_, 0);

    blinkRemaining_ = count * 2;  // On + Off = 2 steps per blink
    blinkState_ = false;

    xTimerChangePeriod(blinkTimer_, pdMS_TO_TICKS(intervalMs / 2), 0);
    xTimerStart(blinkTimer_, 0);
}

void LedController::allOff() {
    if (blinkTimer_) {
        xTimerStop(blinkTimer_, 0);
    }
    blinkRemaining_ = 0;
    setGreen(false);
    setRed(false);
}

void LedController::blinkCallback(TimerHandle_t xTimer) {
    LedController* self = static_cast<LedController*>(pvTimerGetTimerID(xTimer));

    if (self->blinkRemaining_ <= 0) {
        xTimerStop(xTimer, 0);
        self->setRed(false);
        return;
    }

    self->blinkState_ = !self->blinkState_;
    self->setRed(self->blinkState_);
    self->blinkRemaining_--;
}
