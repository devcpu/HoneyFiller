/**
 * @file Display.cpp
 * @brief Implementation of the OLED display control.
 */

#include "Display.h"
#include "pins.h"
#include "lang/lang.h"
#include <Arduino.h>
#include <Wire.h>
#include <cstring>

/**
 * @brief Scan I2C bus for a known OLED address (0x3C or 0x3D).
 * @return Found address, or OLED_I2C_ADDR as fallback.
 */
static uint8_t detectOledAddress() {
    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
    const uint8_t candidates[] = {0x3C, 0x3D};
    for (uint8_t addr : candidates) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            log_i("OLED detected at 0x%02X", addr);
            return addr;
        }
    }
    log_w("OLED not found on I2C — using fallback 0x%02X", OLED_I2C_ADDR);
    return OLED_I2C_ADDR;
}

bool Display::begin() {
    mutex_ = xSemaphoreCreateMutexStatic(&mutexBuf_);

    memset(&data_, 0, sizeof(data_));
    data_.mode = OperatingMode::STOPPED;
    data_.fillingState = FillingState::IDLE;
    strncpy(data_.ip, "0.0.0.0", sizeof(data_.ip));

    // Auto-detect I2C address, then initialize U8g2
    uint8_t addr = detectOledAddress();
    u8g2_.setI2CAddress(addr << 1);
    u8g2_.begin();
    u8g2_.setFont(u8g2_font_6x10_tf);

    // Splash screen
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
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        data_.weight = weightG;
        xSemaphoreGive(mutex_);
    }
}

void Display::setAbsoluteWeight(float weightG) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        data_.absoluteWeight = weightG;
        xSemaphoreGive(mutex_);
    }
}

void Display::setMode(OperatingMode mode) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        data_.mode = mode;
        xSemaphoreGive(mutex_);
    }
}

void Display::setIP(const char* ip) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        strncpy(data_.ip, ip, sizeof(data_.ip) - 1);
        data_.ip[sizeof(data_.ip) - 1] = '\0';
        xSemaphoreGive(mutex_);
    }
}

void Display::setError(const char* msg) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        strncpy(data_.error, msg, sizeof(data_.error) - 1);
        data_.error[sizeof(data_.error) - 1] = '\0';
        xSemaphoreGive(mutex_);
    }
}

void Display::setProgress(float pct) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        data_.progress = pct;
        xSemaphoreGive(mutex_);
    }
}

void Display::setJarCount(uint32_t count) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        data_.jarCount = count;
        xSemaphoreGive(mutex_);
    }
}

void Display::setFillingState(FillingState state) {
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(50)) == pdTRUE) {
        data_.fillingState = state;
        xSemaphoreGive(mutex_);
    }
}

void Display::draw() {
    // Copy data under mutex
    DisplayData d;
    if (xSemaphoreTake(mutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        memcpy(&d, &data_, sizeof(d));
        xSemaphoreGive(mutex_);
    } else {
        return;
    }

    char buf[32];
    u8g2_.clearBuffer();

    // Row 1: IP address (top left) + mode (top right)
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

    // Separator line
    u8g2_.drawHLine(0, 13, 128);

    // Row 2-3: Fill weight (net) in large font
    u8g2_.setFont(u8g2_font_logisoso22_tn);
    snprintf(buf, sizeof(buf), "%.1f", d.weight);
    int weightWidth = u8g2_.getStrWidth(buf);
    u8g2_.drawStr((128 - weightWidth - 12) / 2, 38, buf);

    // "g" unit next to fill weight
    u8g2_.setFont(u8g2_font_6x10_tf);
    u8g2_.drawStr((128 - weightWidth - 12) / 2 + weightWidth + 2, 38, "g");

    // Row 3b: Absolute physical weight (small, below fill weight)
    snprintf(buf, sizeof(buf), "%.0fg", d.absoluteWeight);
    int absWidth = u8g2_.getStrWidth(buf);
    u8g2_.drawStr((128 - absWidth) / 2, 49, buf);

    // Row 4: Progress bar (when filling is active)
    if (d.fillingState == FillingState::FILLING_MAIN
        || d.fillingState == FillingState::FILLING_FINE) {
        u8g2_.drawFrame(0, 52, 128, 7);
        int barWidth = static_cast<int>(d.progress * 126);
        if (barWidth > 126) barWidth = 126;
        if (barWidth > 0) {
            u8g2_.drawBox(1, 53, barWidth, 5);
        }
    }

    // Row 5: Status + counter
    u8g2_.setFont(u8g2_font_6x10_tf);

    // Error message takes priority
    if (d.error[0] != '\0') {
        u8g2_.drawStr(0, 63, d.error);
    } else {
        // Filling state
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

        // Counter on the right
        snprintf(buf, sizeof(buf), "#%u", (unsigned)d.jarCount);
        int cntWidth = u8g2_.getStrWidth(buf);
        u8g2_.drawStr(128 - cntWidth, 63, buf);
    }

    u8g2_.sendBuffer();
}
