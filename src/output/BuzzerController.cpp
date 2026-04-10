/**
 * @file BuzzerController.cpp
 * @brief Implementation of the buzzer control via LEDC PWM.
 */

#include "BuzzerController.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

/// LEDC channel for the buzzer (channel 4 to avoid conflicts with servo)
static constexpr uint8_t BUZZER_LEDC_CHANNEL = 4;

/// LEDC resolution in bits
static constexpr uint8_t BUZZER_LEDC_RESOLUTION = 8;

void BuzzerController::begin() {
    ledcChannel_ = BUZZER_LEDC_CHANNEL;
    ledcSetup(ledcChannel_, DEFAULT_BUZZER_FREQ, BUZZER_LEDC_RESOLUTION);
    ledcAttachPin(PIN_BUZZER, ledcChannel_);
    ledcWrite(ledcChannel_, 0);  // Off

    patternTimer_ = xTimerCreate(
        "BuzzerPat",
        pdMS_TO_TICKS(DEFAULT_BUZZER_BEEP_MS),
        pdTRUE,    // Auto-Reload
        this,
        patternCallback
    );

    log_i("BuzzerController initialized on pin %d, channel %d", PIN_BUZZER, ledcChannel_);
}

void BuzzerController::beepComplete() {
    if (!patternTimer_) return;

    xTimerStop(patternTimer_, 0);
    patternStep_ = 0;
    patternTotal_ = 6;  // 3x (tone on + tone off) = 6 steps

    xTimerChangePeriod(patternTimer_, pdMS_TO_TICKS(DEFAULT_BUZZER_BEEP_MS), 0);
    xTimerStart(patternTimer_, 0);
}

void BuzzerController::beepError() {
    if (!patternTimer_) return;

    xTimerStop(patternTimer_, 0);
    patternStep_ = 0;
    patternTotal_ = 2;  // 1x long tone (on + off)

    // Long beep: 500ms
    xTimerChangePeriod(patternTimer_, pdMS_TO_TICKS(500), 0);
    xTimerStart(patternTimer_, 0);
}

void BuzzerController::beepOnce() {
    if (!patternTimer_) return;

    xTimerStop(patternTimer_, 0);
    patternStep_ = 0;
    patternTotal_ = 2;  // 1x (on + off)

    xTimerChangePeriod(patternTimer_, pdMS_TO_TICKS(DEFAULT_BUZZER_BEEP_MS), 0);
    xTimerStart(patternTimer_, 0);
}

void BuzzerController::stop() {
    if (patternTimer_) {
        xTimerStop(patternTimer_, 0);
    }
    toneOn(false);
    patternStep_ = 0;
    patternTotal_ = 0;
}

void BuzzerController::toneOn(bool on) {
    if (on) {
        ledcWrite(ledcChannel_, 128);  // 50% duty cycle
    } else {
        ledcWrite(ledcChannel_, 0);
    }
}

void BuzzerController::patternCallback(TimerHandle_t xTimer) {
    BuzzerController* self = static_cast<BuzzerController*>(pvTimerGetTimerID(xTimer));

    if (self->patternStep_ >= self->patternTotal_) {
        xTimerStop(xTimer, 0);
        self->toneOn(false);
        return;
    }

    // Even steps = tone on, odd steps = tone off
    bool on = (self->patternStep_ % 2) == 0;
    self->toneOn(on);
    self->patternStep_++;
}
