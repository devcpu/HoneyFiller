/**
 * @file TouchInput.h
 * @brief Kapazitive Touch-Sensor Eingabe mit Debouncing.
 *
 * Liest die 4 Touch-Sensoren des ESP32 (Panic, Open, Close, Mode),
 * entprellt die Signale und stellt erkannte Events ueber eine
 * FreeRTOS-Queue bereit. Der Panic-Touch-Sensor wird hier nur als
 * normales Event gemeldet — die eigentliche Panic-ISR wird vom
 * SafetyManager separat registriert.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <cstdint>

/**
 * @brief Touch-Events die von Consumern verarbeitet werden.
 */
enum class TouchEvent : uint8_t {
    NONE,               ///< Kein Event
    PANIC_PRESSED,      ///< Panic-Taste gedrueckt
    OPEN_PRESSED,       ///< Oeffnen-Taste gedrueckt
    CLOSE_PRESSED,      ///< Schliessen-Taste gedrueckt
    MODE_PRESSED        ///< Modus-Taste gedrueckt
};

/**
 * @class TouchInput
 * @brief Touch-Sensor-Handler mit Debouncing und Event-Queue.
 *
 * Laeuft als InputTask auf Core 0 bei 20 Hz. Consumer (FillingTask)
 * lesen Events ueber getEventQueue().
 */
class TouchInput {
public:
    /**
     * @brief Touch-Pins initialisieren und Event-Queue erstellen.
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Hauptschleife fuer den InputTask. Pollt und entprellt bei 20 Hz.
     */
    void taskLoop();

    /**
     * @brief Event-Queue fuer Consumer.
     * @return Handle der FreeRTOS-Queue (TouchEvent Items).
     */
    QueueHandle_t getEventQueue() const { return eventQueue_; }

private:
    /// Anzahl der Touch-Sensoren
    static constexpr int NUM_SENSORS = 4;

    /// Touch-Pin Zuordnung (Index 0=Panic, 1=Open, 2=Close, 3=Mode)
    uint8_t pins_[NUM_SENSORS];

    /// Korrespondierende Events
    static constexpr TouchEvent events_[NUM_SENSORS] = {
        TouchEvent::PANIC_PRESSED,
        TouchEvent::OPEN_PRESSED,
        TouchEvent::CLOSE_PRESSED,
        TouchEvent::MODE_PRESSED
    };

    /// Letzter Zeitpunkt einer erkannten Beruehrung pro Sensor
    uint32_t lastTouchTime_[NUM_SENSORS] = {};

    /// Letzter bekannter Zustand pro Sensor (fuer Flanken-Erkennung)
    bool lastState_[NUM_SENSORS] = {};

    /// Touch-Schwellwert (je niedriger der gelesene Wert, desto staerkere Beruehrung)
    uint16_t threshold_;

    /// Event-Queue
    QueueHandle_t eventQueue_ = nullptr;
};
