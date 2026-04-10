/**
 * @file LedController.h
 * @brief LED control for status indication.
 *
 * Manages the green LED (filling complete) and the red LED
 * (panic/error). Blink patterns are implemented non-blocking
 * via FreeRTOS software timers.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <cstdint>

/**
 * @class LedController
 * @brief Control of the status LEDs.
 *
 * GPIO writes are atomic and do not require a dedicated task.
 * Called directly from FillingTask and SafetyTask.
 */
class LedController {
public:
    /**
     * @brief Configure GPIOs as output and turn off LEDs.
     */
    void begin();

    /**
     * @brief Turn the green LED on or off.
     * @param on true = on, false = off.
     */
    void setGreen(bool on);

    /**
     * @brief Turn the red LED on or off.
     * @param on true = on, false = off.
     */
    void setRed(bool on);

    /**
     * @brief Blink the red LED (non-blocking).
     * @param count Number of blinks.
     * @param intervalMs Interval per blink cycle in ms.
     */
    void blinkRed(int count, int intervalMs = 200);

    /**
     * @brief Turn off all LEDs and stop any running blink patterns.
     */
    void allOff();

private:
    /**
     * @brief Timer callback for blink pattern.
     * @param xTimer FreeRTOS timer handle.
     */
    static void blinkCallback(TimerHandle_t xTimer);

    TimerHandle_t blinkTimer_ = nullptr;    ///< FreeRTOS software timer
    StaticTimer_t blinkTimerBuf_;           ///< Static buffer for blinkTimer_
    int blinkRemaining_ = 0;                ///< Remaining blink cycles
    bool blinkState_ = false;               ///< Current LED state in pattern
};
