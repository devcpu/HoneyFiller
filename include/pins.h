/**
 * @file pins.h
 * @brief Pin definitions for the Honey Filling Machine.
 *
 * All pins can be overridden via platformio.ini build flags,
 * e.g. -DPIN_SERVO=19. The values defined here are sensible defaults.
 */

#pragma once

// --- HX711 Load Cell ---
#ifndef PIN_HX711_DOUT
#define PIN_HX711_DOUT  5
#endif
#ifndef PIN_HX711_SCK
#define PIN_HX711_SCK   17
#endif

// --- Servo ---
#ifndef PIN_SERVO
#define PIN_SERVO        33
#endif

// --- I2C (SSD1309 Display) ---
#ifndef PIN_I2C_SDA
#define PIN_I2C_SDA      21
#endif
#ifndef PIN_I2C_SCL
#define PIN_I2C_SCL      22
#endif
#ifndef OLED_I2C_ADDR
#define OLED_I2C_ADDR    0x3C  ///< Fallback if auto-detection fails (0x3C or 0x3D)
#endif

// --- Touch Sensors (ESP32 capacitive touch pins) ---
#ifndef PIN_TOUCH_PANIC
#define PIN_TOUCH_PANIC   4   // T0 = GPIO4
#endif
#ifndef PIN_TOUCH_OPEN
#define PIN_TOUCH_OPEN   15   // T3 = GPIO15
#endif
#ifndef PIN_TOUCH_CLOSE
#define PIN_TOUCH_CLOSE  13   // T4 = GPIO13
#endif
#ifndef PIN_TOUCH_MODE
#define PIN_TOUCH_MODE   12   // T5 = GPIO12
#endif

// --- LEDs ---
#ifndef PIN_LED_GREEN
#define PIN_LED_GREEN    25
#endif
#ifndef PIN_LED_RED
#define PIN_LED_RED      26
#endif

// --- Buzzer ---
#ifndef PIN_BUZZER
#define PIN_BUZZER       16
#endif
