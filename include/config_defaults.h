/**
 * @file config_defaults.h
 * @brief Compile-time Defaults fuer Konfigurationswerte.
 *
 * Diese Werte werden verwendet, wenn kein NVS-Eintrag vorhanden ist
 * (Erstinbetriebnahme / Factory-Reset).
 */

#pragma once

// --- Servo Winkel (Grad) ---
#define DEFAULT_SERVO_MIN_ANGLE       0
#define DEFAULT_SERVO_MAX_ANGLE     180
#define DEFAULT_FILL_ANGLE_MAX       90
#define DEFAULT_FILL_ANGLE_MIN       20
#define DEFAULT_FINE_ANGLE           10

// --- Abfuellung ---
#define DEFAULT_TARGET_WEIGHT      500.0f   // Gramm
#define DEFAULT_EMPTY_GLASS_WEIGHT 160.0f   // Gramm (DIB 500g Glas)
#define DEFAULT_GLASS_TOLERANCE     20.0f   // Gramm +/- fuer Glas-Erkennung
#define DEFAULT_FINE_THRESHOLD_PCT   0.87f  // Bei 87% des Zielgewichts auf Feinfuellung

// --- Timing ---
#define DEFAULT_COOLDOWN_MS         3000    // 3 Sekunden Cooldown nach Schliessen
#define DEFAULT_TARGET_FILL_TIME_S  15.0f   // Ziel: 15 Sekunden Fuellzeit
#define DEFAULT_STALL_TIMEOUT_MS    5000    // 5 Sekunden ohne Gewichtsaenderung = Panic

// --- Smart Filling ---
#define DEFAULT_DRIP_ALPHA           0.3f   // EMA-Glaettungsfaktor fuer Drip-Learning
#define DEFAULT_INITIAL_DRIP_PCT     0.05f  // 5% initiale Drip-Schaetzung
#define DEFAULT_DRIP_MIN_G           1.0f   // Minimaler Drip-Wert
#define DEFAULT_DRIP_MAX_PCT         0.15f  // Maximaler Drip = 15% des Zielgewichts
#define DEFAULT_CAUTIOUS_START_ANGLE 20     // Startwinkel bei unbekannter Konsistenz
#define DEFAULT_ANGLE_INCREMENT       5     // Winkel-Erhoehung bei langsamem Flow

// --- Sicherheit ---
#define DEFAULT_WEIGHT_DROP_LIMIT   10.0f   // Gramm — Gewichtsabfall = Panic
#define DEFAULT_OVERSHOOT_LIMIT     10.0f   // Gramm ueber Zielgewicht = Panic
#define DEFAULT_WATCHDOG_TIMEOUT_S     3    // Watchdog-Timeout in Sekunden

// --- WiFi ---
#define DEFAULT_AP_SSID           "HoneyFiller"
#define DEFAULT_AP_PASSWORD       "honey1234"

// --- Scale ---
#define DEFAULT_SCALE_SAMPLES        80     // HX711 Sample-Rate (80 SPS)
#define DEFAULT_SCALE_STABLE_TOL      0.5f  // Gramm Toleranz fuer "stabil"
#define DEFAULT_SCALE_STABLE_MS     500     // ms stabil fuer Tara-Bestaetigung

// --- Touch ---
#define DEFAULT_TOUCH_THRESHOLD      40     // Kapazitiver Touch-Schwellwert
#define DEFAULT_TOUCH_DEBOUNCE_MS   200     // Entprellzeit in ms

// --- Buzzer ---
#define DEFAULT_BUZZER_FREQ        2700     // Hz
#define DEFAULT_BUZZER_BEEP_MS      100     // Einzelne Beep-Dauer
#define DEFAULT_BUZZER_PAUSE_MS     100     // Pause zwischen Beeps

// --- FreeRTOS Task Priorities ---
#define PRIORITY_SAFETY              22
#define PRIORITY_SCALE               18
#define PRIORITY_FILLING             15
#define PRIORITY_INPUT               12
#define PRIORITY_DISPLAY              5
#define PRIORITY_WS_BROADCAST         4
#define PRIORITY_COMMS                3
