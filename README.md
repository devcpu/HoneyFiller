# Honey Filling Machine

Automatische Honigglas-Abfuellmaschine basierend auf ESP32 mit FreeRTOS.

## Ziel

Mittels einer Waage und eines Servomotors, der einen Abfuellhahn oeffnet und schliesst,
werden Honigglaeser automatisch mit einem einstellbaren Gewicht gefuellt. Die Maschine
lernt adaptiv die Konsistenz und den Nachlauf des Honigs und passt Ventilwinkel und Schliesszeitpunkt automatisch an.

Statt selber eine Waage zu bauen, wird eine handelsübliche Waage einfach umgebaut.
Bis auf die Halterung für den Servomotor (3D-Druck oder Edelstahlplatte). werden handelsübliche Teile benutzt.
Das sollte den Nachbau erheblich erleichtern.

Es kann außerdem ein MQTT(s)- und/oder API(s) mit eingebunden werden. Damit ist z.B. eine Bestandsautomatisierung möglich.

## Hardware

| Komponente | Beschreibung |
|------------|-------------|
| ESP32 | Mikrocontroller (Dual-Core, 240 MHz, WiFi) |
| 5V Servomotor | Steuert den Abfuellhahn |
| HX711 + Waegezelle | Gewichtsmessung |
| SSD1306 128x64 OLED | Anzeige (IP, Gewicht, Modus, Status) |
| 4x Touch-Sensor | Panic, Oeffnen, Schliessen, Modus |
| 2x LED | Gruen (fertig), Rot (Fehler/Panic) |
| Buzzer | Akustische Signale |

## Features

- Automatische Fuellung mit Drip-Learning
- Smart-Filling: Konsistenz-Erkennung, Winkel-Optimierung auf ~25s Fuellzeit
- Manueller und automatischer Betriebsmodus
- Sicherheitssystem: Panic-Stop (ISR), Watchdog, Gewichtsueberwachung, Glas runter, Waage defekt
- Web-UI (mobile-optimiert): Konfiguration, Kalibrierung, Live-Monitoring
- WebSocket fuer Echtzeit-Gewichtsanzeige (5 Hz)
- MQTT + REST-API Reporting (non-blocking)
- OTA-Firmware-Update mit 30s Auto-Rollback
- Mehrsprachig (Deutsch/Englisch, Compile-Zeit)
- Eingebettete Web-Assets (gzip-PROGMEM) — eine einzige Firmware-Datei

## Build

### Voraussetzungen

- [PlatformIO](https://platformio.org/) (CLI oder IDE)
- Python 3.x (fuer Build-Scripts)

### Kompilieren (Deutsch)

```bash
pio run -e esp32dev_de
```

### Kompilieren (Englisch)

```bash
pio run -e esp32dev_en
```

### Flashen via USB

```bash
pio run -e esp32dev_de -t upload
```

### OTA-Update

1. Web-UI oeffnen -> "Update" Seite
2. Firmware `.bin` Datei auswaehlen
3. "Update starten" klicken
4. Bei Fehler: automatischer Rollback nach 30 Sekunden

## Erstinbetriebnahme

1. Firmware flashen (USB)
2. ESP32 startet als WLAN Access-Point: **SSID:** `HoneyFiller`, **Passwort:** `honey1234`
3. Handy/PC mit dem AP verbinden
4. Browser oeffnen: `http://192.168.4.1`
5. Unter "Einstellungen" WLAN konfigurieren (optional: Client-Modus)
6. Unter "Kalibrierung" die Waage kalibrieren

## Pin-Konfiguration

Standardbelegung in `include/pins.h`. Alle Pins koennen via Build-Flags ueberschrieben werden:

```ini
build_flags = -DPIN_SERVO=19
```

## Architektur

8 FreeRTOS-Tasks auf 2 Cores:

| Task | Core | Prio | Frequenz |
|------|------|------|----------|
| SafetyTask | 0 | 22 | 20 Hz |
| ScaleTask | 1 | 18 | 80 Hz |
| FillingTask | 1 | 15 | 50 Hz |
| InputTask | 0 | 12 | 20 Hz |
| DisplayTask | 0 | 5 | 4 Hz |
| WsBroadcastTask | 0 | 4 | 5 Hz |
| CommsTask | 0 | 3 | 1 Hz |
| SerialTask | 0 | 2 | Debug |

## Lizenz

MIT License
