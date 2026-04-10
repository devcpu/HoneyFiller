/**
 * @file BuzzerController.cpp
 * @brief Implementierung der Buzzer-Steuerung via LEDC-PWM.
 */

#include "BuzzerController.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

/// LEDC-Kanal fuer den Buzzer (Kanal 4, um Konflikte mit Servo zu vermeiden)
static constexpr uint8_t BUZZER_LEDC_CHANNEL = 4;

/// LEDC-Aufloesung in Bits
static constexpr uint8_t BUZZER_LEDC_RESOLUTION = 8;

void BuzzerController::begin() {
    ledcChannel_ = BUZZER_LEDC_CHANNEL;
    ledcSetup(ledcChannel_, DEFAULT_BUZZER_FREQ, BUZZER_LEDC_RESOLUTION);
    ledcAttachPin(PIN_BUZZER, ledcChannel_);
    ledcWrite(ledcChannel_, 0);  // Aus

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
    patternTotal_ = 6;  // 3x (Ton-An + Ton-Aus) = 6 Schritte

    xTimerChangePeriod(patternTimer_, pdMS_TO_TICKS(DEFAULT_BUZZER_BEEP_MS), 0);
    xTimerStart(patternTimer_, 0);
}

void BuzzerController::beepError() {
    if (!patternTimer_) return;

    xTimerStop(patternTimer_, 0);
    patternStep_ = 0;
    patternTotal_ = 2;  // 1x langer Ton (An + Aus)

    // Langer Beep: 500ms
    xTimerChangePeriod(patternTimer_, pdMS_TO_TICKS(500), 0);
    xTimerStart(patternTimer_, 0);
}

void BuzzerController::beepOnce() {
    if (!patternTimer_) return;

    xTimerStop(patternTimer_, 0);
    patternStep_ = 0;
    patternTotal_ = 2;  // 1x (An + Aus)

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
        ledcWrite(ledcChannel_, 128);  // 50% Duty-Cycle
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

    // Gerade Schritte = Ton an, ungerade = Ton aus
    bool on = (self->patternStep_ % 2) == 0;
    self->toneOn(on);
    self->patternStep_++;
}
