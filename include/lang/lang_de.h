/**
 * @file lang_de.h
 * @brief Deutsche Sprachstrings fuer die Honey Filling Machine.
 */

#pragma once

// --- Allgemein ---
#define STR_APP_NAME            "Honig-Abfuellmaschine"
#define STR_VERSION             "Version"
#define STR_OK                  "OK"
#define STR_ERROR               "Fehler"
#define STR_SAVE                "Speichern"
#define STR_CANCEL              "Abbrechen"

// --- Modi ---
#define STR_MODE_STOPPED        "Gestoppt"
#define STR_MODE_MANUAL         "Handbetrieb"
#define STR_MODE_AUTOMATIC      "Automatik"
#define STR_MODE_PANIC          "NOTAUS"

// --- Fuellvorgang ---
#define STR_FILLING_IDLE        "Bereit"
#define STR_FILLING_GLASS_DET   "Glas erkannt"
#define STR_FILLING_TARING      "Tariere..."
#define STR_FILLING_MAIN        "Hauptfuellung"
#define STR_FILLING_FINE        "Feinfuellung"
#define STR_FILLING_CLOSING     "Schliesse..."
#define STR_FILLING_COOLDOWN    "Nachlauf"
#define STR_FILLING_COMPLETE    "Fertig"
#define STR_FILLING_REMOVED     "Glas entnommen"

// --- Anzeige ---
#define STR_WEIGHT              "Gewicht"
#define STR_HONEY               "Honig"
#define STR_TOTAL               "Summe"
#define STR_TARGET              "Ziel"
#define STR_JAR_COUNT           "Anzahl"
#define STR_BATCH               "Charge"
#define STR_DATE                "Datum"

// --- Sicherheit ---
#define STR_PANIC_TOUCH         "Notaus (Touch)"
#define STR_PANIC_STALL         "Kein Durchfluss"
#define STR_PANIC_DROP          "Gewichtsabfall"
#define STR_PANIC_OVERSHOOT     "Ueberfuellung"
#define STR_PANIC_WATCHDOG      "Watchdog"
#define STR_PANIC_SYSTEM        "Systemfehler"

// --- Buttons ---
#define STR_BTN_START           "Start"
#define STR_BTN_FINE            "Fein"
#define STR_BTN_CLOSE           "Schliessen"
#define STR_BTN_BOOK            "Glas buchen"
#define STR_BTN_ALARM_STOP      "Alarmstop"

// --- Konfiguration ---
#define STR_CFG_NETWORK         "Netzwerk"
#define STR_CFG_MQTT            "MQTT"
#define STR_CFG_API             "API-Server"
#define STR_CFG_SERVO           "Servo"
#define STR_CFG_FILLING         "Abfuellung"
#define STR_CFG_CALIBRATE       "Waage kalibrieren"
#define STR_CFG_SYSTEM          "System"

// --- Kalibrierung ---
#define STR_CAL_STEP1           "Schritt 1: Waage leer"
#define STR_CAL_STEP2           "Schritt 2: Kalibriergewicht auflegen"
#define STR_CAL_EMPTY_GLASS     "Leerglas auswiegen"
#define STR_CAL_TARE            "Waage leer"
#define STR_CAL_CALIBRATE       "Jetzt kalibrieren"

// --- Serial-Ausgabe ---
#define STR_SERIAL_BOOT         "Honig-Abfuellmaschine gestartet"
#define STR_SERIAL_SCALE_READY  "Waage bereit"
#define STR_SERIAL_SERVO_READY  "Servo bereit"
#define STR_SERIAL_WIFI_AP      "WiFi AP gestartet"
#define STR_SERIAL_WIFI_CONN    "WiFi verbunden"
