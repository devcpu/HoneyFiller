/**
 * @file LedController.h
 * @brief LED-Steuerung fuer Status-Anzeige.
 *
 * Verwaltet die gruene LED (Fuellung abgeschlossen) und die rote LED
 * (Panic/Fehler). Blink-Patterns werden non-blocking via FreeRTOS
 * Software-Timer realisiert.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <cstdint>

/**
 * @class LedController
 * @brief Steuerung der Status-LEDs.
 *
 * GPIO-Schreibvorgaenge sind atomar und benoetigen keinen eigenen Task.
 * Wird direkt aus FillingTask und SafetyTask aufgerufen.
 */
class LedController {
public:
    /**
     * @brief GPIOs als Ausgang konfigurieren und LEDs ausschalten.
     */
    void begin();

    /**
     * @brief Gruene LED ein-/ausschalten.
     * @param on true = an, false = aus.
     */
    void setGreen(bool on);

    /**
     * @brief Rote LED ein-/ausschalten.
     * @param on true = an, false = aus.
     */
    void setRed(bool on);

    /**
     * @brief Rote LED blinken lassen (non-blocking).
     * @param count Anzahl Blinks.
     * @param intervalMs Intervall pro Blink-Zyklus in ms.
     */
    void blinkRed(int count, int intervalMs = 200);

    /**
     * @brief Alle LEDs ausschalten und laufende Blink-Patterns stoppen.
     */
    void allOff();

private:
    /**
     * @brief Timer-Callback fuer Blink-Pattern.
     * @param xTimer FreeRTOS Timer-Handle.
     */
    static void blinkCallback(TimerHandle_t xTimer);

    TimerHandle_t blinkTimer_ = nullptr;    ///< FreeRTOS Software-Timer
    int blinkRemaining_ = 0;                ///< Verbleibende Blink-Zyklen
    bool blinkState_ = false;               ///< Aktueller LED-Zustand im Pattern
};
