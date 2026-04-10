/**
 * @file Display.h
 * @brief SSD1309 128x64 OLED-Display Steuerung.
 *
 * Zeigt die wichtigsten Informationen an: IP-Adresse, aktuelles Gewicht,
 * Betriebsmodus und Fehlermeldungen. Laeuft als DisplayTask auf Core 0
 * bei niedriger Prioritaet (4 Hz Update-Rate).
 */

#pragma once

#include <U8g2lib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "pins.h"
#include "filling/FillingTypes.h"

/**
 * @class Display
 * @brief OLED-Display Verwaltung mit gecachten Anzeige-Daten.
 *
 * Alle set*()-Methoden aktualisieren nur den internen Cache.
 * Das tatsaechliche Zeichnen erfolgt in taskLoop() (4 Hz).
 */
class Display {
public:
    /**
     * @brief Display initialisieren (I2C, U8g2).
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Hauptschleife fuer den DisplayTask (4 Hz).
     */
    void taskLoop();

    /** @brief Aktuelles Gewicht setzen. */
    void setWeight(float weightG);

    /** @brief Betriebsmodus setzen. */
    void setMode(OperatingMode mode);

    /** @brief IP-Adresse setzen. */
    void setIP(const char* ip);

    /** @brief Fehlermeldung setzen (leer = kein Fehler). */
    void setError(const char* msg);

    /** @brief Fuellfortschritt setzen (0.0 - 1.0). */
    void setProgress(float pct);

    /** @brief Glaszaehler setzen. */
    void setJarCount(uint32_t count);

    /** @brief Fuellstatus setzen. */
    void setFillingState(FillingState state);

private:
    /// U8g2-Instanz — muss im Konstruktor mit Pins initialisiert werden
    U8G2_SSD1309_128X64_NONAME0_F_HW_I2C u8g2_{U8G2_R0, U8X8_PIN_NONE,
                                                  PIN_I2C_SCL, PIN_I2C_SDA};

    /// Gecachte Anzeige-Daten (von verschiedenen Tasks beschrieben)
    struct DisplayData {
        float weight;
        OperatingMode mode;
        FillingState fillingState;
        char ip[16];
        char error[32];
        float progress;
        uint32_t jarCount;
    } data_;

    mutable SemaphoreHandle_t mutex_;  ///< Mutex fuer thread-sicheren Zugriff

    /**
     * @brief Display-Inhalt zeichnen.
     */
    void draw();
};
