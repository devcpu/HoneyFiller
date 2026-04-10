/**
 * @file FillingTypes.h
 * @brief Gemeinsame Enums und Structs fuer das Fuellsystem.
 *
 * Diese Datei definiert alle geteilten Typdefinitionen, die von mehreren
 * Modulen (FillingStateMachine, SmartFilling, SafetyManager, WebServer)
 * verwendet werden.
 */

#pragma once

#include <cstdint>

/**
 * @brief Zustaende der Fuell-State-Machine.
 */
enum class FillingState : uint8_t {
    IDLE,               ///< Warte auf Glas
    GLASS_DETECTED,     ///< Glas auf Waage erkannt, Tara wird eingeleitet
    TARING,             ///< Tara-Vorgang laeuft
    FILLING_MAIN,       ///< Hauptfuellung (grosser Winkel)
    FILLING_FINE,       ///< Feinfuellung (kleiner Winkel)
    CLOSING,            ///< Ventil schliesst, Nachlauf
    COOLDOWN,           ///< 3s Wartezeit, Endgewicht messen
    COMPLETE,           ///< Fertig — Buzzer + gruene LED
    GLASS_REMOVED,      ///< Glas entnommen, Vorbereitung naechstes
    PANIC,              ///< Notaus aktiv
    ERROR               ///< Nicht-Panic Fehler
};

/**
 * @brief Betriebsmodi der Maschine.
 */
enum class OperatingMode : uint8_t {
    STOPPED,            ///< Gestoppt, keine Automatik
    MANUAL,             ///< Handbetrieb (Touch/Web-Buttons)
    AUTOMATIC           ///< Vollautomatik mit Smart-Filling
};

/**
 * @brief Gruende fuer einen Panic-Stop.
 */
enum class PanicReason : uint8_t {
    NONE,               ///< Kein Panic aktiv
    TOUCH_PANIC,        ///< Panic-Touchsensor ausgeloest
    NO_WEIGHT_CHANGE,   ///< Kein Gewichtsanstieg bei offenem Ventil (5s)
    WEIGHT_DROP,        ///< Gewicht waehrend Fuellung um >10g gefallen
    WEIGHT_OVERSHOOT,   ///< Gewicht > Zielgewicht + 10g
    WATCHDOG,           ///< Watchdog-Timeout (FillingTask haengt)
    SYSTEM_ERROR        ///< Allgemeiner Systemfehler
};

/**
 * @brief Ergebnis einer abgeschlossenen Glasfuellung.
 *
 * Wird in die resultQueue eingereiht fuer MQTT/API-Reporting.
 */
struct FillingResult {
    float targetWeight;     ///< Konfiguriertes Zielgewicht in g
    float actualWeight;     ///< Tatsaechliches Endgewicht in g
    float dripAmount;       ///< Nachgelaufener Honig in g
    uint32_t fillTimeMs;    ///< Fuellzeit in Millisekunden
    uint32_t jarNumber;     ///< Laufende Glasnummer dieser Session
    char batchNumber[33];   ///< Chargennummer
    char fillDate[11];      ///< Abfuelldatum (YYYY-MM-DD)
    char honeyType[33];     ///< Honigsorte
};

/**
 * @brief Konsistenz-Profil, ermittelt durch SmartFilling.
 */
struct ConsistencyProfile {
    float flowRateGPerSec;          ///< Gemessene Fliessrate in g/s
    int recommendedFillAngle;       ///< Empfohlener Hauptfuellwinkel
    int recommendedFineAngle;       ///< Empfohlener Feinfuellwinkel
    float recommendedFineThreshold; ///< Umschalt-Schwelle Haupt->Fein (0.85-0.90)
};
