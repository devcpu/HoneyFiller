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
#define DEFAULT_GLASS_TOLERANCE     15.0f   // grams +/- for jar detection
#define DEFAULT_FINE_THRESHOLD_PCT   0.87f  // Switch to fine filling at 87% of target weight

// --- Timing ---
#define DEFAULT_COOLDOWN_MS         5000    // 5 seconds cooldown after closing
#define DEFAULT_TARGET_FILL_TIME_S  20.0f   // Target total fill duration in seconds
#define DEFAULT_STALL_TIMEOUT_MS    10000    // 10 seconds without weight change = panic

// --- FSM Timing ---
#define DEFAULT_GLASS_DETECT_STABLE_MS   500    // Wait for stable glass on/off detection
#define DEFAULT_TARE_WAIT_MS             100    // processTaring: window to issue tare command
#define DEFAULT_TARE_TOLERANCE_G         2.0f   // Tare success threshold: |weight| < this
#define DEFAULT_TARE_TIMEOUT_MS          5000   // Tare abort timeout
#define DEFAULT_TASK_CYCLE_FILLING_MS    20     // FillingTask cycle time (50 Hz)
#define DEFAULT_COMPLETE_REMOVE_RATIO    0.5f   // Glass-removal threshold: weight < expected * ratio

// --- Smart Filling ---
#define DEFAULT_DRIP_ALPHA                  0.3f  // EMA smoothing factor for drip learning
#define DEFAULT_INITIAL_DRIP_G             10.0f  // First jar: conservative estimate (adapts via EMA after jar 1)
#define DEFAULT_DRIP_MIN_G                  1.0f  // Minimum drip value (clamp floor) — bias toward slight overfill
#define DEFAULT_DRIP_MAX_G                 15.0f  // Maximum drip — covers thick honey (up to 15g post-close drip)
#define DEFAULT_CAUTIOUS_START_ANGLE        30    // Starting angle for unknown consistency
#define DEFAULT_ANGLE_INCREMENT              5    // Angle adjustment step (±5° feedback loop)
#define DEFAULT_FILL_CHARACTERIZATION_PCT  0.20f  // Phase 2 starts at 20% fill
#define DEFAULT_FILL_INCREASE_STOP_PCT     0.70f  // Above 70%: angle can only decrease, not increase
#define DEFAULT_FINE_FILL_BUFFER_G         70.0f  // Minimum buffer before target weight for fine fill switch
#define DEFAULT_FINE_FILL_BUFFER_PCT        0.10f // Relative buffer: use max(BUFFER_G, target * PCT)
#define DEFAULT_FINE_FILL_TIME_S            5.0f  // Target fine-fill duration in seconds
#define DEFAULT_FINE_ANGLE_MIN               5    // Minimum fine fill angle (absolute lower bound)
#define DEFAULT_EMERGENCY_FLOW_FACTOR       5.0f  // Emergency angle reduction when flow > 5× target rate
#define DEFAULT_FLOW_TOLERANCE_BAND        0.75f  // Feedback dead-band: increase angle only if flow < target * BAND
#define DEFAULT_ANGLE_ADJUST_INTERVAL_MS   2000   // Flow feedback: servo angle adjustment interval
#define DEFAULT_PHASE1_START_DELAY_MS      5000   // Phase 1 (thick honey): wait before first angle increase
#define DEFAULT_MIN_FLOW_GRAMS_S           0.5f   // Minimum measurable flow rate in g/s (below = no flow)
#define DEFAULT_FINE_FILL_MAX_TIME_MS     20000   // Fine fill: if longer than this → increase fineAngle +5° for next jar
#define DEFAULT_FLOW_WINDOW_SIZE            3     // Sliding window size for recent flow rate calculation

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

// --- Hardware ---
#define DEFAULT_HX711_INIT_MS            2000   // HX711 startup stabilization time
#define DEFAULT_SERVO_PULSE_MIN_US        500   // Servo pulse width minimum (µs)
#define DEFAULT_SERVO_PULSE_MAX_US       2400   // Servo pulse width maximum (µs)

// --- Network ---
#define DEFAULT_WIFI_CONNECT_TIMEOUT_MS  15000  // WiFi client connect timeout
#define DEFAULT_NTP_SYNC_TIMEOUT_MS       3000  // NTP sync timeout
#define DEFAULT_VALID_EPOCH_THRESHOLD  1000000000UL  // Unix epoch threshold for "time is valid"

// --- OTA ---
#define DEFAULT_OTA_ROLLBACK_MS          30000  // Auto-rollback timer after OTA update

// --- FreeRTOS Task Priorities ---
#define PRIORITY_SAFETY              22
#define PRIORITY_SCALE               18
#define PRIORITY_FILLING             15
#define PRIORITY_INPUT               12
#define PRIORITY_DISPLAY              5
#define PRIORITY_WS_BROADCAST         4
#define PRIORITY_COMMS                3
#define PRIORITY_SERIAL               2
