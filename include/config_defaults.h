/**
 * @file config_defaults.h
 * @brief Compile-time defaults for configuration values.
 *
 * These values are used when no NVS entry exists
 * (initial commissioning / factory reset).
 */

#pragma once

// --- Servo Angles (Degrees) ---
#define DEFAULT_SERVO_MIN_ANGLE       0
#define DEFAULT_SERVO_MAX_ANGLE     180
#define DEFAULT_FILL_ANGLE_MAX       90
#define DEFAULT_FILL_ANGLE_MIN       20
#define DEFAULT_FINE_ANGLE           10

// --- Filling ---
#define DEFAULT_TARGET_WEIGHT      500.0f   // grams
#define DEFAULT_EMPTY_GLASS_WEIGHT 222.0f   // grams (DIB 500g jar)
#define DEFAULT_GLASS_TOLERANCE     10.0f   // grams +/- for jar detection
#define DEFAULT_FINE_THRESHOLD_PCT   0.87f  // Switch to fine filling at 87% of target weight

// --- Timing ---
#define DEFAULT_COOLDOWN_MS         3000    // 3 seconds cooldown after closing
#define DEFAULT_TARGET_FILL_TIME_S  15.0f   // Target: 15 seconds fill time
#define DEFAULT_STALL_TIMEOUT_MS    5000    // 5 seconds without weight change = panic

// --- Smart Filling ---
#define DEFAULT_DRIP_ALPHA           0.3f   // EMA smoothing factor for drip learning
#define DEFAULT_INITIAL_DRIP_PCT     0.05f  // 5% initial drip estimate
#define DEFAULT_DRIP_MIN_G           1.0f   // Minimum drip value
#define DEFAULT_DRIP_MAX_PCT         0.15f  // Maximum drip = 15% of target weight
#define DEFAULT_CAUTIOUS_START_ANGLE 20     // Starting angle for unknown consistency
#define DEFAULT_ANGLE_INCREMENT       5     // Angle increment for slow flow

// --- Safety ---
#define DEFAULT_WEIGHT_DROP_LIMIT   10.0f   // grams -- weight drop = panic
#define DEFAULT_OVERSHOOT_LIMIT     10.0f   // grams over target weight = panic
#define DEFAULT_WATCHDOG_TIMEOUT_S     3    // Watchdog timeout in seconds

// --- WiFi ---
#define DEFAULT_AP_SSID           "HoneyFiller"
#define DEFAULT_AP_PASSWORD       "honey1234"

// --- Scale ---
#define DEFAULT_SCALE_SAMPLES        80     // HX711 sample rate (80 SPS)
#define DEFAULT_SCALE_STABLE_TOL      0.5f  // grams tolerance for "stable"
#define DEFAULT_SCALE_STABLE_MS     500     // ms stable for tare confirmation

// --- Touch ---
#define DEFAULT_TOUCH_THRESHOLD      40     // Capacitive touch threshold
#define DEFAULT_TOUCH_DEBOUNCE_MS   200     // Debounce time in ms

// --- Buzzer ---
#define DEFAULT_BUZZER_FREQ        2700     // Hz
#define DEFAULT_BUZZER_BEEP_MS      100     // Single beep duration
#define DEFAULT_BUZZER_PAUSE_MS     100     // Pause between beeps

// --- LEDC Channel Assignment (central, avoids conflicts) ---
// ESP32Servo uses channels 0-3 internally
#define LEDC_CHANNEL_BUZZER          4      // Buzzer PWM

// --- FreeRTOS Task Priorities ---
#define PRIORITY_SAFETY              22
#define PRIORITY_SCALE               18
#define PRIORITY_FILLING             15
#define PRIORITY_INPUT               12
#define PRIORITY_DISPLAY              5
#define PRIORITY_WS_BROADCAST         4
#define PRIORITY_COMMS                3
