/**
 * @file Display.h
 * @brief SSD1309 128x64 OLED display control.
 *
 * Shows the most important information: IP address, current weight,
 * operating mode and error messages. Runs as DisplayTask on Core 0
 * at low priority (4 Hz update rate).
 */

#pragma once

#include <U8g2lib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "pins.h"
#include "filling/FillingTypes.h"

/**
 * @class Display
 * @brief OLED display management with cached display data.
 *
 * All set*() methods only update the internal cache.
 * The actual rendering happens in taskLoop() (4 Hz).
 */
class Display {
public:
    /**
     * @brief Initialize display (I2C, U8g2).
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Main loop for the DisplayTask (4 Hz).
     */
    void taskLoop();

    /** @brief Set current fill weight (net, tared). */
    void setWeight(float weightG);

    /** @brief Set real physical weight from scale (shown small below net weight). */
    void setAbsoluteWeight(float weightG);

    /** @brief Set operating mode. */
    void setMode(OperatingMode mode);

    /** @brief Set IP address. */
    void setIP(const char* ip);

    /** @brief Set error message (empty = no error). */
    void setError(const char* msg);

    /** @brief Set filling progress (0.0 - 1.0). */
    void setProgress(float pct);

    /** @brief Set jar counter. */
    void setJarCount(uint32_t count);

    /** @brief Set filling state. */
    void setFillingState(FillingState state);

private:
    /// U8g2 instance — I2C address is detected at runtime in begin()
    /// SSD1306 and SSD1309 look identical — switch driver here if display stays blank
    U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2_{U8G2_R0, U8X8_PIN_NONE,
                                                PIN_I2C_SCL, PIN_I2C_SDA};

    /// Cached display data (written by different tasks)
    struct DisplayData {
        float weight;           ///< Fill weight (net, tared)
        float absoluteWeight;   ///< Absolute physical weight (for jar detection debug)
        OperatingMode mode;
        FillingState fillingState;
        char ip[16];
        char error[32];
        float progress;
        uint32_t jarCount;
    } data_;

    mutable SemaphoreHandle_t mutex_;  ///< Mutex for thread-safe access
    StaticSemaphore_t mutexBuf_;       ///< Static buffer for mutex_

    /**
     * @brief Draw the display contents.
     */
    void draw();
};
