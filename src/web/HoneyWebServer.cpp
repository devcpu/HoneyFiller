/**
 * @file HoneyWebServer.cpp
 * @brief Implementation of the async web server.
 */

#include "HoneyWebServer.h"
#include "web/embedded_files.h"
#include "filling/FillingTypes.h"
#include <Arduino.h>

/// Pre-allocated buffer for HTTP JSON responses (avoids heap fragmentation)
static char httpResponseBuf_[2048];

/// Format IPAddress into stack buffer without heap allocation (H4 fix)
static const char* ipToStr(const IPAddress& ip, char* buf, size_t len) {
    snprintf(buf, len, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
    return buf;
}

HoneyWebServer::HoneyWebServer(ConfigManager& config, Scale& scale,
                                 ValveServo& servo, FillingStateMachine& filling,
                                 SafetyManager& safety, SystemInfo& sysinfo,
                                 OtaManager& ota, WifiManager& wifi)
    : server_(80)
    , ws_("/ws")
    , config_(config)
    , scale_(scale)
    , servo_(servo)
    , filling_(filling)
    , safety_(safety)
    , sysinfo_(sysinfo)
    , ota_(ota)
    , wifi_(wifi) {
    memset(wsBuf_, 0, sizeof(wsBuf_));
}

bool HoneyWebServer::begin() {
    setupStaticRoutes();
    setupApiRoutes();
    setupWebSocket();

    // Catch-all for unmatched requests — helps debug routing issues
    server_.onNotFound([](AsyncWebServerRequest* request) {
        log_w("404: %s %s", request->methodToString(), request->url().c_str());
        request->send(404, "text/plain", "Not found");
    });

    server_.begin();
    log_i("WebServer started on port 80");
    return true;
}

// ============================================================================
// Static routes (embedded gzip assets)
// ============================================================================

void HoneyWebServer::setupStaticRoutes() {
    for (size_t i = 0; i < EMBEDDED_FILES_COUNT; i++) {
        const EmbeddedFile& f = EMBEDDED_FILES[i];

        server_.on(f.uri, HTTP_GET, [&f](AsyncWebServerRequest* request) {
            AsyncWebServerResponse* response = request->beginResponse(
                200, f.contentType, f.data, f.length);
            response->addHeader("Content-Encoding", "gzip");
            // HTML + JS: never cache — content changes with every firmware update.
            // CSS: cache 1 hour — reduces TCP connections on repeated page loads.
            const bool noCache = (strstr(f.contentType, "text/html") != nullptr) ||
                                 (strstr(f.contentType, "application/javascript") != nullptr);
            response->addHeader("Cache-Control", noCache ? "no-store" : "max-age=3600");
            response->addHeader("Connection", "close");
            request->send(response);
        });
    }

    log_i("Registered %d static routes", EMBEDDED_FILES_COUNT);
}

// ============================================================================
// API routes
// ============================================================================

void HoneyWebServer::setupApiRoutes() {
    // --- GET routes (simple request handlers) ---
    server_.on("/api/config", HTTP_GET,
        [this](AsyncWebServerRequest* req) {
            log_i("GET /api/config");
            handleGetConfig(req);
        });

    server_.on("/api/sysinfo", HTTP_GET,
        [this](AsyncWebServerRequest* req) {
            log_i("GET /api/sysinfo");
            handleGetSysInfo(req);
        });

    server_.on("/api/wifi/results", HTTP_GET,
        [this](AsyncWebServerRequest* req) { handleWifiScanResults(req); });

    // --- POST routes without body (simple request handlers) ---
    server_.on("/api/calibrate/tare", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/calibrate/tare");
            handleCalibrateTare(req);
        });

    server_.on("/api/calibrate/glass", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/calibrate/glass");
            handleCalibrateGlass(req);
        });

    server_.on("/api/control/open", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/control/open");
            handleManualControl(req, "open");
        });

    server_.on("/api/control/fine", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/control/fine");
            handleManualControl(req, "fine");
        });

    server_.on("/api/control/close", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/control/close");
            handleManualControl(req, "close");
        });

    server_.on("/api/control/book", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/control/book");
            handleManualControl(req, "book");
        });

    server_.on("/api/restart", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/restart");
            handleRestart(req);
        });

    server_.on("/api/wifi/scan", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            log_i("POST /api/wifi/scan from %s",
                  ({static char _ib[16]; ipToStr(req->client()->remoteIP(), _ib, 16);}));
            handleWifiStartScan(req);
        });

    // --- POST routes WITH JSON body ---
    // Using server.on() with JsonVariant overload (ESPAsyncWebServer v3.8.2+)
    server_.on("/api/config", HTTP_POST,
        [this](AsyncWebServerRequest* req, JsonVariant& json) {
            log_i("POST /api/config");
            handlePostConfig(req, json);
        });

    server_.on("/api/calibrate/weight", HTTP_POST,
        [this](AsyncWebServerRequest* req, JsonVariant& json) {
            log_i("POST /api/calibrate/weight");
            handleCalibrateWeight(req, json);
        });

    server_.on("/api/servo/test", HTTP_POST,
        [this](AsyncWebServerRequest* req, JsonVariant& json) {
            log_i("POST /api/servo/test");
            handleServoTest(req, json);
        });

    server_.on("/api/control/mode", HTTP_POST,
        [this](AsyncWebServerRequest* req, JsonVariant& json) {
            log_i("POST /api/control/mode");
            handleSetMode(req, json);
        });

    server_.on("/api/expert/adjust", HTTP_POST,
        [this](AsyncWebServerRequest* req, JsonVariant& json) {
            log_i("POST /api/expert/adjust");
            handleExpertAdjust(req, json);
        });

    // OTA Upload (multipart, not JSON — keeps the old pattern)
    server_.on("/api/update", HTTP_POST,
        [this](AsyncWebServerRequest* req) {
            if (ota_.getLastError()[0] != '\0') {
                sendError(req, 500, ota_.getLastError());
            } else {
                sendOk(req, "Update successful, restarting...");
                delay(1000);
                ESP.restart();
            }
        },
        [this](AsyncWebServerRequest* req, const String& filename,
               size_t index, uint8_t* data, size_t len, bool final) {
            handleOtaUpload(req, filename, index, data, len, final);
        });

    // OTA progress polling
    server_.on("/api/update/progress", HTTP_GET,
        [this](AsyncWebServerRequest* req) { handleOtaProgress(req); });

    log_i("API routes registered");
}

// ============================================================================
// API handler implementations
// ============================================================================

void HoneyWebServer::handleGetConfig(AsyncWebServerRequest* request) {
    JsonDocument doc;
    const Config& cfg = config_.getConfig();

    // Network
    doc["apMode"] = cfg.apMode;
    doc["ssid"] = cfg.ssid;
    doc["dhcp"] = cfg.dhcp;
    doc["ip"] = cfg.ip;
    doc["gateway"] = cfg.gateway;
    doc["subnet"] = cfg.subnet;
    doc["dns"] = cfg.dns;

    // MQTT
    doc["mqttEnabled"] = cfg.mqttEnabled;
    doc["mqttTLS"] = cfg.mqttTLS;
    doc["mqttServer"] = cfg.mqttServer;
    doc["mqttPort"] = cfg.mqttPort;
    doc["mqttUser"] = cfg.mqttUser;
    doc["mqttTopic"] = cfg.mqttTopic;

    // API
    doc["apiEnabled"] = cfg.apiEnabled;
    doc["apiTLS"] = cfg.apiTLS;
    doc["apiEndpoint"] = cfg.apiEndpoint;
    doc["apiUser"] = cfg.apiUser;

    // Servo
    doc["servoMin"] = cfg.servoMin;
    doc["servoMax"] = cfg.servoMax;
    doc["fillAngleMax"] = cfg.fillAngleMax;
    doc["fillAngleMin"] = cfg.fillAngleMin;
    doc["fineAngle"] = cfg.fineAngle;

    // Filling
    doc["targetWeight"] = cfg.targetWeight;
    doc["emptyGlassWeight"] = cfg.emptyGlassWeight;
    doc["glassTolerance"] = cfg.glassTolerance;
    doc["fineThresholdPct"] = cfg.fineThresholdPct;

    // Batch
    doc["batchNumber"] = cfg.batchNumber;
    doc["fillDate"] = cfg.fillDate;
    doc["honeyType"] = cfg.honeyType;
    doc["harvestDate"] = cfg.harvestDate;
    doc["bucketNumber"] = cfg.bucketNumber;

    sendJson(request, 200, doc);
}

void HoneyWebServer::handlePostConfig(AsyncWebServerRequest* request,
                                        JsonVariant& json) {
    JsonObject doc = json.as<JsonObject>();

    // Diagnose: log exactly what was received
    log_i("POST /api/config body: apMode=%s(isNull=%d) ssid='%s'(isNull=%d)",
          doc["apMode"].isNull() ? "NULL" : (doc["apMode"].as<bool>() ? "true" : "false"),
          doc["apMode"].isNull() ? 1 : 0,
          doc["ssid"].isNull() ? "" : doc["ssid"].as<const char*>(),
          doc["ssid"].isNull() ? 1 : 0);

    // Use !isNull() for all fields — doc["key"] is falsy for false/0 values
    if (!doc["apMode"].isNull())         config_.setAPMode(doc["apMode"]);
    if (!doc["ssid"].isNull())           config_.setSSID(doc["ssid"]);
    if (!doc["password"].isNull())       config_.setPassword(doc["password"]);
    if (!doc["dhcp"].isNull())           config_.setDHCP(doc["dhcp"]);
    if (!doc["ip"].isNull())             config_.setIP(doc["ip"]);
    if (!doc["gateway"].isNull())        config_.setGateway(doc["gateway"]);
    if (!doc["subnet"].isNull())         config_.setSubnet(doc["subnet"]);
    if (!doc["dns"].isNull())            config_.setDNS(doc["dns"]);

    if (!doc["mqttEnabled"].isNull())    config_.setMqttEnabled(doc["mqttEnabled"]);
    if (!doc["mqttTLS"].isNull())        config_.setMqttTLS(doc["mqttTLS"]);
    if (!doc["mqttServer"].isNull())     config_.setMqttServer(doc["mqttServer"]);
    if (!doc["mqttPort"].isNull())       config_.setMqttPort(doc["mqttPort"]);
    if (!doc["mqttUser"].isNull())       config_.setMqttUser(doc["mqttUser"]);
    if (!doc["mqttPassword"].isNull())   config_.setMqttPassword(doc["mqttPassword"]);
    if (!doc["mqttTopic"].isNull())      config_.setMqttTopic(doc["mqttTopic"]);

    if (!doc["apiEnabled"].isNull())     config_.setApiEnabled(doc["apiEnabled"]);
    if (!doc["apiTLS"].isNull())         config_.setApiTLS(doc["apiTLS"]);
    if (!doc["apiEndpoint"].isNull())    config_.setApiEndpoint(doc["apiEndpoint"]);
    if (!doc["apiUser"].isNull())        config_.setApiUser(doc["apiUser"]);
    if (!doc["apiToken"].isNull())       config_.setApiToken(doc["apiToken"]);

    if (!doc["servoMin"].isNull())       config_.setServoMin(doc["servoMin"]);
    if (!doc["servoMax"].isNull())       config_.setServoMax(doc["servoMax"]);
    if (!doc["fillAngleMax"].isNull())   config_.setFillAngleMax(doc["fillAngleMax"]);
    if (!doc["fillAngleMin"].isNull())   config_.setFillAngleMin(doc["fillAngleMin"]);
    if (!doc["fineAngle"].isNull())      config_.setFineAngle(doc["fineAngle"]);

    if (!doc["targetWeight"].isNull())     config_.setTargetWeight(doc["targetWeight"]);
    if (!doc["emptyGlassWeight"].isNull()) config_.setEmptyGlassWeight(doc["emptyGlassWeight"]);
    if (!doc["glassTolerance"].isNull())   config_.setGlassTolerance(doc["glassTolerance"]);
    if (!doc["fineThresholdPct"].isNull()) config_.setFineThresholdPct(doc["fineThresholdPct"]);

    if (!doc["batchNumber"].isNull())    config_.setBatchNumber(doc["batchNumber"]);
    if (!doc["fillDate"].isNull())       config_.setFillDate(doc["fillDate"]);
    if (!doc["honeyType"].isNull())      config_.setHoneyType(doc["honeyType"]);
    if (!doc["harvestDate"].isNull())    config_.setHarvestDate(doc["harvestDate"]);
    if (!doc["bucketNumber"].isNull())   config_.setBucketNumber(doc["bucketNumber"]);

    // Reload servo config
    servo_.reloadConfig();

    log_i("Config saved: apMode=%d ssid='%s' from %s",
          config_.isAPMode(), config_.getSSID(),
          ({static char _ib[16]; ipToStr(request->client()->remoteIP(), _ib, 16);}));

    // Echo back saved values so UI can confirm what was stored
    JsonDocument resp;
    resp["status"] = "Gespeichert";
    resp["apMode"] = config_.isAPMode();
    resp["ssid"] = config_.getSSID();
    sendJson(request, 200, resp);
}

void HoneyWebServer::handleCalibrateTare(AsyncWebServerRequest* request) {
    scale_.tare(true);  // Manual tare — persist offset to NVS
    sendOk(request, "Tare started");
}

void HoneyWebServer::handleCalibrateWeight(AsyncWebServerRequest* request,
                                             JsonVariant& json) {
    JsonObject doc = json.as<JsonObject>();
    if (doc["weight"].isNull()) {
        sendError(request, 400, "JSON with 'weight' expected");
        return;
    }

    float weight = doc["weight"];
    scale_.calibrate(weight);
    scale_.saveCalibration();
    sendOk(request, "Calibration started");
}

void HoneyWebServer::handleCalibrateGlass(AsyncWebServerRequest* request) {
    float weight = scale_.getWeightGrams();
    config_.setEmptyGlassWeight(weight);

    JsonDocument doc;
    doc["weight"] = weight;
    doc["message"] = "Empty glass weight saved";
    sendJson(request, 200, doc);
}

void HoneyWebServer::handleServoTest(AsyncWebServerRequest* request,
                                       JsonVariant& json) {
    JsonObject doc = json.as<JsonObject>();
    if (doc["angle"].isNull()) {
        sendError(request, 400, "JSON with 'angle' expected");
        return;
    }

    int angle = doc["angle"];
    servo_.setAngle(angle);

    JsonDocument resp;
    resp["angle"] = servo_.getCurrentAngle();
    sendJson(request, 200, resp);
}

void HoneyWebServer::handleSetMode(AsyncWebServerRequest* request,
                                     JsonVariant& json) {
    JsonObject doc = json.as<JsonObject>();
    if (doc["mode"].isNull()) {
        sendError(request, 400, "JSON with 'mode' expected");
        return;
    }

    const char* mode = doc["mode"];
    if (strcmp(mode, "stopped") == 0) {
        filling_.setMode(OperatingMode::STOPPED);
    } else if (strcmp(mode, "manual") == 0) {
        filling_.setMode(OperatingMode::MANUAL);
    } else if (strcmp(mode, "automatic") == 0) {
        filling_.setMode(OperatingMode::AUTOMATIC);
    } else {
        sendError(request, 400, "Unknown mode");
        return;
    }

    sendOk(request);
}

void HoneyWebServer::handleManualControl(AsyncWebServerRequest* request,
                                           const char* action) {
    if (safety_.isPanic()) {
        sendError(request, 409, "Panic active");
        return;
    }

    if (strcmp(action, "open") == 0) {
        filling_.manualOpen();
    } else if (strcmp(action, "fine") == 0) {
        filling_.manualFine();
    } else if (strcmp(action, "close") == 0) {
        filling_.manualClose();
    } else if (strcmp(action, "book") == 0) {
        filling_.manualBook();
    }

    sendOk(request);
}

void HoneyWebServer::handleGetSysInfo(AsyncWebServerRequest* request) {
    JsonDocument doc;
    sysinfo_.toJson(doc);
    sendJson(request, 200, doc);
}

void HoneyWebServer::handleRestart(AsyncWebServerRequest* request) {
    sendOk(request, "Restarting in 2 seconds...");
    delay(2000);
    ESP.restart();
}

void HoneyWebServer::handleExpertAdjust(AsyncWebServerRequest* request,
                                          JsonVariant& json) {
    JsonObject doc = json.as<JsonObject>();

    if (!doc["fillAngleDelta"].isNull()) {
        int delta = doc["fillAngleDelta"];
        int current = config_.getFillAngleMax();
        config_.setFillAngleMax(current + delta);
        servo_.reloadConfig();
    }
    if (!doc["fineAngleDelta"].isNull()) {
        int delta = doc["fineAngleDelta"];
        int current = config_.getFineAngle();
        config_.setFineAngle(current + delta);
        servo_.reloadConfig();
    }

    sendOk(request);
}

void HoneyWebServer::handleWifiStartScan(AsyncWebServerRequest* request) {
    log_i("WiFi scan requested from %s", ({static char _ib[16]; ipToStr(request->client()->remoteIP(), _ib, 16);}));
    wifi_.startScan();
    sendOk(request, "Scan started");
    log_i("WiFi scan response sent");
}

void HoneyWebServer::handleWifiScanResults(AsyncWebServerRequest* request) {
    JsonDocument doc;

    if (!wifi_.isScanComplete()) {
        doc["scanning"] = true;
        doc["networks"] = JsonArray();
        sendJson(request, 200, doc);
        return;
    }

    doc["scanning"] = false;
    JsonArray networks = doc["networks"].to<JsonArray>();
    int count = wifi_.getScanResultCount();

    for (int i = 0; i < count && i < 20; i++) {
        char ssid[33];
        int rssi;
        uint8_t encType;
        wifi_.getScanResult(i, ssid, rssi, encType);

        if (strlen(ssid) == 0) continue;

        JsonObject net = networks.add<JsonObject>();
        net["ssid"] = ssid;
        net["rssi"] = rssi;
        net["enc"] = (encType != WIFI_AUTH_OPEN);
    }

    // Reset scan state so next scan can start
    wifi_.scanDone();
    log_i("WiFi scan: %d networks returned", count);

    sendJson(request, 200, doc);
}

void HoneyWebServer::handleOtaUpload(AsyncWebServerRequest* request,
                                       const String& filename,
                                       size_t index, uint8_t* data,
                                       size_t len, bool final) {
    (void)request;
    (void)filename;

    size_t total = request->contentLength();
    ota_.handleChunk(data, len, index, total, final);
}

void HoneyWebServer::handleOtaProgress(AsyncWebServerRequest* request) {
    int pct = static_cast<int>(ota_.getProgress() * 100.0f);
    bool active = ota_.isUpdateInProgress();
    const char* err = ota_.getLastError();
    int len = snprintf(httpResponseBuf_, sizeof(httpResponseBuf_),
        "{\"progress\":%d,\"active\":%s,\"error\":\"%s\"}",
        pct, active ? "true" : "false", err[0] ? err : "");
    request->send(200, "application/json",
                  reinterpret_cast<const uint8_t*>(httpResponseBuf_), len);
}

// ============================================================================
// WebSocket
// ============================================================================

void HoneyWebServer::setupWebSocket() {
    ws_.onEvent([this](AsyncWebSocket* server, AsyncWebSocketClient* client,
                       AwsEventType type, void* arg, uint8_t* data, size_t len) {
        onWebSocketEvent(server, client, type, arg, data, len);
    });
    server_.addHandler(&ws_);
    log_i("WebSocket registered at /ws");
}

void HoneyWebServer::onWebSocketEvent(AsyncWebSocket* server,
                                        AsyncWebSocketClient* client,
                                        AwsEventType type, void* arg,
                                        uint8_t* data, size_t len) {
    (void)server;
    (void)arg;
    (void)data;
    (void)len;

    switch (type) {
        case WS_EVT_CONNECT:
            log_i("WS client #%u connected from %s",
                  client->id(), ({static char _ib[16]; ipToStr(client->remoteIP(), _ib, 16);}));
            break;
        case WS_EVT_DISCONNECT:
            log_i("WS client #%u disconnected", client->id());
            break;
        default:
            break;
    }
}

void HoneyWebServer::broadcastStatus() {
    if (ws_.count() == 0) return;

    // Compact JSON for minimal bandwidth
    float weight = filling_.getNetWeight();
    float absWeight = scale_.getWeightGrams();
    FillingState state = filling_.getState();
    OperatingMode mode = filling_.getMode();

    int len = snprintf(wsBuf_, sizeof(wsBuf_),
        "{\"w\":%.1f,\"nw\":%.1f,\"st\":%d,\"mo\":%d,"
        "\"cnt\":%u,\"pr\":%.2f,\"pa\":%d,\"sv\":%d}",
        weight, absWeight,
        static_cast<int>(state), static_cast<int>(mode),
        filling_.getJarCount(), filling_.getProgress(),
        safety_.isPanic() ? static_cast<int>(safety_.getPanicReason()) : 0,
        servo_.getCurrentAngle());

    ws_.textAll(wsBuf_, len);
}

// ============================================================================
// Helper methods
// ============================================================================

void HoneyWebServer::sendJson(AsyncWebServerRequest* request, int code,
                                JsonDocument& doc) {
    size_t len = serializeJson(doc, httpResponseBuf_, sizeof(httpResponseBuf_));
    AsyncWebServerResponse* resp = request->beginResponse(
        code, "application/json",
        reinterpret_cast<const uint8_t*>(httpResponseBuf_), len);
    resp->addHeader("Connection", "close");
    request->send(resp);
}

void HoneyWebServer::sendError(AsyncWebServerRequest* request, int code,
                                 const char* msg) {
    int len = snprintf(httpResponseBuf_, sizeof(httpResponseBuf_),
                       "{\"error\":\"%s\"}", msg);
    AsyncWebServerResponse* resp = request->beginResponse(
        code, "application/json",
        reinterpret_cast<const uint8_t*>(httpResponseBuf_), len);
    resp->addHeader("Connection", "close");
    request->send(resp);
}

void HoneyWebServer::sendOk(AsyncWebServerRequest* request, const char* msg) {
    int len = snprintf(httpResponseBuf_, sizeof(httpResponseBuf_),
                       "{\"status\":\"%s\"}", msg);
    AsyncWebServerResponse* resp = request->beginResponse(
        200, "application/json",
        reinterpret_cast<const uint8_t*>(httpResponseBuf_), len);
    resp->addHeader("Connection", "close");
    request->send(resp);
}
