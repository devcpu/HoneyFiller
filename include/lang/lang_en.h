/**
 * @file lang_en.h
 * @brief English language strings for the Honey Filling Machine.
 */

#pragma once

// --- General ---
#define STR_APP_NAME            "Honey Filling Machine"
#define STR_VERSION             "Version"
#define STR_OK                  "OK"
#define STR_ERROR               "Error"
#define STR_SAVE                "Save"
#define STR_CANCEL              "Cancel"

// --- Modes ---
#define STR_MODE_STOPPED        "Stopped"
#define STR_MODE_MANUAL         "Manual"
#define STR_MODE_AUTOMATIC      "Automatic"
#define STR_MODE_PANIC          "PANIC STOP"

// --- Filling process ---
#define STR_FILLING_IDLE        "Ready"
#define STR_FILLING_GLASS_DET   "Glass detected"
#define STR_FILLING_TARING      "Taring..."
#define STR_FILLING_MAIN        "Main fill"
#define STR_FILLING_FINE        "Fine fill"
#define STR_FILLING_CLOSING     "Closing..."
#define STR_FILLING_COOLDOWN    "Cooldown"
#define STR_FILLING_COMPLETE    "Complete"
#define STR_FILLING_REMOVED     "Glass removed"

// --- Display ---
#define STR_WEIGHT              "Weight"
#define STR_HONEY               "Honey"
#define STR_TOTAL               "Total"
#define STR_TARGET              "Target"
#define STR_JAR_COUNT           "Count"
#define STR_BATCH               "Batch"
#define STR_DATE                "Date"

// --- Safety ---
#define STR_PANIC_TOUCH         "Panic stop (touch)"
#define STR_PANIC_STALL         "No flow"
#define STR_PANIC_DROP          "Weight drop"
#define STR_PANIC_OVERSHOOT     "Overfill"
#define STR_PANIC_WATCHDOG      "Watchdog"
#define STR_PANIC_SYSTEM        "System error"

// --- Buttons ---
#define STR_BTN_START           "Start"
#define STR_BTN_FINE            "Fine"
#define STR_BTN_CLOSE           "Close"
#define STR_BTN_BOOK            "Book jar"
#define STR_BTN_ALARM_STOP      "Alarm stop"

// --- Configuration ---
#define STR_CFG_NETWORK         "Network"
#define STR_CFG_MQTT            "MQTT"
#define STR_CFG_API             "API Server"
#define STR_CFG_SERVO           "Servo"
#define STR_CFG_FILLING         "Filling"
#define STR_CFG_CALIBRATE       "Calibrate scale"
#define STR_CFG_SYSTEM          "System"

// --- Calibration ---
#define STR_CAL_STEP1           "Step 1: Empty scale"
#define STR_CAL_STEP2           "Step 2: Place calibration weight"
#define STR_CAL_EMPTY_GLASS     "Weigh empty glass"
#define STR_CAL_TARE            "Empty scale"
#define STR_CAL_CALIBRATE       "Calibrate now"

// --- Serial output ---
#define STR_SERIAL_BOOT         "Honey Filling Machine started"
#define STR_SERIAL_SCALE_READY  "Scale ready"
#define STR_SERIAL_SERVO_READY  "Servo ready"
#define STR_SERIAL_WIFI_AP      "WiFi AP started"
#define STR_SERIAL_WIFI_CONN    "WiFi connected"
