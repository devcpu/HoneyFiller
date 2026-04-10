# Code-Review Findings — Honey Filling Machine

**Datum:** 2026-04-11 (2. Review-Iteration)
**Scope:** Alle 12 Module + main.cpp + Web-Frontend + Build-System + Dokumentation
**Schwerpunkt:** Heap-Fragmentierung, Logik-Fehler, Best Practices, Doku-Compliance
**Methode:** 3 parallele Explore-Agenten + manuelle Verifikation kritischer Stellen
**Ausgenommen:** TLS-Zertifikatsvalidierung, REST-API-Auth (Heimnetz-Kontext, by design)

---

## Status vorheriger Findings (Review 2026-04-10)

| # | Finding | Status |
|---|---------|--------|
| 1 | Config-Save ueberschreibt Passwoerter | **FIXED** — `config.js:22,30`: PASSWORD_FIELDS-Check |
| 2 | Keine Input-Validierung REST | **FIXED** — `ConfigManager.cpp:283-335`: constrain() und Bounds-Checks |
| 3 | OTA Boot-Bestaetigung vor Tasks | **FIXED** — `main.cpp:395-403`: Verschoben nach loop() mit 10s Grace |
| 4 | Keine Task-Fehlerpruefung | **FIXED** — `main.cpp:348-389`: configASSERT(h != nullptr) |
| 5 | Static-Local-Flags | **FIXED** — `FillingStateMachine.h:184-186`: Member-Variablen mit Reset |
| 6 | Silent Mutex-Timeout Scale | **FIXED** — `Scale.cpp:109,120,131`: log_w() bei Timeout |
| 7 | Display-Semaphore-Timeout | **FIXED** — `Display.cpp:41,48,55`: jetzt pdMS_TO_TICKS(50) |
| 8 | Blocking WiFi | **TEILW.** — `WifiManager.cpp:83-84`: Progress-Log, aber weiterhin delay(500) |
| 10 | Endpoint-Anzahl falsch | **FIXED** — AGENTS.md aktualisiert auf 17 |
| 17 | isStable() ignoriert Parameter | **FIXED** — `Scale.cpp:125`: Parameter entfernt |
| 19 | Kein NVS-Logging | **FIXED** — `ConfigManager.cpp:11-12`: NVS_CHECK Macro |

**7 von 9 behebbare Findings komplett gefixt. Gute Arbeit.**

---

## Neue Findings — Heap-Fragmentierung

### H1 — 9 dynamische FreeRTOS-Kernel-Objekte

**Severity:** HIGH (Heap-Fragmentierung)

Alle FreeRTOS-Synchronisationsobjekte werden dynamisch alloziert, obwohl das
Projekt sonst konsequent statische Allokation nutzt (Task-Stacks, Modul-Instanzen).

| Objekt | Datei:Zeile | Typ | ~Groesse |
|--------|-------------|-----|----------|
| dataMutex_ | Scale.cpp:27 | xSemaphoreCreateMutex() | ~100B |
| mutex_ | Display.cpp:13 | xSemaphoreCreateMutex() | ~100B |
| eventQueue_ | TouchInput.cpp:24 | xQueueCreate(16, 8) | ~200B |
| safetyEvents_ | SafetyManager.cpp:37 | xEventGroupCreate() | ~60B |
| watchdogTimer_ | SafetyManager.cpp:50 | xTimerCreate() | ~160B |
| blinkTimer_ | LedController.cpp:15 | xTimerCreate() | ~160B |
| patternTimer_ | BuzzerController.cpp:20 | xTimerCreate() | ~160B |
| resultQueue_ | FillingStateMachine.cpp:41 | xQueueCreate(8, 68) | ~600B |
| rollbackTimer_ | OtaManager.cpp:14 | xTimerCreate() | ~160B |

**Gesamt:** ~1700 Bytes in 9 separaten Heap-Bloecken beim Boot.

**Problem:** 9 Fragmentierungspunkte beim Systemstart. Werden nie freigegeben, aber
durch ihre unterschiedlichen Groessen fragmentieren sie den Heap-Bereich zwischen
den statischen Task-Stacks. Bei Langzeitbetrieb summiert sich dies mit den
temporaeren Allokationen der WiFi/WebServer-Libraries.

**Fix:** Statische Varianten verwenden:
```cpp
// Vorher:
dataMutex_ = xSemaphoreCreateMutex();

// Nachher (in .h):
StaticSemaphore_t dataMutexBuf_;
// (in .cpp):
dataMutex_ = xSemaphoreCreateMutexStatic(&dataMutexBuf_);
```

Analog: `xQueueCreateStatic()`, `xEventGroupCreateStatic()`, `xTimerCreateStatic()`.

---

### H2 — 5x `new AsyncCallbackJsonWebHandler` ohne Freigabe

**Severity:** MEDIUM (Heap-Fragmentierung, einmalig)
**Datei:** `src/web/HoneyWebServer.cpp:143-176`

```cpp
auto* cfgHandler = new AsyncCallbackJsonWebHandler("/api/config", ...);   // 143
auto* calWeightHandler = new AsyncCallbackJsonWebHandler(...);             // 150
auto* servoHandler = new AsyncCallbackJsonWebHandler(...);                 // 157
auto* modeHandler = new AsyncCallbackJsonWebHandler(...);                  // 164
auto* expertHandler = new AsyncCallbackJsonWebHandler(...);                // 171
```

5 Heap-Allokationen (~200B je) die nie geloescht werden. ESPAsyncWebServer erfordert
`new` fuer JSON-Handler — es gibt keine statische Alternative.

**Auswirkung:** ~1000B einmaliger Heap-Verlust. Erzeugt 5 weitere Fragmentierungspunkte.
Da einmalig beim Setup, ist das Risiko moderat. Zusammen mit H1 sind es 14 dynamische
Allokationen beim Boot.

**Moeglicher Fix:** Pointer als Member speichern fuer sauberes Lifecycle-Management:
```cpp
// In HoneyWebServer.h:
AsyncCallbackJsonWebHandler* handlers_[5];
```

---

### H3 — ArduinoJson v7 `JsonDocument` alloziert auf dem Heap

**Severity:** MEDIUM (Heap-Fragmentierung, bei jedem HTTP-Request)
**Datei:** `src/web/HoneyWebServer.cpp:206, 330, 347, 396, 435`

ArduinoJson v7.4.3 (aus platformio.ini:32) nutzt automatische Speicherverwaltung.
`JsonDocument` alloziert intern via `malloc()` wenn das Dokument waechst.

```cpp
JsonDocument doc;                            // Zeile 206 (handleGetConfig)
// ... 30+ doc["key"] = value Zuweisungen
serializeJson(doc, httpResponseBuf_, ...);   // Zeile 553
// doc geht out-of-scope -> free()
```

**Bei jedem HTTP-Request:** malloc → fill → serialize → free. Die Config-Response
hat ~30 Felder, was zu einer ~1-2KB Heap-Allokation pro Request fuehrt.

**Auswirkung:** Bei normalem Gebrauch (Config-Seite laden, Sysinfo abrufen)
entstehen wiederholte Allokationen verschiedener Groessen. Die Serialisierung
selbst geht korrekt in den statischen `httpResponseBuf_[2048]`, aber das
JsonDocument-Backing ist dynamisch.

**Fix-Vorschlag:** `JsonDocument` mit festem Allocator oder Scratch-Buffer nutzen,
wenn ArduinoJson v7 das unterstuetzt. Alternativ: Akzeptieren und dokumentieren,
da die Allokationen kurzlebig und regelmaessig sind (gleiche Groesse).

---

### H4 — `WiFi.localIP().toString()` erzeugt temporaere Strings

**Severity:** LOW (Heap-Fragmentierung, selten)

8 Stellen im Code erzeugen temporaere Arduino-String-Objekte via `.toString()`:

| Datei:Zeile | Kontext | Haeufigkeit |
|-------------|---------|-------------|
| WifiManager.cpp:46 | AP-Start Log | 1x Boot |
| WifiManager.cpp:93 | Client-Connect Log | 1x Boot |
| WifiManager.cpp:109 | getIP() Return | Selten (nicht in Hot-Path) |
| WifiManager.cpp:111 | getIP() Return | Selten |
| HoneyWebServer.cpp:135 | POST-Handler Log | Pro JSON-POST |
| HoneyWebServer.cpp:303 | Config-Save Log | Pro Config-Save |
| HoneyWebServer.cpp:428 | WiFi-Scan Log | Pro Scan |
| HoneyWebServer.cpp:516 | WS-Connect Log | Pro Client-Connect |

**Jede toString()-Aufruf:** `new char[16]` → sprintf → return String → `.c_str()` → String destruktor → `free`.

**Auswirkung:** Kleine (16B) Allokationen, die sofort wieder freigegeben werden.
In isolierter Betrachtung harmlos, aber in Kombination mit H3 (JsonDocument) koennen
diese die Heap-Fragmentierung verstaerken.

**Fix fuer Log-Stellen:** IP direkt als 4 Bytes formatieren:
```cpp
IPAddress ip = WiFi.localIP();
char buf[16];
snprintf(buf, sizeof(buf), "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
log_i("IP=%s", buf);
```

**Fix fuer WifiManager::getIP()/getSSID():** Methoden entfernen oder deprecaten.
`getIPStr()` (char-Buffer-Variante) existiert bereits und wird korrekt verwendet.

---

### H5 — `http.errorToString()` alloziert String im Fehlerfall

**Severity:** LOW
**Datei:** `src/comms/ApiClient.cpp:81`

```cpp
log_w("API POST failed: %s", http.errorToString(httpCode).c_str());
```

`errorToString()` gibt Arduino String zurueck. Alloziert ~30B auf dem Heap, wird
sofort freigegeben. Nur im Fehlerfall, daher selten.

**Fix:** HTTP-Fehlercode direkt loggen: `log_w("API POST failed: HTTP %d", httpCode);`

---

## Neue Findings — Logik und Design

### L1 — `analyzeConsistency()` nutzt falschen Basiswinkel

**Severity:** MEDIUM (Logik-Fehler)
**Datei:** `src/filling/SmartFilling.cpp:92`

```cpp
float angleScale = desiredFlowRate / profile.flowRateGPerSec;
int currentAngle = config_.getFillAngleMin();  // BUG: Immer Minimum!
profile.recommendedFillAngle = static_cast<int>(currentAngle * angleScale);
```

**Problem:** Die Funktion nutzt IMMER `getFillAngleMin()` als Basis fuer die
Winkel-Skalierung. Wenn die Maschine aktuell bei 70° fuellt und der gewuenschte
Flow 50% weniger ist, wird von fillAngleMin (z.B. 20°) aus skaliert statt von 70°.

**Vergleich:** `suggestFillAngle()` (Zeile 147-149) nutzt korrekt `currentFillAngle_`
als Basis. Inkonsistentes Muster.

**Auswirkung:** Im AUTO-Modus nach 3 Flow-Samples (FillingStateMachine.cpp:185-189)
wird ein suboptimaler Winkel empfohlen. Die Skalierung von einem zu kleinen
Basiswinkel fuehrt zu zu kleinen Empfehlungen bei zaehfluessigem Honig.

**Fix:** `currentFillAngle_` als Parameter uebergeben oder als Member nutzen:
```cpp
int currentAngle = (currentFillAngle_ > 0) ? currentFillAngle_ : config_.getFillAngleMin();
```

---

### L2 — Division durch Null bei targetWeight == 0

**Severity:** MEDIUM (Logik-Fehler)
**Datei:** `src/filling/FillingStateMachine.cpp:177`

```cpp
float filledPct = weight / targetWeight;   // Division by zero wenn targetWeight == 0
```

ConfigManager validiert `targetWeight >= 1.0f` (Zeile 311), aber:
- Beim Boot wird `loadFromNVS()` aufgerufen (Zeile 151): `prefs_.getFloat("targetW", DEFAULT_TARGET_WEIGHT)`
- Wenn NVS korrupt ist und 0.0 liefert, greift der Default (500g)
- Aber: `getTargetWeight()` liest direkt aus `cfg_`, ohne erneute Validierung

**Auswirkung:** Extrem unwahrscheinlich im Normalbetrieb (Validierung in Setter),
aber nicht defensiv abgesichert.

**Fix:** Guard in processFillingMain():
```cpp
float targetWeight = config_.getTargetWeight();
if (targetWeight < 1.0f) { transitionTo(FillingState::ERROR); return; }
```

---

### L3 — `fillStartMs_ == 0` als Sentinel bei millis()-Wrap

**Severity:** LOW (Edge Case)
**Datei:** `src/filling/FillingStateMachine.cpp:158`

```cpp
if (fillStartMs_ == 0) {
    fillStartMs_ = millis();   // Was wenn millis() exakt 0 zurueckgibt?
```

`millis()` gibt 0 zurueck bei: (a) Systemstart, (b) nach exakt 49.7 Tagen Wrap.

**Auswirkung:** Bei (a) irrelevant — Filling startet nicht sofort nach Boot.
Bei (b) muesste der Zustandswechsel zu FILLING_MAIN exakt in dem einen Tick
stattfinden, in dem millis() == 0 ist. Extrem unwahrscheinlich.

**Fix (optional):** Separates `bool fillStarted_` Flag statt Sentinel-Wert.

---

### L4 — Flow-Rate als Gesamtdurchschnitt statt gleitendes Fenster

**Severity:** LOW (Design-Entscheidung)
**Datei:** `src/filling/SmartFilling.cpp:74-84, 164-172`

```cpp
float deltaWeight = flowSamples_[lastIdx].weightG - flowSamples_[0].weightG;
float deltaTimeS = (flowSamples_[lastIdx].elapsedMs - flowSamples_[0].elapsedMs) / 1000.0f;
```

Berechnet Durchschnitt ueber gesamte Fuellzeit. Bei aendernder Viskositaet
(Temperaturwechsel) ungenau. Fuer den typischen Heimgebrauch (gleichmaessige
Raumtemperatur) akzeptabel.

---

## Verbleibende Findings aus erstem Review

### V1 — Blocking WiFi delay(500)

**Severity:** LOW (nur im Setup, FreeRTOS-Scheduler laeuft noch nicht)
**Datei:** `src/network/WifiManager.cpp:81`

`delay(500)` statt `vTaskDelay()`. Im Setup-Kontext akzeptabel, da der Scheduler
erst nach `setup()` voll aktiv ist. Progress-Logging wurde hinzugefuegt (Zeile 83-84).

---

### V2 — LEDC-Channel hardcoded

**Severity:** LOW
**Datei:** `src/output/BuzzerController.cpp:12`

Channel 4 fest verdrahtet. Aktuell kein Konflikt, da nur der Buzzer LEDC nutzt.

---

### V3 — Uptime-Overflow nach 49 Tagen

**Severity:** LOW
**Datei:** `src/sysinfo/SystemInfo.cpp`

`millis()/1000` als uint32_t laeuft nach ~49.7 Tagen ueber.
Fuer saisonale Honig-Abfuellung unkritisch.

---

### V4 — OTA-Progress nicht ans Frontend gemeldet

**Severity:** LOW
**Datei:** `src/ota/OtaManager.h/cpp`, `src/web/HoneyWebServer.cpp`

`getProgress()` existiert, wird aber nicht genutzt. User sieht keinen
Upload-Fortschritt. Pruefen ob `/api/update/progress` Endpoint existiert
(Agent meldete Zeile 195 — nicht verifiziert).

---

### V5 — Fehlende Doxygen in Edge-Cases

**Severity:** LOW (Dokumentation)

- SmartFilling: Flow-Rate-Semantik (Gesamt vs. gleitend) nicht erklaert
- JsonDocument Heap-Verhalten nicht dokumentiert
- Display: Warum 50ms Mutex-Timeout?

---

## Heap-Fragmentierung: Gesamtbild

### Statische Allokationen (korrekt, kein Fragmentierungs-Risiko)

| Komponente | Groesse | Anzahl |
|-----------|---------|--------|
| Task-Stacks | 38,912 B | 8 Bloecke |
| Modul-Instanzen | ~5,000 B | 12 statische Globals |
| httpResponseBuf_ | 2,048 B | 1 (global) |
| wsBuf_ | 256 B | 1 (Member) |
| jsonBuf_ (MQTT) | 512 B | 1 (Member) |
| jsonBuf_ (API) | 512 B | 1 (Member) |
| urlBuf_ (API) | 192 B | 1 (Member) |

### Dynamische Allokationen beim Boot (H1 + H2)

| Komponente | Groesse | Anzahl | Freigabe |
|-----------|---------|--------|----------|
| FreeRTOS Kernel-Objekte | ~1,700 B | 9 Bloecke | NIE |
| AsyncCallbackJsonWebHandler | ~1,000 B | 5 Bloecke | NIE |
| WiFi/WebServer-Libraries intern | ~15,000 B | variabel | Teilweise |

### Dynamische Allokationen zur Laufzeit (H3 + H4 + H5)

| Trigger | Groesse | Haeufigkeit |
|---------|---------|-------------|
| JsonDocument (HTTP-Request) | ~1-2 KB | Pro Request (sofort freigegeben) |
| toString() in Logs | ~16 B | Pro Event (sofort freigegeben) |
| errorToString() | ~30 B | Pro API-Fehler (sofort freigegeben) |
| WiFi/MQTT-Libraries intern | variabel | Bei Reconnect |

### Bewertung

**Risiko: MODERAT.** Die 14 Boot-Allokationen (H1+H2) fragmentieren den Heap initial.
Dazu kommen die wiederholten JsonDocument-Allokationen (H3) bei jedem HTTP-Request.
Wenn WiFi-Libraries im Hintergrund ebenfalls allozieren/freigeben, kann das ueber
Stunden/Tage zu einer Situation fuehren, in der `ESP.getMaxAllocHeap()` deutlich unter
`ESP.getFreeHeap()` liegt.

**Empfohlene Reihenfolge fuer Fixes:**
1. **H1** — FreeRTOS Kernel-Objekte statisch machen (eliminiert 9 Fragmentierungspunkte)
2. **L1** — analyzeConsistency() Basiswinkel korrigieren (Logik-Bug)
3. **H3** — JsonDocument-Verhalten dokumentieren / ggf. Scratch-Buffer
4. **H4** — toString() in Logs durch snprintf ersetzen
5. **H5** — errorToString() durch Fehlercode ersetzen

---

## Positiv-Befunde

| Aspekt | Bewertung | Details |
|--------|-----------|---------|
| FreeRTOS-Architektur | Exzellent | Statische Task-Stacks, korrekte Core-Zuweisung, Prioritaeten |
| Safety-System | Exzellent | Spinlock fuer ISR, Grace-Period, Watchdog |
| Thread-Safety | Sehr gut | Mutex, Queue, Spinlock korrekt; keine Race Conditions |
| Doxygen-Abdeckung | ~95% | Fast alle Module/Funktionen dokumentiert |
| Hot-Path-Disziplin | Sehr gut | Kein String in Scale/Safety/Filling; nur char[] |
| Passwort-Handling | Gut | GET exponiert keine Passwoerter, Frontend-Fix korrekt |
| Config-Validierung | Gut | constrain() fuer Servo, Bounds fuer Filling-Parameter |
| NVS-Fehlerbehandlung | Gut | NVS_CHECK Macro loggt Fehler |
| OTA-Rollback | Gut | 10s Grace-Period in loop(), configASSERT fuer Tasks |
| EMA-Drip-Learning | Gut | Sinnvolles Clamping, adaptives Lernen |
| Web-Asset-Embedding | Gut | PROGMEM, Single-Binary, gzip-komprimiert |
| AGENTS.md-Compliance | Sehr gut | Alle Architektur-Claims verifiziert korrekt |
