/**
 * @file SafetyManager.h
 * @brief Safety system with panic stop and watchdog.
 *
 * Highest priority in the system (priority 22, Core 0). Monitors:
 * - Panic touch sensor via hardware interrupt (IRAM_ATTR)
 * - Software watchdog (FillingTask must feed it regularly)
 * - Weight anomalies during filling:
 *   - No flow (5s without weight change)
 *   - Weight drop >10g (jar removed)
 *   - Overfilling (weight > target + 10g)
 *
 * On panic, servo.emergencyClose() is called immediately,
 * regardless of which core the filling is running on.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/event_groups.h>
#include <freertos/timers.h>
#include <esp_task_wdt.h>
#include "filling/FillingTypes.h"
#include "servo/ValveServo.h"
#include "scale/Scale.h"
#include "output/LedController.h"
#include "output/BuzzerController.h"

/// Event bit for panic signal
#define SAFETY_EVT_PANIC  BIT0

/**
 * @class SafetyManager
 * @brief Central safety module with ISR-based emergency stop.
 *
 * Usage:
 * @code
 *   SafetyManager safety(servo, scale, leds, buzzer);
 *   safety.begin();
 *   // In FillingTask:
 *   safety.setFillingActive(true);
 *   safety.feedWatchdog();
 *   if (safety.isPanic()) { ... }
 * @endcode
 */
class SafetyManager {
public:
    /**
     * @brief Constructor.
     * @param servo Reference to ValveServo for emergencyClose().
     * @param scale Reference to Scale for weight monitoring.
     * @param leds Reference to LedController for red LED.
     * @param buzzer Reference to BuzzerController for alarm tone.
     */
    SafetyManager(ValveServo& servo, Scale& scale,
                  LedController& leds, BuzzerController& buzzer);

    /**
     * @brief Register touch interrupt, start watchdog, create event group.
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Main loop for the SafetyTask (20 Hz on Core 0).
     *
     * Monitors weight and watchdog status.
     */
    void taskLoop();

    /**
     * @brief Check whether panic is active (thread-safe).
     * @return true if panic stop has been triggered.
     */
    bool isPanic() const;

    /**
     * @brief Query panic reason.
     * @return Current PanicReason.
     */
    PanicReason getPanicReason() const;

    /**
     * @brief Acknowledge and reset the panic state.
     *
     * Resets the panic state so the machine can return to IDLE.
     * Must be triggered by the user.
     */
    void clearPanic();

    /**
     * @brief Trigger a panic (can be called from any context).
     * @param reason Reason for the panic stop.
     */
    void triggerPanic(PanicReason reason);

    /**
     * @brief Inform the SafetyManager whether filling is active.
     *
     * Enables weight monitoring only during filling.
     * @param active true if filling is in progress.
     */
    void setFillingActive(bool active);

    /**
     * @brief Set the current target weight (for overshoot detection).
     * @param target Target weight in grams.
     */
    void setTargetWeight(float target);

    /**
     * @brief Feed the watchdog — must be called periodically by the FillingTask.
     */
    void feedWatchdog();

    /**
     * @brief Event group for external panic signaling.
     * @return Handle of the EventGroup (bit SAFETY_EVT_PANIC).
     */
    EventGroupHandle_t getEventGroup() const { return safetyEvents_; }

private:
    /**
     * @brief ISR for the panic touch sensor (IRAM_ATTR).
     *
     * Calls emergencyClose() on the servo directly and sets panicActive_.
     */
    static void IRAM_ATTR panicISR();

    /**
     * @brief Watchdog timer callback.
     * @param xTimer FreeRTOS timer handle.
     */
    static void watchdogCallback(TimerHandle_t xTimer);

    /// Singleton pointer for ISR access
    static SafetyManager* instance_;

    ValveServo& servo_;             ///< Servo reference for emergency closure
    Scale& scale_;                  ///< Scale reference for weight monitoring
    LedController& leds_;           ///< LED reference for panic indication
    BuzzerController& buzzer_;      ///< Buzzer reference for alarm

    volatile bool panicActive_;     ///< Panic flag (volatile for ISR)
    volatile PanicReason panicReason_;  ///< Panic reason
    portMUX_TYPE spinlock_;         ///< Spinlock for ISR-safe access
    volatile bool armed_;           ///< Touch interrupt armed (false during startup grace)

    bool fillingActive_;            ///< Is a filling currently active?
    float targetWeight_;            ///< Current target weight
    float lastWeight_;              ///< Last measured weight
    uint32_t lastWeightChangeMs_;   ///< Timestamp of the last weight change

    TimerHandle_t watchdogTimer_;        ///< Software watchdog timer
    StaticTimer_t watchdogTimerBuf_;     ///< Static buffer for watchdogTimer_
    volatile bool watchdogFed_;          ///< Has the watchdog been fed?

    EventGroupHandle_t safetyEvents_;    ///< Event group for panic signal
    StaticEventGroup_t safetyEventsBuf_; ///< Static buffer for safetyEvents_
};
