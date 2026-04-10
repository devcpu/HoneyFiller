# Code-Review Findings — Honey Filling Machine

**Datum:** 2026-04-10
**Scope:** Alle 12 Module + main.cpp + Web-Frontend + Build-System + Dokumentation
**Methode:** Automatisierte Exploration aller Quelldateien, manuelle Verifikation kritischer Stellen

---

## HIGH

### #1 — Config-Save ueberschreibt Passwoerter mit Leerstrings

**Dateien:** `data/js/config.js:24-28`, `src/web/HoneyWebServer.cpp:248-291`

**Problem:** Das Frontend definiert ALLE Config-Felder in einem Array (Zeile 3-7), inklusive
`mqttPassword` und `apiToken`. Der GET-Endpoint `/api/config` gibt diese Felder
korrekt NICHT zurueck (verifiziert: `HoneyWebServer.cpp:212-223`). Beim Laden der
Config-Seite bleiben die Passwort-Felder daher leer.

Beim Speichern sendet `saveConfig()` jedoch ALLE Felder — auch die leeren
Passwort-Inputs als `""`. Im Backend prueft `handlePostConfig()`:

```cpp
if (!doc["mqttPassword"].isNull()) config_.setMqttPassword(doc["mqttPassword"]);
```

Ein leerer String ist in ArduinoJson NICHT null, daher wird das gespeicherte Passwort
mit `""` ueberschrieben.

**Auswirkung:** Jedes Config-Speichern loescht MQTT-Passwort und API-Token. MQTT/API-Verbindung
bricht nach naechstem Reboot ab.

**Fix-Vorschlag:** Im Frontend leere Strings fuer Passwort-Felder nicht mitsenden:
```javascript
else if(el.value !== '') data[f] = el.value;
```
Oder im Backend leere Strings fuer Passwort-Felder ignorieren.

---

### #2 — Keine Input-Validierung auf REST-Endpoints

**Datei:** `src/web/HoneyWebServer.cpp:253-291`, `src/config/ConfigManager.cpp:162ff`

**Problem:** POST `/api/config` akzeptiert beliebige Werte ohne Bounds-Checks:

| Feld | Akzeptiert | Sinnvoller Bereich |
|------|-----------|-------------------|
| `servoMin/Max` | -999999 bis 999999 | 0-180 |
| `fillAngleMax/Min` | beliebig | servoMin bis servoMax |
| `fineAngle` | beliebig | 0 bis fillAngleMin |
| `targetWeight` | negativ moeglich | > 0 |
| `fineThresholdPct` | -5.0, 3.0 | 0.0-1.0 |
| `glassTolerance` | negativ | > 0 |

Weder `HoneyWebServer` noch `ConfigManager`-Setter validieren Eingaben.

**Auswirkung:** Ungueltige Winkel koennen Servo-Schaeden verursachen. Negative Gewichte
fuehren zu undefinierten Zustaenden in der FillingStateMachine.

**Fix-Vorschlag:** Validierung in ConfigManager-Settern (single point of truth):
```cpp
void ConfigManager::setServoMin(int val) {
    cfg_.servoMin = constrain(val, 0, 180);
    prefs_.putInt("srvMin", cfg_.servoMin);
}
```

---

### #3 — OTA Boot-Bestaetigung vor Task-Erstellung

**Datei:** `src/main.cpp:349-382`

**Problem:** `otaManager.confirmBoot()` wird in Zeile 349 aufgerufen, BEVOR die 8 FreeRTOS-Tasks
erstellt werden (Zeilen 352-382).

```cpp
// 11. Confirm OTA boot (system running stable)
otaManager.confirmBoot();         // ← Zeile 349: Firmware als gueltig markiert

// --- Start FreeRTOS tasks ---
xTaskCreateStaticPinnedToCore(safetyTask, ...);   // Zeile 352
xTaskCreateStaticPinnedToCore(scaleTask, ...);     // Zeile 356
// ... 6 weitere Tasks
```

**Auswirkung:** Wenn ein OTA-Update die Firmware aktualisiert und ein Task nach Erstellung
sofort crasht, ist die neue Firmware bereits als gueltig markiert. Der 30s-Rollback-Timer
greift nicht, weil `confirmBoot()` schon gelaufen ist.

**Fix-Vorschlag:** `confirmBoot()` nach Task-Erstellung verschieben, idealerweise mit einem
Health-Check (z.B. erstes erfolgreiches Watchdog-Feed abwarten):
```cpp
// Alle Tasks erstellen...
// Dann in loop() oder nach kurzer Verzoegerung:
if (!bootConfirmed && millis() > BOOT_GRACE_MS) {
    otaManager.confirmBoot();
    bootConfirmed = true;
}
```

---

### #4 — Keine Fehlerpruefung bei Task-Erstellung

**Datei:** `src/main.cpp:352-382`

**Problem:** Alle 8 `xTaskCreateStaticPinnedToCore()`-Aufrufe ignorieren den Rueckgabewert.
Bei statischer Allokation ist ein Fehlschlag zwar unwahrscheinlich (kein Heap noetig),
aber bei fehlerhaftem Stack-Pointer oder TCB-Pointer dennoch moeglich.

```cpp
xTaskCreateStaticPinnedToCore(safetyTask, "Safety",
    sizeof(safetyTaskStack)/sizeof(StackType_t), nullptr,
    PRIORITY_SAFETY, safetyTaskStack, &safetyTaskTCB, 0);
// Kein Check auf nullptr-Rueckgabe
```

**Auswirkung:** Wenn insbesondere der Safety-Task nicht erstellt wird, laeuft das System
ohne Sicherheitsueberwachung.

**Fix-Vorschlag:**
```cpp
TaskHandle_t h = xTaskCreateStaticPinnedToCore(safetyTask, "Safety", ...);
configASSERT(h != nullptr);  // Reboot bei Fehler
```

---

## MEDIUM

### #5 — Static-Local-Flags in FillingStateMachine

**Datei:** `src/filling/FillingStateMachine.cpp:240, 332`

**Problem:** Zwei State-Handler nutzen `static bool` fuer Entry-Actions:

```cpp
void FillingStateMachine::processFillingFine() {
    static bool fineEntered = false;       // Zeile 240
    if (!fineEntered) {
        servo_.openFine();
        fineEntered = true;
    }
    // ...
    fineEntered = false;                   // Zeile 251: manueller Reset
}

void FillingStateMachine::processComplete() {
    static bool signaled = false;          // Zeile 332
    if (!signaled) {
        buzzer_.beepComplete();
        signaled = true;
    }
}
```

**Problem:** `static` Variablen ueberleben die Instanz und werden nicht automatisch zurueckgesetzt
wenn `transitionTo()` aufgerufen wird. Bei unerwarteten State-Wechseln (z.B. Panic waehrend
FILLING_FINE) koennte `fineEntered` auf `true` stehen bleiben.

**Fix-Vorschlag:** Als Member-Variablen deklarieren und in `transitionTo()` zuruecksetzen:
```cpp
// In der Klasse:
bool fineEntered_ = false;
bool completeSignaled_ = false;

void FillingStateMachine::transitionTo(FillingState newState) {
    fineEntered_ = false;
    completeSignaled_ = false;
    // ... bestehender Code
}
```

---

### #6 — Silent Mutex-Timeout in Scale-Gettern

**Datei:** `src/scale/Scale.cpp:103-128`

**Problem:** Drei Getter geben bei Mutex-Timeout Standardwerte zurueck, ohne dies zu loggen:

```cpp
float Scale::getWeightGrams() const {
    float w = 0.0f;
    if (xSemaphoreTake(dataMutex_, pdMS_TO_TICKS(10)) == pdTRUE) {
        w = currentWeight_;
        xSemaphoreGive(dataMutex_);
    }
    return w;  // 0.0f bei Timeout — ununterscheidbar von echtem Gewicht
}
```

Betroffen: `getWeightGrams()` (Zeile 103), `getRawWeightGrams()` (Zeile 112),
`isStable()` (Zeile 121).

**Auswirkung:** Die FillingStateMachine bekommt `0.0f` und interpretiert es als
"kein Gewicht auf der Waage". Koennte faelschlich Glas-Entfernung erkennen.

**Fix-Vorschlag:** `log_w()` bei Timeout, oder separates `bool` fuer Gueltigkeitsstatus.

---

### #7 — Display-Semaphore-Timeout zu kurz

**Datei:** `src/display/Display.cpp` (alle `set*()`-Methoden)

**Problem:** Alle Display-Setter nutzen `pdMS_TO_TICKS(5)` als Mutex-Timeout.
Die I2C-Uebertragung via `u8g2_.sendBuffer()` dauert ca. 10ms bei 400kHz.
Waehrend des Renderings werden eingehende `setWeight()`, `setMode()` etc.
still verworfen.

**Auswirkung:** Bei 4 Hz Render-Rate und 5 Hz WebSocket-Weight-Updates gehen
regelmaessig Display-Updates verloren. Nicht kritisch, aber das Display
zeigt veraltete Werte.

**Fix-Vorschlag:** Timeout auf `pdMS_TO_TICKS(50)` erhoehen oder Double-Buffering
mit separatem Render-Mutex implementieren.

---

### #8 — Blocking WiFi-Verbindung im Setup

**Datei:** `src/network/WifiManager.cpp:78-82`

**Problem:** `startClient()` nutzt `delay(500)` in einer Schleife (bis 30 Iterationen = 15s):

```cpp
while (WiFi.status() != WL_CONNECTED && retries < 30) {
    delay(500);   // Arduino delay(), nicht vTaskDelay()
    retries++;
}
```

**Auswirkung:** In `setup()` ist dies akzeptabel (FreeRTOS-Scheduler laeuft noch nicht).
Aber: `delay()` blockiert den gesamten Core. Wenn WiFi unerreichbar ist,
startet das System erst nach 15s. Kein Log-Output waehrend des Wartens.

**Fix-Vorschlag:** Fortschritts-Logging alle 5 Retries und ggf. frueherer Abbruch:
```cpp
if (retries % 5 == 0) log_i("WiFi connecting... (%d/30)", retries);
```

---

### #9 — Flow-Rate-Berechnung ueber gesamte Fuellzeit

**Datei:** `src/filling/SmartFilling.cpp:74-84, 164-172`

**Problem:** `getCurrentFlowRate()` und `analyzeConsistency()` berechnen die
Durchschnitts-Fliessrate von Sample[0] bis Sample[last]:

```cpp
float deltaWeight = flowSamples_[lastIdx].weightG - flowSamples_[0].weightG;
float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[0].elapsedMs) / 1000.0f;
```

Bei aendernder Viskositaet (z.B. durch Temperaturwechsel waehrend einer Fuellsession)
ist der Gesamtdurchschnitt ungenau fuer Vorhersagen.

**Auswirkung:** Die Winkel-Optimierung in `suggestFillAngle()` reagiert traege auf
Viskositaetsaenderungen. Fuer den typischen Heimgebrauch (gleichmaessige Raumtemperatur)
vermutlich ausreichend.

**Hinweis:** Die EMA-basierte Drip-Berechnung (`recordDrip()`) ist davon nicht
betroffen — diese lernt korrekt adaptiv.

---

### #10 — Endpoint-Anzahl in AGENTS.md falsch

**Datei:** `AGENTS.md`

**Problem:** Dokumentiert: "REST API (15 endpoints)". Tatsaechlich: 17 Endpoints.

Fehlende in der Zaehlung:
- `/api/expert/adjust` (POST)
- `/api/update` (POST, OTA)

**Fix:** Zahl in AGENTS.md auf 17 korrigieren.

---

### #11 — String-Allokation im WebServer

**Datei:** `src/web/HoneyWebServer.cpp`

**Problem:** JSON-Responses nutzen `String` fuer ArduinoJson-Serialisierung.
Dies alloziert Heap-Speicher fuer jeden HTTP-Response.

**Auswirkung:** Nicht im 50Hz-Hot-Path (Filling/Scale), daher keine unmittelbare
Gefahr. Bei intensiver Web-UI-Nutzung (Config-Aenderungen, Kalibrierung)
koennte Heap-Fragmentierung auftreten.

**Hinweis:** Der 5 Hz WebSocket-Broadcast nutzt korrekt einen vorallozierten
`char wsBuf_[256]` — nur die HTTP-Handler sind betroffen.

---

## LOW

### #12 — Float-Vergleich ohne Epsilon

**Datei:** `src/scale/Scale.cpp:152`

```cpp
if (factor != 0.0f && factor != 1.0f)
```

Direkter Float-Vergleich. Bei Fliesskomma-Rundung koennte `factor` z.B.
`0.9999999f` sein und den Check passieren. In der Praxis hier unkritisch,
da der Wert direkt aus NVS gelesen wird (exakte Repraesentation).

---

### #13 — Servo.attach() ohne Error-Check

**Datei:** `src/servo/ValveServo.cpp:24`

```cpp
servo_.attach(PIN_SERVO, 500, 2400);
```

Rueckgabewert wird nicht geprueft. Bei ungueltigem Pin wuerde das Servo
nicht funktionieren, ohne Fehlermeldung.

---

### #14 — LEDC-Channel hardcoded

**Datei:** `src/output/BuzzerController.cpp:12`

```cpp
static constexpr uint8_t BUZZER_LEDC_CHANNEL = 4;
```

Kein zentrales Channel-Management. Wenn ein anderes Modul zufaellig Channel 4
nutzt, gibt es Konflikte. Aktuell nutzt nur der Buzzer LEDC, daher kein Problem.

---

### #15 — Uptime-Overflow nach 49 Tagen

**Datei:** `src/sysinfo/SystemInfo.cpp`

`millis() / 1000` als `uint32_t` laeuft nach ~49.7 Tagen ueber und zeigt
Uptime 0. Fuer eine Honig-Abfuellmaschine (saisonaler Einsatz) unkritisch.

---

### #16 — OTA-Progress nicht an Frontend gemeldet

**Datei:** `src/ota/OtaManager.h/cpp`, `src/web/HoneyWebServer.cpp`

`OtaManager` implementiert `getProgress()`, aber der WebServer nutzt diese
Funktion nicht. Waehrend eines OTA-Uploads sieht der User keinen Fortschritt.
Die `update.html` zeigt nur "Uploading..." ohne Prozentanzeige.

---

### #17 — isStable() ignoriert Parameter

**Datei:** `src/scale/Scale.cpp:122`

```cpp
bool Scale::isStable(float toleranceG) const {
    (void)toleranceG;  // Parameter wird verworfen
```

Die Signatur suggeriert konfigurierbare Toleranz, aber der Wert wird ignoriert.
Stattdessen wird die Stabilitaet intern mit `DEFAULT_SCALE_STABLE_TOL` berechnet.
Entweder Parameter nutzen oder aus Signatur entfernen.

---

## DOC / LOGGING

### #18 — Fehlende Doxygen-Dokumentation in Edge-Cases

- **Display:** Mutex-Timeout-Rationale (warum 5ms?) nicht dokumentiert
- **SmartFilling:** Flow-Rate-Berechnung (Gesamt vs. gleitend) nicht erklaert
- **SystemInfo:** JSON-Feld-Struktur von `toJson()` nicht dokumentiert
- **Scale:** Verhalten bei Mutex-Timeout nicht dokumentiert

---

### #19 — Kein Logging bei NVS-Schreibfehlern

**Datei:** `src/config/ConfigManager.cpp:162ff`

Alle Setter aktualisieren erst den RAM-Cache und schreiben dann in NVS:

```cpp
void ConfigManager::setAPMode(bool ap) {
    cfg_.apMode = ap;                // RAM-Cache aktualisiert
    prefs_.putBool("apMode", ap);    // NVS-Schreibfehler wird ignoriert
}
```

`prefs_.putX()` gibt `size_t` (geschriebene Bytes) zurueck. Bei NVS-Fehler
(z.B. Partition voll) gibt die Funktion 0 zurueck — wird nicht geprueft.

**Auswirkung:** Config scheint gespeichert (RAM-Cache stimmt), geht aber beim
naechsten Reboot verloren. Kein Log-Hinweis auf das Problem.

---

## Positiv-Befunde

| Aspekt | Bewertung | Details |
|--------|-----------|---------|
| FreeRTOS-Architektur | Exzellent | Statische Stacks, korrekte Core-Zuweisung, dokumentierte Prioritaeten |
| Safety-System | Exzellent | Spinlock fuer ISR, 5s Grace-Period gegen Boot-Fehlausloesung, Watchdog |
| Thread-Safety | Sehr gut | Mutex, Queue, Spinlock korrekt eingesetzt; keine Race Conditions |
| Doxygen-Abdeckung | ~95% | Fast alle Module/Funktionen dokumentiert |
| Hot-Path-Disziplin | Sehr gut | Kein `String` in Scale/Safety/Filling; nur `char[]` |
| Passwort-Handling | Gut | GET `/api/config` exponiert Passwoerter/Tokens NICHT |
| EMA-Drip-Learning | Gut | Sinnvolles Clamping, adaptives Lernen ueber Sessions |
| Web-Asset-Embedding | Gut | PROGMEM statt LittleFS, Single-Binary-Flash |
| Build-System | Gut | Multi-Language, Git-Version-Injection, Web-Asset-Komprimierung |
| Panic-System | Gut | IRAM_ATTR ISR, portMUX Spinlock, sofortiges Servo-Close |
