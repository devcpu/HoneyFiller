/**
 * @file main.cpp
 * @brief Entry point of the honey filling machine.
 *
 * Creates all modules as static instances and starts the
 * FreeRTOS tasks. Phase 6: Complete system with MQTT/API reporting.
 */

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "pins.h"
#include "config_defaults.h"
#include "lang/lang.h"

#include "config/ConfigManager.h"
#include "scale/Scale.h"
#include "servo/ValveServo.h"
#include "safety/SafetyManager.h"
#include "input/TouchInput.h"
#include "output/LedController.h"
#include "output/BuzzerController.h"
#include "filling/SmartFilling.h"
#include "filling/FillingStateMachine.h"
#include "network/WifiManager.h"
#include "display/Display.h"
#include "sysinfo/SystemInfo.h"
#include "ota/OtaManager.h"
#include "web/HoneyWebServer.h"
#include "comms/MqttClient.h"
#include "comms/ApiClient.h"

// --- Static module instances (no heap allocation) ---
static ConfigManager configManager;
static Scale scale(configManager);
static ValveServo servo(configManager);
static LedController leds;
static BuzzerController buzzer;
static SafetyManager safety(servo, scale, leds, buzzer);
static TouchInput touchInput;
static SmartFilling smartFilling(configManager);
static FillingStateMachine filling(scale, servo, smartFilling, safety,
                                    configManager, leds, buzzer);
static WifiManager wifiManager;
static Display display;
static SystemInfo sysinfo;
static OtaManager otaManager;
static HoneyWebServer webServer(configManager, scale, servo, filling,
                                 safety, sysinfo, otaManager, wifiManager);
static MqttClient mqttClient(configManager);
static ApiClient apiClient(configManager);

// --- Static task stacks (no heap fragmentation) ---
static StackType_t scaleTaskStack[4096 / sizeof(StackType_t)];
static StaticTask_t scaleTaskTCB;

static StackType_t safetyTaskStack[3072 / sizeof(StackType_t)];
static StaticTask_t safetyTaskTCB;

static StackType_t fillingTaskStack[8192 / sizeof(StackType_t)];
static StaticTask_t fillingTaskTCB;

static StackType_t inputTaskStack[2048 / sizeof(StackType_t)];
static StaticTask_t inputTaskTCB;

static StackType_t displayTaskStack[4096 / sizeof(StackType_t)];
static StaticTask_t displayTaskTCB;

static StackType_t wsBroadcastTaskStack[4096 / sizeof(StackType_t)];
static StaticTask_t wsBroadcastTaskTCB;

static StackType_t commsTaskStack[8192 / sizeof(StackType_t)];
static StaticTask_t commsTaskTCB;

static StackType_t serialTaskStack[4096 / sizeof(StackType_t)];
static StaticTask_t serialTaskTCB;

// ============================================================================
// FreeRTOS Tasks
// ============================================================================

/** @brief ScaleTask — 80 Hz, Core 1, Prio 18. */
static void scaleTask(void* p) {
    (void)p;
    for (;;) { scale.taskLoop(); }
}

/** @brief SafetyTask — 20 Hz, Core 0, Prio 22. */
static void safetyTask(void* p) {
    (void)p;
    for (;;) { safety.taskLoop(); }
}

/** @brief FillingTask — 50 Hz, Core 1, Prio 15. */
static void fillingTask(void* p) {
    (void)p;
    for (;;) { filling.taskLoop(); }
}

/** @brief InputTask — 20 Hz, Core 0, Prio 12. */
static void inputTask(void* p) {
    (void)p;
    for (;;) { touchInput.taskLoop(); }
}

/** @brief DisplayTask — 4 Hz, Core 0, Prio 5. Updates OLED and forwards touch events. */
static void displayTask(void* p) {
    (void)p;
    QueueHandle_t touchQueue = touchInput.getEventQueue();
    char ipBuf[16];

    for (;;) {
        // Forward touch events to FillingStateMachine
        TouchEvent evt;
        while (touchQueue && xQueueReceive(touchQueue, &evt, 0) == pdTRUE) {
            switch (evt) {
                case TouchEvent::OPEN_PRESSED:
                    filling.manualOpen();
                    break;
                case TouchEvent::CLOSE_PRESSED:
                    filling.manualClose();
                    break;
                case TouchEvent::MODE_PRESSED: {
                    OperatingMode cur = filling.getMode();
                    OperatingMode next = (cur == OperatingMode::STOPPED) ? OperatingMode::MANUAL
                                       : (cur == OperatingMode::MANUAL) ? OperatingMode::AUTOMATIC
                                       : OperatingMode::STOPPED;
                    filling.setMode(next);
                    buzzer.beepOnce();
                    break;
                }
                default:
                    break;
            }
        }

        // Update display
        display.setWeight(filling.getNetWeight());
        display.setAbsoluteWeight(scale.getWeightGrams());
        display.setMode(filling.getMode());
        display.setFillingState(filling.getState());
        display.setProgress(filling.getProgress());
        display.setJarCount(filling.getJarCount());

        wifiManager.getIPStr(ipBuf, sizeof(ipBuf));
        display.setIP(ipBuf);

        if (safety.isPanic()) {
            display.setError(STR_MODE_PANIC);
        } else {
            display.setError("");
        }

        display.taskLoop();
    }
}

/** @brief WsBroadcastTask — 5 Hz, Core 0, Prio 4. Pushes live data via WebSocket. */
static void wsBroadcastTask(void* p) {
    (void)p;
    for (;;) {
        webServer.broadcastStatus();
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

/**
 * @brief CommsTask — 1 Hz, Core 0, Prio 3.
 *
 * Reads completed fillings from the resultQueue and
 * dispatches them to MQTT and/or API. Non-blocking — errors
 * are only logged and shown on the display.
 */
static void commsTask(void* p) {
    (void)p;
    QueueHandle_t resultQueue = filling.getResultQueue();

    for (;;) {
        // MQTT keepalive
        mqttClient.loop();

        // Check for new results
        FillingResult result;
        if (resultQueue && xQueueReceive(resultQueue, &result, 0) == pdTRUE) {
            log_i("CommsTask: Jar #%u received (%.1f g)", result.jarNumber, result.actualWeight);

            // Publish via MQTT
            if (configManager.isMqttEnabled()) {
                if (!mqttClient.publish(result)) {
                    log_w("MQTT publish failed: %s", mqttClient.getLastError());
                    display.setError(mqttClient.getLastError());
                }
            }

            // API POST
            if (configManager.isApiEnabled()) {
                if (!apiClient.postResult(result)) {
                    log_w("API POST failed: %s", apiClient.getLastError());
                    display.setError(apiClient.getLastError());
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(1000));  // 1 Hz
    }
}

/// State name as string
static const char* stateToStr(FillingState s) {
    switch (s) {
        case FillingState::IDLE:           return "IDLE";
        case FillingState::GLASS_DETECTED: return "GLASS";
        case FillingState::TARING:         return "TARE";
        case FillingState::FILLING_MAIN:   return "MAIN";
        case FillingState::FILLING_FINE:   return "FINE";
        case FillingState::CLOSING:        return "CLOSE";
        case FillingState::COOLDOWN:       return "COOL";
        case FillingState::COMPLETE:       return "DONE";
        case FillingState::GLASS_REMOVED:  return "RMVD";
        case FillingState::PANIC:          return "PANIC";
        case FillingState::ERROR:          return "ERR";
        default:                           return "?";
    }
}

static const char* modeToStr(OperatingMode m) {
    switch (m) {
        case OperatingMode::STOPPED:   return "STOP";
        case OperatingMode::MANUAL:    return "MAN";
        case OperatingMode::AUTOMATIC: return "AUTO";
        default:                       return "?";
    }
}

/** @brief SerialTask — Debug output and commands (low priority). */
static void serialTask(void* p) {
    (void)p;
    uint32_t lastPrint = 0;

    // Flush serial RX buffer — boot garbage can contain random chars
    // that would trigger commands (e.g. 'p' = panic)
    vTaskDelay(pdMS_TO_TICKS(500));
    while (Serial.available()) Serial.read();

    for (;;) {
        // Print status periodically (every 2s — reduced because WebUI is now primary)
        uint32_t now = millis();
        if (now - lastPrint >= 2000) {
            lastPrint = now;
            Serial.printf("[%s|%s] %.1fg Sv:%d° #%u\n",
                         modeToStr(filling.getMode()),
                         stateToStr(filling.getState()),
                         scale.getWeightGrams(),
                         servo.getCurrentAngle(),
                         filling.getJarCount());
        }

        // Serial commands
        if (Serial.available()) {
            char cmd = Serial.read();
            switch (cmd) {
                case 't': scale.tare(true); Serial.println("Tare (saving to NVS)"); break;
                case 'c': {
                    float w = Serial.parseFloat();
                    if (w > 0) { scale.calibrate(w); scale.saveCalibration(); }
                    break;
                }
                case 'o': filling.manualOpen(); break;
                case 'f': filling.manualFine(); break;
                case 'x': filling.manualClose(); break;
                case 'r': safety.clearPanic(); Serial.println("Panic cleared"); break;
                case 'm': {
                    OperatingMode cur = filling.getMode();
                    OperatingMode next = (cur == OperatingMode::STOPPED) ? OperatingMode::MANUAL
                                       : (cur == OperatingMode::MANUAL) ? OperatingMode::AUTOMATIC
                                       : OperatingMode::STOPPED;
                    filling.setMode(next);
                    Serial.printf("Mode: %s\n", modeToStr(next));
                    break;
                }
                case 'i':
                    Serial.printf("Heap: %u/%u  MinFree: %u\n",
                                 ESP.getFreeHeap(), ESP.getHeapSize(), ESP.getMinFreeHeap());
                    break;
                case '\n': case '\r': break;
                default:
                    Serial.println("t=Tare c<g>=Cal o=Open f=Fine x=Close m=Mode r=ResetPanic i=Info");
                    break;
            }
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

// ============================================================================
// Setup
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("========================================");
    Serial.printf("  %s\n", STR_APP_NAME);
    Serial.printf("  %s: %s (%s)\n", STR_VERSION, GIT_TAG, GIT_HASH);
    Serial.printf("  Build: %s\n", BUILD_TIMESTAMP);
    Serial.println("========================================");

    // 1. ConfigManager
    configManager.begin();

    // 2. Output (before Safety)
    leds.begin();
    buzzer.begin();

    // 3. Hardware
    if (!scale.begin()) Serial.println("ERROR: Scale init failed");
    if (!servo.begin()) Serial.println("ERROR: Servo init failed");

    // 4. Safety
    safety.begin();
    touchInput.begin();

    // 5. Filling
    filling.begin();

    // 6. Display
    display.begin();

    // 7. Network
    wifiManager.begin(configManager);
    char ipBuf[16];
    wifiManager.getIPStr(ipBuf, sizeof(ipBuf));
    Serial.printf("IP: %s (%s)\n", ipBuf, wifiManager.isAPMode() ? "AP" : "Client");

    // Boot epoch for session identification in fill reports (0 in AP mode / no NTP)
    {
        time_t now = time(nullptr);
        uint32_t bootEpoch = (now > static_cast<time_t>(DEFAULT_VALID_EPOCH_THRESHOLD))
            ? static_cast<uint32_t>(now - static_cast<time_t>(millis() / 1000))
            : 0u;
        filling.setBootEpoch(bootEpoch);
        if (bootEpoch) Serial.printf("Boot epoch: %u\n", bootEpoch);
    }

    // 8. OTA (after network, before WebServer)
    otaManager.begin();

    // 9. WebServer
    webServer.begin();

    // 10. MQTT + API
    mqttClient.begin();
    apiClient.begin();

    // --- Start FreeRTOS tasks (with error checking, Finding #4) ---
    TaskHandle_t h;

    h = xTaskCreateStaticPinnedToCore(safetyTask, "Safety",
        sizeof(safetyTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_SAFETY, safetyTaskStack, &safetyTaskTCB, 0);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(scaleTask, "Scale",
        sizeof(scaleTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_SCALE, scaleTaskStack, &scaleTaskTCB, 1);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(fillingTask, "Filling",
        sizeof(fillingTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_FILLING, fillingTaskStack, &fillingTaskTCB, 1);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(inputTask, "Input",
        sizeof(inputTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_INPUT, inputTaskStack, &inputTaskTCB, 0);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(displayTask, "Display",
        sizeof(displayTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_DISPLAY, displayTaskStack, &displayTaskTCB, 0);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(wsBroadcastTask, "WsBcast",
        sizeof(wsBroadcastTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_WS_BROADCAST, wsBroadcastTaskStack, &wsBroadcastTaskTCB, 0);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(commsTask, "Comms",
        sizeof(commsTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_COMMS, commsTaskStack, &commsTaskTCB, 0);
    configASSERT(h != nullptr);

    h = xTaskCreateStaticPinnedToCore(serialTask, "Serial",
        sizeof(serialTaskStack)/sizeof(StackType_t), nullptr,
        PRIORITY_SERIAL, serialTaskStack, &serialTaskTCB, 0);
    configASSERT(h != nullptr);

    Serial.printf("System ready. 8 tasks started. Free heap: %u\n", ESP.getFreeHeap());
    // OTA boot confirmed in loop() after 10s grace period (Finding #3)
}

/// OTA boot confirmed after 10s grace period (Finding #3)
static bool otaBootConfirmed_ = false;

void loop() {
    // Confirm OTA only after system has been stable for 10 seconds
    if (!otaBootConfirmed_ && millis() > 10000) {
        otaManager.confirmBoot();
        otaBootConfirmed_ = true;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
}
