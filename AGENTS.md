# Agents Context — Honey Filling Machine

## Project Overview

ESP32 FreeRTOS-based automatic honey filling machine. PlatformIO project
with Arduino framework (espressif32@6.13.0, C++17).

## Architecture

- **8 FreeRTOS tasks** with static stack allocation (no heap fragmentation)
- **Core 0**: Safety (prio 22), Input (12), Display (5), WsBroadcast (4), Comms (3), Serial (2)
- **Core 1**: Scale (prio 18), Filling (15) — time-critical
- **Inter-task communication**: Queues (weight, results, touch events), EventGroup (panic), Mutex (display, scale data), Spinlock (servo emergency close from ISR)

## Module Map

| Module | Path | Responsibility |
|--------|------|---------------|
| ConfigManager | src/config/ | NVS-based persistent config, cached in RAM struct |
| Scale | src/scale/ | HX711 driver, calibration, tare, thread-safe reads |
| ValveServo | src/servo/ | Servo angle control, ISR-safe emergencyClose() |
| FillingStateMachine | src/filling/ | 11-state state machine, manual + auto mode |
| SmartFilling | src/filling/ | EMA drip learning, consistency detection, angle optimization |
| SafetyManager | src/safety/ | Panic ISR, watchdog, weight monitoring |
| TouchInput | src/input/ | 4 capacitive touch sensors, debounce, event queue |
| LedController | src/output/ | Green/red LED, blink patterns via software timer |
| BuzzerController | src/output/ | LEDC PWM buzzer, beep patterns |
| WifiManager | src/network/ | AP/client mode, DHCP/static, fallback to AP |
| Display | src/display/ | SSD1309 OLED via U8g2, shows IP/weight/mode/status |
| HoneyWebServer | src/web/ | AsyncWebServer + WebSocket + REST API (15 endpoints) |
| MqttClient | src/comms/ | PubSubClient wrapper, TLS, auto-reconnect |
| ApiClient | src/comms/ | HTTPClient POST, TLS, Basic/Bearer auth |
| OtaManager | src/ota/ | Chunked upload, 30s auto-rollback |
| SystemInfo | src/sysinfo/ | Chip/heap/flash info as JSON |

## Build System

- `scripts/git_version.py` — injects GIT_TAG, GIT_HASH, BUILD_TIMESTAMP
- `scripts/embed_webfiles.py` — gzip-compresses data/ files into PROGMEM header
- Web assets are embedded in firmware binary (no LittleFS, single .bin file)
- Compile-time language selection: `-DLANG_DE` or `-DLANG_EN`

## Key Design Decisions

- No Arduino String in hot paths (filling, scale, safety) — only char[]
- All module instances are static globals, all task stacks are statically allocated
- Safety runs on Core 0 (independent of Core 1 where filling runs)
- Panic touch sensor uses IRAM_ATTR ISR → direct servo.emergencyClose() via portMUX spinlock
- EMA (alpha=0.3) for drip learning — tracks changing head pressure as bucket empties
- Web assets gzip-embedded in firmware for single-file flash/OTA

## Conventions

- All code documented with Doxygen-style comments
- German log messages in Serial output, English for code/API
- Pin definitions in include/pins.h (overridable via build flags)
- Config defaults in include/config_defaults.h
- Language strings in include/lang/lang_de.h and lang_en.h
