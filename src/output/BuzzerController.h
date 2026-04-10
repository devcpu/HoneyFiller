/**
 * @file BuzzerController.h
 * @brief Buzzer control for acoustic signals.
 *
 * Uses the ESP32 LEDC PWM hardware for tone generation.
 * Patterns (3x beep, error tone) are played non-blocking
 * via FreeRTOS software timers.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <cstdint>

/**
 * @class BuzzerController
 * @brief Non-blocking buzzer control with pattern support.
 *
 * Does not require a dedicated task — uses LEDC hardware and software timers.
 */
class BuzzerController {
public:
    /**
     * @brief Configure LEDC channel and initialize buzzer.
     */
    void begin();

    /**
     * @brief 3x short beep — filling complete.
     */
    void beepComplete();

    /**
     * @brief Long beep — error/warning.
     */
    void beepError();

    /**
     * @brief Single short beep.
     */
    void beepOnce();

    /**
     * @brief Stop buzzer immediately.
     */
    void stop();

private:
    /**
     * @brief Timer callback for beep pattern.
     * @param xTimer FreeRTOS timer handle.
     */
    static void patternCallback(TimerHandle_t xTimer);

    /**
     * @brief Turn tone on or off.
     * @param on true = tone on, false = tone off.
     */
    void toneOn(bool on);

    TimerHandle_t patternTimer_ = nullptr;  ///< FreeRTOS software timer
    StaticTimer_t patternTimerBuf_;         ///< Static buffer for patternTimer_
    uint8_t patternStep_ = 0;               ///< Current step in the pattern
    uint8_t patternTotal_ = 0;              ///< Total number of steps
    uint8_t ledcChannel_ = 0;               ///< LEDC channel for PWM
};
