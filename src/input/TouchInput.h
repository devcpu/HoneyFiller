/**
 * @file TouchInput.h
 * @brief Capacitive touch sensor input with debouncing.
 *
 * Reads the 4 ESP32 touch sensors (Panic, Open, Close, Mode),
 * debounces the signals and provides detected events via a
 * FreeRTOS queue. The Panic touch sensor is only reported as a
 * normal event here — the actual Panic ISR is registered
 * separately by the SafetyManager.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <cstdint>

/**
 * @brief Touch events processed by consumers.
 */
enum class TouchEvent : uint8_t {
    NONE,               ///< No event
    PANIC_PRESSED,      ///< Panic button pressed
    OPEN_PRESSED,       ///< Open button pressed
    CLOSE_PRESSED,      ///< Close button pressed
    MODE_PRESSED        ///< Mode button pressed
};

/**
 * @class TouchInput
 * @brief Touch sensor handler with debouncing and event queue.
 *
 * Runs as InputTask on Core 0 at 20 Hz. Consumers (FillingTask)
 * read events via getEventQueue().
 */
class TouchInput {
public:
    /**
     * @brief Initialize touch pins and create event queue.
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Main loop for the InputTask. Polls and debounces at 20 Hz.
     */
    void taskLoop();

    /**
     * @brief Event queue for consumers.
     * @return Handle of the FreeRTOS queue (TouchEvent items).
     */
    QueueHandle_t getEventQueue() const { return eventQueue_; }

private:
    /// Number of touch sensors
    static constexpr int NUM_SENSORS = 4;

    /// Touch pin assignment (index 0=Panic, 1=Open, 2=Close, 3=Mode)
    uint8_t pins_[NUM_SENSORS];

    /// Corresponding events
    static constexpr TouchEvent events_[NUM_SENSORS] = {
        TouchEvent::PANIC_PRESSED,
        TouchEvent::OPEN_PRESSED,
        TouchEvent::CLOSE_PRESSED,
        TouchEvent::MODE_PRESSED
    };

    /// Last time a touch was detected per sensor
    uint32_t lastTouchTime_[NUM_SENSORS] = {};

    /// Last known state per sensor (for edge detection)
    bool lastState_[NUM_SENSORS] = {};

    /// Touch threshold (the lower the read value, the stronger the touch)
    uint16_t threshold_;

    /// Event queue
    QueueHandle_t eventQueue_ = nullptr;
    StaticQueue_t eventQueueBuf_;                              ///< Static buffer for eventQueue_
    uint8_t eventQueueStorage_[16 * sizeof(TouchEvent)] = {};  ///< Static storage for eventQueue_ items
};
