/**
 * @file HoneyWebServer.h
 * @brief Async WebServer with REST API and WebSocket.
 *
 * Serves the embedded gzip-compressed web assets,
 * provides REST endpoints for configuration/control,
 * and pushes live data via WebSocket to connected clients.
 */

#pragma once

#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>

#include "config/ConfigManager.h"
#include "scale/Scale.h"
#include "servo/ValveServo.h"
#include "filling/FillingStateMachine.h"
#include "safety/SafetyManager.h"
#include "sysinfo/SystemInfo.h"
#include "ota/OtaManager.h"
#include "network/WifiManager.h"

/**
 * @class HoneyWebServer
 * @brief Central web server for the honey filling machine.
 */
class HoneyWebServer {
public:
    /**
     * @brief Constructor with references to all subsystems.
     */
    HoneyWebServer(ConfigManager& config, Scale& scale, ValveServo& servo,
                   FillingStateMachine& filling, SafetyManager& safety,
                   SystemInfo& sysinfo, OtaManager& ota, WifiManager& wifi);

    /**
     * @brief Start web server, register routes.
     * @return true on success.
     */
    bool begin();

    /**
     * @brief Send live data to all WebSocket clients.
     *
     * Called periodically from WsBroadcastTask (5 Hz).
     */
    void broadcastStatus();

private:
    // --- Route setup ---
    void setupStaticRoutes();
    void setupApiRoutes();
    void setupWebSocket();

    // --- REST API handlers ---
    void handleGetConfig(AsyncWebServerRequest* request);
    void handlePostConfig(AsyncWebServerRequest* request,
                          uint8_t* data, size_t len);
    void handleCalibrateTare(AsyncWebServerRequest* request);
    void handleCalibrateWeight(AsyncWebServerRequest* request,
                               uint8_t* data, size_t len);
    void handleCalibrateGlass(AsyncWebServerRequest* request);
    void handleServoTest(AsyncWebServerRequest* request,
                         uint8_t* data, size_t len);
    void handleSetMode(AsyncWebServerRequest* request,
                       uint8_t* data, size_t len);
    void handleManualControl(AsyncWebServerRequest* request, const char* action);
    void handleGetSysInfo(AsyncWebServerRequest* request);
    void handleRestart(AsyncWebServerRequest* request);
    void handleExpertAdjust(AsyncWebServerRequest* request,
                            uint8_t* data, size_t len);
    void handleWifiScan(AsyncWebServerRequest* request);
    void handleWifiQR(AsyncWebServerRequest* request,
                      uint8_t* data, size_t len);

    // --- OTA upload handler ---
    void handleOtaUpload(AsyncWebServerRequest* request, const String& filename,
                         size_t index, uint8_t* data, size_t len, bool final);

    // --- WebSocket ---
    void onWebSocketEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                          AwsEventType type, void* arg, uint8_t* data, size_t len);

    // --- Helper methods ---
    void sendJson(AsyncWebServerRequest* request, int code, JsonDocument& doc);
    void sendError(AsyncWebServerRequest* request, int code, const char* msg);
    void sendOk(AsyncWebServerRequest* request, const char* msg = "ok");

    AsyncWebServer server_;             ///< HTTP server (port 80)
    AsyncWebSocket ws_;                 ///< WebSocket (/ws)

    // References to subsystems
    ConfigManager& config_;
    Scale& scale_;
    ValveServo& servo_;
    FillingStateMachine& filling_;
    SafetyManager& safety_;
    SystemInfo& sysinfo_;
    OtaManager& ota_;
    WifiManager& wifi_;

    /// JSON buffer for WebSocket broadcasts (pre-allocated)
    char wsBuf_[256];
};
