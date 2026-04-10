/**
 * @file TouchInput.cpp
 * @brief Implementierung der Touch-Sensor Eingabe.
 */

#include "TouchInput.h"
#include "pins.h"
#include "config_defaults.h"
#include <Arduino.h>

bool TouchInput::begin() {
    pins_[0] = PIN_TOUCH_PANIC;
    pins_[1] = PIN_TOUCH_OPEN;
    pins_[2] = PIN_TOUCH_CLOSE;
    pins_[3] = PIN_TOUCH_MODE;

    threshold_ = DEFAULT_TOUCH_THRESHOLD;

    for (int i = 0; i < NUM_SENSORS; i++) {
        lastTouchTime_[i] = 0;
        lastState_[i] = false;
    }

    eventQueue_ = xQueueCreate(16, sizeof(TouchEvent));
    if (!eventQueue_) {
        log_e("TouchInput: Queue-Erstellung fehlgeschlagen");
        return false;
    }

    log_i("TouchInput initialized (pins: %d, %d, %d, %d, threshold: %d)",
          pins_[0], pins_[1], pins_[2], pins_[3], threshold_);
    return true;
}

void TouchInput::taskLoop() {
    uint32_t now = millis();

    for (int i = 0; i < NUM_SENSORS; i++) {
        uint16_t value = touchRead(pins_[i]);
        bool touched = (value < threshold_);

        // Steigende Flanke erkennen (nicht gedrueckt -> gedrueckt)
        if (touched && !lastState_[i]) {
            // Debounce: nur wenn genug Zeit seit letztem Event
            if ((now - lastTouchTime_[i]) >= DEFAULT_TOUCH_DEBOUNCE_MS) {
                lastTouchTime_[i] = now;
                TouchEvent evt = events_[i];
                xQueueSend(eventQueue_, &evt, 0);  // Non-blocking
            }
        }

        lastState_[i] = touched;
    }

    vTaskDelay(pdMS_TO_TICKS(50));  // 20 Hz
}
