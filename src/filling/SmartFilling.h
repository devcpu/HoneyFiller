/**
 * @file SmartFilling.h
 * @brief Adaptiver Fuell-Algorithmus mit Drip-Learning und Konsistenz-Erkennung.
 *
 * SmartFilling ist das "Gehirn" der automatischen Fuellung:
 * - Lernt den Nachlauf (Drip) per Exponential Moving Average (EMA)
 * - Erkennt die Honig-Konsistenz aus den ersten Messungen
 * - Berechnet optimale Fuellwinkel fuer ~15s Fuellzeit
 * - Liefert Safety-Checks (zu schnelle Fuellung -> sofort Feinfuellung)
 *
 * Wird nicht als eigener Task ausgefuehrt, sondern von der
 * FillingStateMachine synchron aufgerufen.
 */

#pragma once

#include "FillingTypes.h"
#include "config/ConfigManager.h"
#include <cstdint>

/**
 * @class SmartFilling
 * @brief Adaptives Fuell-System mit Lernfaehigkeit.
 *
 * Verwendung:
 * @code
 *   SmartFilling smart(config);
 *   // Nach Ventil-Oeffnung:
 *   smart.recordFlowSample(weight, elapsedMs);
 *   if (smart.shouldEmergencyFine(filledPct, elapsedMs, readings)) { ... }
 *   // Nach Ventil-Schliessung + 3s Cooldown:
 *   smart.recordDrip(dripAmount);
 *   float cutoff = smart.getCutoffWeight(targetWeight);
 * @endcode
 */
class SmartFilling {
public:
    /**
     * @brief Konstruktor.
     * @param config Referenz auf ConfigManager.
     */
    explicit SmartFilling(ConfigManager& config);

    /**
     * @brief Drip-Menge nach einer Fuellung aufzeichnen (EMA-Update).
     *
     * Wird aufgerufen nachdem der 3s-Cooldown abgelaufen ist und
     * das finale Gewicht feststeht.
     * @param dripAmountG Nachlauf in Gramm (finalWeight - weightAtClose).
     */
    void recordDrip(float dripAmountG);

    /**
     * @brief Vorhergesagter Nachlauf in Gramm.
     * @return EMA-geglaetteter Drip-Wert.
     */
    float getPredictedDripG() const;

    /**
     * @brief Cutoff-Gewicht berechnen (wann Ventil schliessen).
     * @param targetWeight Zielgewicht in Gramm.
     * @return Gewicht bei dem das Ventil geschlossen werden soll.
     */
    float getCutoffWeight(float targetWeight) const;

    /**
     * @brief Flow-Sample waehrend der Fuellung aufzeichnen.
     *
     * Wird nach jeder stabilen Gewichtsmessung nach Ventil-Oeffnung aufgerufen.
     * @param weightG Aktuelles Netto-Gewicht in Gramm.
     * @param elapsedMs Millisekunden seit Ventil-Oeffnung.
     */
    void recordFlowSample(float weightG, uint32_t elapsedMs);

    /**
     * @brief Konsistenz aus den bisherigen Flow-Samples analysieren.
     * @return Konsistenz-Profil mit empfohlenen Winkeln und Schwellen.
     */
    ConsistencyProfile analyzeConsistency() const;

    /**
     * @brief Alle Lern-Daten zuruecksetzen (nach Neustart/Reset).
     */
    void reset();

    /**
     * @brief Safety-Check: Sofort auf Feinfuellung wechseln?
     *
     * Prueft ob der Honig zu schnell fliesst:
     * - >20% gefuellt nach 3. Messung
     * - >30% gefuellt nach 1 Sekunde
     *
     * @param filledPct Aktueller Fuellgrad (0.0 - 1.0).
     * @param elapsedMs Millisekunden seit Ventil-Oeffnung.
     * @param readingCount Anzahl bisheriger Gewichtsmessungen.
     * @return true wenn sofort auf Feinfuellung gewechselt werden soll.
     */
    bool shouldEmergencyFine(float filledPct, uint32_t elapsedMs, int readingCount) const;

    /**
     * @brief Optimalen Fuellwinkel fuer die Ziel-Fuellzeit berechnen.
     * @param targetTimeS Gewuenschte Fuellzeit in Sekunden (default: 15s).
     * @return Empfohlener Servo-Winkel.
     */
    int suggestFillAngle(float targetTimeS = 15.0f) const;

    /**
     * @brief Aktuelle Flow-Rate in g/s (aus den letzten Samples).
     * @return Flow-Rate oder 0 wenn nicht genug Daten.
     */
    float getCurrentFlowRate() const;

    /**
     * @brief Anzahl aufgezeichneter Flow-Samples.
     * @return Sample-Count (0 bis MAX_FLOW_SAMPLES).
     */
    int getFlowSampleCount() const { return flowSampleCount_; }

    /**
     * @brief Wurde bereits mindestens ein Drip aufgezeichnet?
     * @return true wenn Drip-Daten vorhanden.
     */
    bool hasDripData() const { return dripInitialized_; }

private:
    ConfigManager& config_;         ///< Referenz auf Konfiguration

    // --- Drip-Learning (EMA) ---
    float dripEma_;                 ///< Exponential Moving Average des Nachlaufs
    bool dripInitialized_;          ///< Wurde der EMA schon mit echten Daten initialisiert?

    // --- Flow-Samples (Konsistenz-Erkennung) ---
    static constexpr int MAX_FLOW_SAMPLES = 16;

    struct FlowSample {
        float weightG;              ///< Netto-Gewicht zum Zeitpunkt
        uint32_t elapsedMs;         ///< ms seit Ventil-Oeffnung
    };

    FlowSample flowSamples_[MAX_FLOW_SAMPLES];  ///< Ring-Buffer
    int flowSampleCount_;           ///< Anzahl aufgezeichneter Samples
    int currentFillAngle_;          ///< Aktueller Winkel waehrend der Messung

    /**
     * @brief Drip-Wert auf sinnvollen Bereich clampen.
     * @param drip Roher Drip-Wert.
     * @param targetWeight Aktuelles Zielgewicht.
     * @return Geclampter Drip-Wert.
     */
    float clampDrip(float drip, float targetWeight) const;
};
