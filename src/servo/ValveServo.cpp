/**
 * @file ValveServo.cpp
 * @brief Implementation of the servo-based valve control.
 */

#include "ValveServo.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

ValveServo::ValveServo(ConfigManager& config)
    : config_(config)
    , currentAngle_(0)
    , minAngle_(0)
    , maxAngle_(180)
    , fillAngleMax_(90)
    , fillAngleMin_(20)
    , fineAngle_(10)
    , spinlock_(portMUX_INITIALIZER_UNLOCKED) {
}

bool ValveServo::begin() {
    reloadConfig();

    servo_.attach(PIN_SERVO, DEFAULT_SERVO_PULSE_MIN_US, DEFAULT_SERVO_PULSE_MAX_US);
    if (!servo_.attached()) {
        log_e("ValveServo: failed to attach on pin %d", PIN_SERVO);
        return false;
    }
    close();

    log_i("ValveServo initialized on pin %d, range %d-%d",
          PIN_SERVO, minAngle_, maxAngle_);
    return true;
}

void ValveServo::setAngle(int angle) {
    // Clamp to configured range
    if (angle < minAngle_) angle = minAngle_;
    if (angle > maxAngle_) angle = maxAngle_;

    portENTER_CRITICAL(&spinlock_);
    currentAngle_ = angle;
    portEXIT_CRITICAL(&spinlock_);

    servo_.write(angle);
}

void ValveServo::openFull() {
    setAngle(fillAngleMax_);
}

void ValveServo::openFine() {
    setAngle(fineAngle_);
}

void ValveServo::openToAngle(int angle) {
    setAngle(angle);
}

void ValveServo::close() {
    setAngle(minAngle_);
}

void ValveServo::emergencyClose() {
    // ISR-safe: spinlock instead of mutex
    portENTER_CRITICAL(&spinlock_);
    currentAngle_ = minAngle_;
    portEXIT_CRITICAL(&spinlock_);

    // Servo.write() only sets the PWM duty cycle -- fast and safe
    servo_.write(minAngle_);
}

int ValveServo::getCurrentAngle() const {
    int angle;
    portENTER_CRITICAL((portMUX_TYPE*)&spinlock_);
    angle = currentAngle_;
    portEXIT_CRITICAL((portMUX_TYPE*)&spinlock_);
    return angle;
}

bool ValveServo::isClosed() const {
    return getCurrentAngle() == minAngle_;
}

void ValveServo::reloadConfig() {
    minAngle_ = config_.getServoMin();
    maxAngle_ = config_.getServoMax();
    fillAngleMax_ = config_.getFillAngleMax();
    fillAngleMin_ = config_.getFillAngleMin();
    fineAngle_ = config_.getFineAngle();
}
