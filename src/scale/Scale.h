/**
 * @file Scale.h
 * @brief HX711-basierte Waagen-Abstraktion.
 *
 * Kapselt den HX711_ADC-Treiber und bietet thread-sichere Gewichtsabfragen,
 * Kalibrierung, Tara und Stabilitaetserkennung. Laeuft als eigener
 * FreeRTOS-Task (ScaleTask) auf Core 1 bei 80 Hz.
 */

#pragma once

#include <HX711_ADC.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config/ConfigManager.h"

/**
 * @class Scale
 * @brief Thread-sichere Waagen-Klasse fuer die HX711-Wagezelle.
 *
 * Der ScaleTask ruft taskLoop() auf, das non-blocking den HX711 pollt.
 * Alle Getter (getWeightGrams etc.) sind thread-sicher via Mutex.
 */
class Scale {
public:
    /**
     * @brief Konstruktor.
     * @param config Referenz auf den ConfigManager fuer persistente Kalibrierung.
     */
    explicit Scale(ConfigManager& config);

    /**
     * @brief HX711 initialisieren und Kalibrierung aus NVS laden.
     * @return true wenn HX711 bereit, false bei Fehler.
     */
    bool begin();

    /**
     * @brief Hauptschleife fuer den ScaleTask. Pollt den HX711 non-blocking.
     *
     * Muss in einer Endlosschleife aus dem FreeRTOS-Task aufgerufen werden.
     */
    void taskLoop();

    /**
     * @brief Aktuelles geglaettetes Gewicht in Gramm (thread-sicher).
     * @return Gewicht in Gramm.
     */
    float getWeightGrams() const;

    /**
     * @brief Aktuelles ungeglaettetes Gewicht fuer schnelle Reaktion.
     * @return Rohgewicht in Gramm.
     */
    float getRawWeightGrams() const;

    /**
     * @brief Pruefen ob die Waage stabil ist.
     * @param toleranceG Toleranz in Gramm (default: 0.5g).
     * @return true wenn Gewicht innerhalb der Toleranz stabil.
     */
    bool isStable(float toleranceG = 0.5f) const;

    /**
     * @brief Pruefen ob der HX711 betriebsbereit ist.
     * @return true wenn initialisiert und Daten verfuegbar.
     */
    bool isReady() const;

    /**
     * @brief Tara ausfuehren (aktuelles Gewicht als Nullpunkt).
     */
    void tare();

    /**
     * @brief Kalibrierung mit bekanntem Gewicht (Schritt 2).
     * @param knownWeightG Gewicht des Kalibriergewichts in Gramm.
     */
    void calibrate(float knownWeightG);

    /**
     * @brief Kalibrierungsdaten in NVS speichern.
     */
    void saveCalibration();

    /**
     * @brief Kalibrierungsdaten aus NVS laden.
     */
    void loadCalibration();

    /**
     * @brief Kalibrierfaktor auslesen.
     * @return Aktueller Kalibrierfaktor.
     */
    float getCalibrationFactor();

    /**
     * @brief Kalibrierfaktor setzen (z.B. nach Laden aus NVS).
     * @param factor Neuer Kalibrierfaktor.
     */
    void setCalibrationFactor(float factor);

private:
    HX711_ADC hx711_;               ///< HX711_ADC Treiberinstanz
    ConfigManager& config_;         ///< Referenz auf ConfigManager
    mutable SemaphoreHandle_t dataMutex_;  ///< Mutex fuer thread-sicheren Zugriff

    float currentWeight_;           ///< Geglaettetes Gewicht (hinter Mutex)
    float rawWeight_;               ///< Ungeglaettetes Gewicht (hinter Mutex)
    bool stable_;                   ///< Stabilitaetsflag
    bool ready_;                    ///< HX711 betriebsbereit

    float lastStableWeight_;        ///< Letztes stabiles Gewicht
    uint32_t stableStartMs_;        ///< Zeitpunkt ab dem Gewicht stabil
    bool tareRequested_;            ///< Flag fuer asynchrone Tara
    bool calibrateRequested_;       ///< Flag fuer asynchrone Kalibrierung
    float calibrateKnownWeight_;    ///< Bekanntes Gewicht fuer Kalibrierung
};
