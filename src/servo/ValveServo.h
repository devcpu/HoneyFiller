/**
 * @file ValveServo.h
 * @brief Servo-based valve control for the filling valve.
 *
 * Abstracts the angle control of the servo motor with predefined
 * positions (open, fine, closed). The emergencyClose() method
 * is ISR-safe via portMUX spinlock.
 */

#pragma once

#include <ESP32Servo.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include "config/ConfigManager.h"

/**
 * @class ValveServo
 * @brief Control of the filling servo motor.
 *
 * Provides methods for main filling, fine filling, and closing.
 * emergencyClose() can be safely called from ISR context.
 */
class ValveServo {
public:
    /**
     * @brief Constructor.
     * @param config Reference to ConfigManager for angle configuration.
     */
    explicit ValveServo(ConfigManager& config);

    /**
     * @brief Initialize servo and move to closed position.
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Move servo to an arbitrary angle.
     * @param angle Angle in degrees (clamped to min/max).
     */
    void setAngle(int angle);

    /**
     * @brief Open valve to main filling angle (fillAngleMax).
     */
    void openFull();

    /**
     * @brief Set valve to fine filling angle.
     */
    void openFine();

    /**
     * @brief Open valve to a specific filling angle.
     * @param angle Desired filling angle.
     */
    void openToAngle(int angle);

    /**
     * @brief Close valve (to minAngle).
     */
    void close();

    /**
     * @brief Emergency close -- ISR-safe.
     *
     * Uses portMUX spinlock instead of mutex, therefore safe to call
     * from interrupt context or high-priority tasks.
     */
    void emergencyClose();

    /**
     * @brief Query the current servo angle.
     * @return Current angle in degrees.
     */
    int getCurrentAngle() const;

    /**
     * @brief Check whether the valve is closed.
     * @return true if current angle == minAngle.
     */
    bool isClosed() const;

    /**
     * @brief Reload configured angles from ConfigManager.
     */
    void reloadConfig();

private:
    Servo servo_;               ///< ESP32Servo instance
    ConfigManager& config_;     ///< Reference to ConfigManager
    volatile int currentAngle_; ///< Current angle (volatile for ISR access)
    int minAngle_;              ///< Minimum angle (closed)
    int maxAngle_;              ///< Maximum angle
    int fillAngleMax_;          ///< Main filling angle
    int fillAngleMin_;          ///< Minimum filling angle (cautious start)
    int fineAngle_;             ///< Fine filling angle
    portMUX_TYPE spinlock_;     ///< Spinlock for ISR-safe access
};
