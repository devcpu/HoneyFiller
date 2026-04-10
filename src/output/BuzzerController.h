/**
 * @file BuzzerController.h
 * @brief Buzzer-Steuerung fuer akustische Signale.
 *
 * Verwendet die ESP32 LEDC-PWM Hardware fuer Tonerzeugung.
 * Patterns (3x Beep, Error-Tone) werden non-blocking via
 * FreeRTOS Software-Timer abgespielt.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/timers.h>
#include <cstdint>

/**
 * @class BuzzerController
 * @brief Nicht-blockierende Buzzer-Steuerung mit Pattern-Support.
 *
 * Benoetigt keinen eigenen Task — nutzt LEDC-Hardware und Software-Timer.
 */
class BuzzerController {
public:
    /**
     * @brief LEDC-Kanal konfigurieren und Buzzer initialisieren.
     */
    void begin();

    /**
     * @brief 3x kurzer Beep — Fuellung abgeschlossen.
     */
    void beepComplete();

    /**
     * @brief Langer Beep — Fehler/Warnung.
     */
    void beepError();

    /**
     * @brief Einzelner kurzer Beep.
     */
    void beepOnce();

    /**
     * @brief Buzzer sofort stoppen.
     */
    void stop();

private:
    /**
     * @brief Timer-Callback fuer Beep-Pattern.
     * @param xTimer FreeRTOS Timer-Handle.
     */
    static void patternCallback(TimerHandle_t xTimer);

    /**
     * @brief Ton ein-/ausschalten.
     * @param on true = Ton an, false = Ton aus.
     */
    void toneOn(bool on);

    TimerHandle_t patternTimer_ = nullptr;  ///< FreeRTOS Software-Timer
    uint8_t patternStep_ = 0;               ///< Aktueller Schritt im Pattern
    uint8_t patternTotal_ = 0;              ///< Gesamtzahl Schritte
    uint8_t ledcChannel_ = 0;               ///< LEDC-Kanal fuer PWM
};
