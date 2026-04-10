/**
 * @file SafetyManager.h
 * @brief Sicherheitssystem mit Panic-Stop und Watchdog.
 *
 * Hoechste Prioritaet im System (Prio 22, Core 0). Ueberwacht:
 * - Panic-Touchsensor via Hardware-Interrupt (IRAM_ATTR)
 * - Software-Watchdog (FillingTask muss regelmaessig fuettern)
 * - Gewichts-Anomalien waehrend der Fuellung:
 *   - Kein Durchfluss (5s ohne Gewichtsaenderung)
 *   - Gewichtsabfall >10g (Glas entfernt)
 *   - Ueberfuellung (Gewicht > Ziel + 10g)
 *
 * Bei Panic wird sofort servo.emergencyClose() aufgerufen,
 * unabhaengig davon auf welchem Core die Fuellung laeuft.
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

/// Event-Bit fuer Panic-Signal
#define SAFETY_EVT_PANIC  BIT0

/**
 * @class SafetyManager
 * @brief Zentrales Sicherheitsmodul mit ISR-basiertem Notaus.
 *
 * Verwendung:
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
     * @brief Konstruktor.
     * @param servo Referenz auf ValveServo fuer emergencyClose().
     * @param scale Referenz auf Scale fuer Gewichtsueberwachung.
     * @param leds Referenz auf LedController fuer rote LED.
     * @param buzzer Referenz auf BuzzerController fuer Alarm-Ton.
     */
    SafetyManager(ValveServo& servo, Scale& scale,
                  LedController& leds, BuzzerController& buzzer);

    /**
     * @brief Touch-Interrupt registrieren, Watchdog starten, Event-Group erstellen.
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Hauptschleife fuer den SafetyTask (20 Hz auf Core 0).
     *
     * Ueberwacht Gewicht und Watchdog-Status.
     */
    void taskLoop();

    /**
     * @brief Pruefen ob Panic aktiv ist (thread-sicher).
     * @return true wenn Panic-Stop ausgeloest.
     */
    bool isPanic() const;

    /**
     * @brief Panic-Grund abfragen.
     * @return Aktueller PanicReason.
     */
    PanicReason getPanicReason() const;

    /**
     * @brief Panic bestaetigen und zuruecksetzen.
     *
     * Setzt den Panic-Zustand zurueck, damit die Maschine
     * wieder in IDLE gehen kann. Muss vom Benutzer ausgeloest werden.
     */
    void clearPanic();

    /**
     * @brief Panic ausloesen (kann aus jedem Kontext aufgerufen werden).
     * @param reason Grund fuer den Panic-Stop.
     */
    void triggerPanic(PanicReason reason);

    /**
     * @brief Dem SafetyManager mitteilen ob gerade gefuellt wird.
     *
     * Aktiviert die Gewichtsueberwachung nur waehrend der Fuellung.
     * @param active true wenn Fuellung laeuft.
     */
    void setFillingActive(bool active);

    /**
     * @brief Aktuelles Zielgewicht setzen (fuer Overshoot-Erkennung).
     * @param target Zielgewicht in Gramm.
     */
    void setTargetWeight(float target);

    /**
     * @brief Watchdog fuettern — muss vom FillingTask periodisch aufgerufen werden.
     */
    void feedWatchdog();

    /**
     * @brief Event-Group fuer externe Panic-Signalisierung.
     * @return Handle der EventGroup (Bit SAFETY_EVT_PANIC).
     */
    EventGroupHandle_t getEventGroup() const { return safetyEvents_; }

private:
    /**
     * @brief ISR fuer Panic-Touchsensor (IRAM_ATTR).
     *
     * Ruft direkt emergencyClose() auf dem Servo auf und setzt panicActive_.
     */
    static void IRAM_ATTR panicISR();

    /**
     * @brief Watchdog-Timer Callback.
     * @param xTimer FreeRTOS Timer-Handle.
     */
    static void watchdogCallback(TimerHandle_t xTimer);

    /// Singleton-Pointer fuer ISR-Zugriff
    static SafetyManager* instance_;

    ValveServo& servo_;             ///< Servo-Referenz fuer Notschliessung
    Scale& scale_;                  ///< Waage-Referenz fuer Gewichtsueberwachung
    LedController& leds_;           ///< LED-Referenz fuer Panic-Anzeige
    BuzzerController& buzzer_;      ///< Buzzer-Referenz fuer Alarm

    volatile bool panicActive_;     ///< Panic-Flag (volatile fuer ISR)
    volatile PanicReason panicReason_;  ///< Panic-Grund
    portMUX_TYPE spinlock_;         ///< Spinlock fuer ISR-sichere Zugriffe

    bool fillingActive_;            ///< Ist gerade eine Fuellung aktiv?
    float targetWeight_;            ///< Aktuelles Zielgewicht
    float lastWeight_;              ///< Letztes gemessenes Gewicht
    uint32_t lastWeightChangeMs_;   ///< Zeitpunkt der letzten Gewichtsaenderung

    TimerHandle_t watchdogTimer_;   ///< Software-Watchdog Timer
    volatile bool watchdogFed_;     ///< Wurde der Watchdog gefuettert?

    EventGroupHandle_t safetyEvents_;  ///< Event-Group fuer Panic-Signal
};
