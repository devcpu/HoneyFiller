/**
 * @file HoneyWebServer.h
 * @brief Async WebServer mit REST-API und WebSocket.
 *
 * Serviert die eingebetteten gzip-komprimierten Web-Assets,
 * stellt REST-Endpoints fuer Konfiguration/Steuerung bereit
 * und pusht Live-Daten via WebSocket an verbundene Clients.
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

/**
 * @class HoneyWebServer
 * @brief Zentraler Webserver fuer die Honig-Abfuellmaschine.
 */
class HoneyWebServer {
public:
    /**
     * @brief Konstruktor mit Referenzen auf alle Subsysteme.
     */
    HoneyWebServer(ConfigManager& config, Scale& scale, ValveServo& servo,
                   FillingStateMachine& filling, SafetyManager& safety,
                   SystemInfo& sysinfo, OtaManager& ota);

    /**
     * @brief WebServer starten, Routen registrieren.
     * @return true bei Erfolg.
     */
    bool begin();

    /**
     * @brief Live-Daten an alle WebSocket-Clients senden.
     *
     * Wird periodisch aus dem WsBroadcastTask aufgerufen (5 Hz).
     */
    void broadcastStatus();

private:
    // --- Route-Setup ---
    void setupStaticRoutes();
    void setupApiRoutes();
    void setupWebSocket();

    // --- REST-API Handler ---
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

    // --- OTA Upload Handler ---
    void handleOtaUpload(AsyncWebServerRequest* request, const String& filename,
                         size_t index, uint8_t* data, size_t len, bool final);

    // --- WebSocket ---
    void onWebSocketEvent(AsyncWebSocket* server, AsyncWebSocketClient* client,
                          AwsEventType type, void* arg, uint8_t* data, size_t len);

    // --- Hilfsmethoden ---
    void sendJson(AsyncWebServerRequest* request, int code, JsonDocument& doc);
    void sendError(AsyncWebServerRequest* request, int code, const char* msg);
    void sendOk(AsyncWebServerRequest* request, const char* msg = "ok");

    AsyncWebServer server_;             ///< HTTP-Server (Port 80)
    AsyncWebSocket ws_;                 ///< WebSocket (/ws)

    // Referenzen auf Subsysteme
    ConfigManager& config_;
    Scale& scale_;
    ValveServo& servo_;
    FillingStateMachine& filling_;
    SafetyManager& safety_;
    SystemInfo& sysinfo_;
    OtaManager& ota_;

    /// JSON-Buffer fuer WebSocket-Broadcasts (pre-allokiert)
    char wsBuf_[256];
};
