/**
 * @file Display.cpp
 * @brief Implementierung der OLED-Display Steuerung.
 */

#include "Display.h"
#include "pins.h"
#include "lang/lang.h"
#include <Arduino.h>
#include <cstring>

bool Display::begin() {
    mutex_ = xSemaphoreCreateMutex();
    if (!mutex_) return false;

    memset(&data_, 0, sizeof(data_));
    data_.mode = OperatingMode::STOPPED;
    data_.fillingState = FillingState::IDLE;
    strncpy(data_.ip, "0.0.0.0", sizeof(data_.ip));

    // U8g2 starten (bereits im Header mit Pins konstruiert)
    u8g2_.begin();
    u8g2_.setFont(u8g2_font_6x10_tf);

    // Startbildschirm
    u8g2_.clearBuffer();
    u8g2_.drawStr(10, 30, STR_APP_NAME);
    u8g2_.drawStr(10, 45, GIT_TAG);
    u8g2_.sendBuffer();

    log_i("Display initialized");
    return true;
}

void Display::taskLoop() {
    draw();
    vTaskDelay(pdMS_TO_TICKS(250));  // 4 Hz
}

void Display::setWeight(float weightG) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        data_.weight = weightG;
        xSemaphoreGive(mutex_);
    }
}

void Display::setMode(OperatingMode mode) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        data_.mode = mode;
        xSemaphoreGive(mutex_);
    }
}

void Display::setIP(const char* ip) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        strncpy(data_.ip, ip, sizeof(data_.ip) - 1);
        data_.ip[sizeof(data_.ip) - 1] = '\0';
        xSemaphoreGive(mutex_);
    }
}

void Display::setError(const char* msg) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        strncpy(data_.error, msg, sizeof(data_.error) - 1);
        data_.error[sizeof(data_.error) - 1] = '\0';
        xSemaphoreGive(mutex_);
    }
}

void Display::setProgress(float pct) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        data_.progress = pct;
        xSemaphoreGive(mutex_);
    }
}

void Display::setJarCount(uint32_t count) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        data_.jarCount = count;
        xSemaphoreGive(mutex_);
    }
}

void Display::setFillingState(FillingState state) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(5)) == pdTRUE) {
        data_.fillingState = state;
        xSemaphoreGive(mutex_);
    }
}

void Display::draw() {
    // Daten unter Mutex kopieren
    DisplayData d;
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        memcpy(&d, &data_, sizeof(d));
        xSemaphoreGive(mutex_);
    } else {
        return;
    }

    char buf[32];
    u8g2_.clearBuffer();

    // Zeile 1: IP-Adresse (oben links) + Modus (oben rechts)
    u8g2_.setFont(u8g2_font_6x10_tf);
    u8g2_.drawStr(0, 10, d.ip);

    const char* modeStr;
    switch (d.mode) {
        case OperatingMode::STOPPED:   modeStr = STR_MODE_STOPPED; break;
        case OperatingMode::MANUAL:    modeStr = STR_MODE_MANUAL; break;
        case OperatingMode::AUTOMATIC: modeStr = STR_MODE_AUTOMATIC; break;
        default:                       modeStr = "?"; break;
    }
    int modeWidth = u8g2_.getStrWidth(modeStr);
    u8g2_.drawStr(128 - modeWidth, 10, modeStr);

    // Trennlinie
    u8g2_.drawHLine(0, 13, 128);

    // Zeile 2-3: Gewicht gross
    u8g2_.setFont(u8g2_font_logisoso22_tn);
    snprintf(buf, sizeof(buf), "%.1f", d.weight);
    int weightWidth = u8g2_.getStrWidth(buf);
    u8g2_.drawStr((128 - weightWidth - 12) / 2, 42, buf);

    // "g" Einheit
    u8g2_.setFont(u8g2_font_6x10_tf);
    u8g2_.drawStr((128 - weightWidth - 12) / 2 + weightWidth + 2, 42, "g");

    // Zeile 4: Fortschrittsbalken (wenn Fuellung laeuft)
    if (d.fillingState == FillingState::FILLING_MAIN
        || d.fillingState == FillingState::FILLING_FINE) {
        u8g2_.drawFrame(0, 47, 128, 8);
        int barWidth = static_cast<int>(d.progress * 126);
        if (barWidth > 126) barWidth = 126;
        if (barWidth > 0) {
            u8g2_.drawBox(1, 48, barWidth, 6);
        }
    }

    // Zeile 5: Status + Zaehler
    u8g2_.setFont(u8g2_font_6x10_tf);

    // Fehlermeldung hat Vorrang
    if (d.error[0] != '\0') {
        u8g2_.drawStr(0, 63, d.error);
    } else {
        // Fuellstatus
        const char* stateStr;
        switch (d.fillingState) {
            case FillingState::IDLE:           stateStr = STR_FILLING_IDLE; break;
            case FillingState::GLASS_DETECTED: stateStr = STR_FILLING_GLASS_DET; break;
            case FillingState::TARING:         stateStr = STR_FILLING_TARING; break;
            case FillingState::FILLING_MAIN:   stateStr = STR_FILLING_MAIN; break;
            case FillingState::FILLING_FINE:   stateStr = STR_FILLING_FINE; break;
            case FillingState::CLOSING:        stateStr = STR_FILLING_CLOSING; break;
            case FillingState::COOLDOWN:       stateStr = STR_FILLING_COOLDOWN; break;
            case FillingState::COMPLETE:       stateStr = STR_FILLING_COMPLETE; break;
            case FillingState::GLASS_REMOVED:  stateStr = STR_FILLING_REMOVED; break;
            case FillingState::PANIC:          stateStr = STR_MODE_PANIC; break;
            default:                           stateStr = "?"; break;
        }
        u8g2_.drawStr(0, 63, stateStr);

        // Zaehler rechts
        snprintf(buf, sizeof(buf), "#%u", (unsigned)d.jarCount);
        int cntWidth = u8g2_.getStrWidth(buf);
        u8g2_.drawStr(128 - cntWidth, 63, buf);
    }

    u8g2_.sendBuffer();
}
