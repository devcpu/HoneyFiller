/**
 * @file ValveServo.h
 * @brief Servo-basierte Ventilsteuerung fuer den Abfuellhahn.
 *
 * Abstrahiert die Winkelsteuerung des Servomotors mit vordefinierten
 * Positionen (offen, fein, geschlossen). Die emergencyClose()-Methode
 * ist ISR-sicher via portMUX Spinlock.
 */

#pragma once

#include <ESP32Servo.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include "config/ConfigManager.h"

/**
 * @class ValveServo
 * @brief Steuerung des Abfuell-Servomotors.
 *
 * Bietet Methoden fuer Hauptfuellung, Feinfuellung und Schliessen.
 * emergencyClose() kann sicher aus ISR-Kontext aufgerufen werden.
 */
class ValveServo {
public:
    /**
     * @brief Konstruktor.
     * @param config Referenz auf ConfigManager fuer Winkel-Konfiguration.
     */
    explicit ValveServo(ConfigManager& config);

    /**
     * @brief Servo initialisieren und auf geschlossene Position fahren.
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Servo auf beliebigen Winkel fahren.
     * @param angle Winkel in Grad (wird auf min/max geclampt).
     */
    void setAngle(int angle);

    /**
     * @brief Ventil oeffnen auf Hauptfuell-Winkel (fillAngleMax).
     */
    void openFull();

    /**
     * @brief Ventil auf Feinfuell-Winkel setzen.
     */
    void openFine();

    /**
     * @brief Ventil auf einen bestimmten Fuellwinkel oeffnen.
     * @param angle Gewuenschter Fuellwinkel.
     */
    void openToAngle(int angle);

    /**
     * @brief Ventil schliessen (auf minAngle).
     */
    void close();

    /**
     * @brief Notfall-Schliessen — ISR-sicher.
     *
     * Verwendet portMUX Spinlock statt Mutex, daher sicher aus
     * Interrupt-Kontext oder hoch-priorisiertem Task aufrufbar.
     */
    void emergencyClose();

    /**
     * @brief Aktuellen Servo-Winkel abfragen.
     * @return Aktueller Winkel in Grad.
     */
    int getCurrentAngle() const;

    /**
     * @brief Pruefen ob Ventil geschlossen ist.
     * @return true wenn aktueller Winkel == minAngle.
     */
    bool isClosed() const;

    /**
     * @brief Konfigurierte Winkel aus ConfigManager neu laden.
     */
    void reloadConfig();

private:
    Servo servo_;               ///< ESP32Servo Instanz
    ConfigManager& config_;     ///< Referenz auf ConfigManager
    volatile int currentAngle_; ///< Aktueller Winkel (volatile fuer ISR-Zugriff)
    int minAngle_;              ///< Minimaler Winkel (geschlossen)
    int maxAngle_;              ///< Maximaler Winkel
    int fillAngleMax_;          ///< Hauptfuell-Winkel
    int fillAngleMin_;          ///< Minimaler Fuellwinkel (vorsichtiger Start)
    int fineAngle_;             ///< Feinfuell-Winkel
    portMUX_TYPE spinlock_;     ///< Spinlock fuer ISR-sicheren Zugriff
};
