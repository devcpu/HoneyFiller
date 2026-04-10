/**
 * @file MqttClient.cpp
 * @brief Implementierung des MQTT-Clients.
 */

#include "MqttClient.h"
#include <Arduino.h>
#include <cstdio>
#include <cstring>

/// Minimaler Abstand zwischen Reconnect-Versuchen (5 Sekunden)
static constexpr uint32_t RECONNECT_INTERVAL_MS = 5000;

MqttClient::MqttClient(ConfigManager& config)
    : config_(config)
    , mqttClient_(wifiClient_)
    , lastReconnectMs_(0)
    , enabled_(false) {
    memset(errorMsg_, 0, sizeof(errorMsg_));
    memset(jsonBuf_, 0, sizeof(jsonBuf_));
}

bool MqttClient::begin() {
    enabled_ = config_.isMqttEnabled();
    if (!enabled_) {
        log_i("MQTT deaktiviert");
        return true;
    }

    // TLS oder Plain Client zuweisen
    if (config_.isMqttTLS()) {
        secureClient_.setInsecure();  // Zertifikatsvalidierung ueberspringen
        mqttClient_.setClient(secureClient_);
    } else {
        mqttClient_.setClient(wifiClient_);
    }

    mqttClient_.setServer(config_.getMqttServer(), config_.getMqttPort());
    mqttClient_.setBufferSize(512);

    log_i("MQTT konfiguriert: %s:%d (TLS=%d)",
          config_.getMqttServer(), config_.getMqttPort(), config_.isMqttTLS());

    return reconnect();
}

bool MqttClient::isConnected() {
    if (!enabled_) return false;
    return mqttClient_.connected();
}

void MqttClient::loop() {
    if (!enabled_) return;

    if (mqttClient_.connected()) {
        mqttClient_.loop();
    } else {
        // Reconnect mit Rate-Limiting
        uint32_t now = millis();
        if ((now - lastReconnectMs_) >= RECONNECT_INTERVAL_MS) {
            lastReconnectMs_ = now;
            reconnect();
        }
    }
}

bool MqttClient::publish(const FillingResult& result) {
    if (!enabled_) return false;

    if (!mqttClient_.connected()) {
        if (!reconnect()) {
            return false;
        }
    }

    int len = formatJson(result, jsonBuf_, sizeof(jsonBuf_));
    if (len <= 0) {
        snprintf(errorMsg_, sizeof(errorMsg_), "JSON-Serialisierung fehlgeschlagen");
        return false;
    }

    bool ok = mqttClient_.publish(config_.getMqttTopic(), jsonBuf_, len);
    if (!ok) {
        snprintf(errorMsg_, sizeof(errorMsg_), "MQTT publish fehlgeschlagen");
        log_w("MQTT publish failed on topic %s", config_.getMqttTopic());
        return false;
    }

    clearError();
    log_i("MQTT published: %s (%d bytes)", config_.getMqttTopic(), len);
    return true;
}

bool MqttClient::reconnect() {
    if (!enabled_) return false;

    const char* user = config_.getMqttUser();
    const char* pass = config_.getMqttPassword();

    bool hasCredentials = (strlen(user) > 0);
    bool connected;

    if (hasCredentials) {
        connected = mqttClient_.connect("HoneyFiller", user, pass);
    } else {
        connected = mqttClient_.connect("HoneyFiller");
    }

    if (connected) {
        clearError();
        log_i("MQTT verbunden mit %s", config_.getMqttServer());
        return true;
    } else {
        snprintf(errorMsg_, sizeof(errorMsg_), "MQTT Verbindung fehlgeschlagen (rc=%d)",
                 mqttClient_.state());
        log_w("MQTT connect failed: rc=%d", mqttClient_.state());
        return false;
    }
}

int MqttClient::formatJson(const FillingResult& result, char* buf, size_t bufLen) {
    return snprintf(buf, bufLen,
        "{\"jar\":%u,\"target\":%.1f,\"actual\":%.1f,\"drip\":%.1f,"
        "\"time_ms\":%u,\"batch\":\"%s\",\"date\":\"%s\",\"type\":\"%s\"}",
        (unsigned)result.jarNumber,
        result.targetWeight,
        result.actualWeight,
        result.dripAmount,
        (unsigned)result.fillTimeMs,
        result.batchNumber,
        result.fillDate,
        result.honeyType);
}
