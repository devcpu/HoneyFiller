/**
 * @file FillingStateMachine.h
 * @brief Kern-State-Machine fuer den Fuellvorgang.
 *
 * Orchestriert Waage, Servo, SmartFilling und Safety zu einem
 * vollstaendigen Fuellzyklus. Unterstuetzt manuellen und automatischen
 * Modus. Laeuft als FillingTask auf Core 1 bei 50 Hz.
 *
 * State-Flow:
 * IDLE -> GLASS_DETECTED -> TARING -> FILLING_MAIN -> FILLING_FINE
 *      -> CLOSING -> COOLDOWN -> COMPLETE -> GLASS_REMOVED -> IDLE
 *
 * Von jedem State aus kann PANIC erreicht werden.
 */

#pragma once

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/event_groups.h>

#include "FillingTypes.h"
#include "SmartFilling.h"
#include "scale/Scale.h"
#include "servo/ValveServo.h"
#include "safety/SafetyManager.h"
#include "config/ConfigManager.h"
#include "output/LedController.h"
#include "output/BuzzerController.h"

/**
 * @class FillingStateMachine
 * @brief Fuell-State-Machine mit adaptivem Cutoff-Learning.
 *
 * Verwendung:
 * @code
 *   FillingStateMachine fsm(scale, servo, smart, safety, config, leds, buzzer);
 *   fsm.begin();
 *   // In FillingTask:
 *   fsm.taskLoop();
 *   // Modus setzen:
 *   fsm.setMode(OperatingMode::AUTOMATIC);
 * @endcode
 */
class FillingStateMachine {
public:
    /**
     * @brief Konstruktor.
     * @param scale Referenz auf Waage.
     * @param servo Referenz auf Servo.
     * @param smart Referenz auf SmartFilling-Algorithmus.
     * @param safety Referenz auf SafetyManager.
     * @param config Referenz auf ConfigManager.
     * @param leds Referenz auf LedController.
     * @param buzzer Referenz auf BuzzerController.
     */
    FillingStateMachine(Scale& scale, ValveServo& servo, SmartFilling& smart,
                        SafetyManager& safety, ConfigManager& config,
                        LedController& leds, BuzzerController& buzzer);

    /**
     * @brief Initialisierung (Queue erstellen, Zustand setzen).
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Hauptschleife fuer den FillingTask (50 Hz).
     */
    void taskLoop();

    /**
     * @brief Aktueller Zustand.
     * @return FillingState.
     */
    FillingState getState() const;

    /**
     * @brief Aktueller Betriebsmodus.
     * @return OperatingMode.
     */
    OperatingMode getMode() const { return mode_; }

    /**
     * @brief Betriebsmodus setzen.
     * @param mode Neuer Modus (STOPPED, MANUAL, AUTOMATIC).
     */
    void setMode(OperatingMode mode);

    // --- Manuelle Steuerung ---

    /** @brief Ventil oeffnen (Hauptfuellung) im manuellen Modus. */
    void manualOpen();

    /** @brief Ventil auf Feinfuellung im manuellen Modus. */
    void manualFine();

    /** @brief Ventil schliessen im manuellen Modus. */
    void manualClose();

    /** @brief Aktuelles Glas manuell "buchen" (in ResultQueue einstellen). */
    void manualBook();

    // --- Status-Abfragen ---

    /** @brief Anzahl erfolgreich gefuellter Glaeser. */
    uint32_t getJarCount() const { return jarCount_; }

    /** @brief Letztes Fuell-Ergebnis. */
    const FillingResult& getLastResult() const { return lastResult_; }

    /** @brief Queue fuer abgeschlossene Fuellungen (Consumer: CommsTask). */
    QueueHandle_t getResultQueue() const { return resultQueue_; }

    /** @brief Aktueller Fuellfortschritt (0.0 - 1.0). */
    float getProgress() const;

    /** @brief Aktuelles Netto-Gewicht (Honig ohne Glas). */
    float getNetWeight() const;

private:
    // --- State-Handler ---
    void processIdle();
    void processGlassDetected();
    void processTaring();
    void processFillingMain();
    void processFillingFine();
    void processClosing();
    void processCooldown();
    void processComplete();
    void processGlassRemoved();
    void processPanic();

    /**
     * @brief State-Wechsel mit Logging.
     * @param newState Neuer Zustand.
     */
    void transitionTo(FillingState newState);

    /**
     * @brief Pruefen ob ein Glas auf der Waage steht.
     * @return true wenn Gewicht im Leerglasbereich.
     */
    bool isGlassPresent() const;

    /**
     * @brief FillingResult zusammenbauen und in Queue einstellen.
     */
    void publishResult();

    // --- Referenzen auf Module ---
    Scale& scale_;
    ValveServo& servo_;
    SmartFilling& smart_;
    SafetyManager& safety_;
    ConfigManager& config_;
    LedController& leds_;
    BuzzerController& buzzer_;

    // --- Zustand ---
    volatile FillingState state_;
    OperatingMode mode_;
    uint32_t stateEntryMs_;         ///< Zeitpunkt des letzten State-Wechsels
    uint32_t fillStartMs_;          ///< Zeitpunkt Beginn Hauptfuellung

    // --- Fuell-Daten ---
    float weightAtClose_;           ///< Gewicht beim Ventil-Schliessen
    float cutoffWeight_;            ///< Berechnetes Cutoff-Gewicht
    int currentFillAngle_;          ///< Aktueller Fuellwinkel
    int flowReadingCount_;          ///< Anzahl Flow-Messungen seit Ventil-Oeffnung
    uint32_t lastAngleIncreaseMs_;  ///< Letzter Zeitpunkt Winkel-Erhoehung (cautious start)

    // --- Ergebnisse ---
    uint32_t jarCount_;
    FillingResult lastResult_;
    QueueHandle_t resultQueue_;

    // --- Manuelle Kommandos (atomare Flags) ---
    volatile bool cmdOpen_;
    volatile bool cmdFine_;
    volatile bool cmdClose_;
    volatile bool cmdBook_;
};
