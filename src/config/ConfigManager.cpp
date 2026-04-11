/**
 * @file ConfigManager.cpp
 * @brief Implementation of the NVS-based configuration management.
 */

#include "ConfigManager.h"
#include "config_defaults.h"
#include <Arduino.h>
#include <cstring>

/// Log warning if NVS write fails. putString returns 0 for empty strings (not an error).
#define NVS_CHECK_NUM(call, key) do { if ((call) == 0) log_w("NVS write failed: %s", key); } while(0)
#define NVS_CHECK_STR(call, key) (call)

static const char* NVS_NAMESPACE = "honeycfg";

bool ConfigManager::begin() {
    if (!prefs_.begin(NVS_NAMESPACE, false)) {
        return false;
    }

    // Check whether already initialized
    if (!prefs_.isKey("init")) {
        loadDefaults();
        prefs_.putBool("init", true);
    } else {
        loadFromNVS();
    }

    return true;
}

void ConfigManager::loadDefaults() {
    memset(&cfg_, 0, sizeof(cfg_));

    // Network
    cfg_.apMode = true;
    strncpy(cfg_.ssid, DEFAULT_AP_SSID, sizeof(cfg_.ssid) - 1);
    strncpy(cfg_.password, DEFAULT_AP_PASSWORD, sizeof(cfg_.password) - 1);
    cfg_.dhcp = true;
    cfg_.ip = 0;
    cfg_.gateway = 0;
    cfg_.subnet = 0;
    cfg_.dns = 0;

    // MQTT
    cfg_.mqttEnabled = false;
    cfg_.mqttTLS = false;
    cfg_.mqttPort = 1883;

    // API
    cfg_.apiEnabled = false;
    cfg_.apiTLS = false;

    // Servo
    cfg_.servoMin = DEFAULT_SERVO_MIN_ANGLE;
    cfg_.servoMax = DEFAULT_SERVO_MAX_ANGLE;
    cfg_.fillAngleMax = DEFAULT_FILL_ANGLE_MAX;
    cfg_.fillAngleMin = DEFAULT_FILL_ANGLE_MIN;
    cfg_.fineAngle = DEFAULT_FINE_ANGLE;

    // Filling
    cfg_.targetWeight = DEFAULT_TARGET_WEIGHT;
    cfg_.emptyGlassWeight = DEFAULT_EMPTY_GLASS_WEIGHT;
    cfg_.glassTolerance = DEFAULT_GLASS_TOLERANCE;
    cfg_.fineThresholdPct = DEFAULT_FINE_THRESHOLD_PCT;

    // Batch
    cfg_.bucketNumber = 0;

    // Scale
    cfg_.calibrationFactor = 1.0f;
    cfg_.tareOffset = 0;

    // Persist to NVS
    prefs_.putBool("apMode", cfg_.apMode);
    prefs_.putString("ssid", cfg_.ssid);
    prefs_.putString("password", cfg_.password);
    prefs_.putBool("dhcp", cfg_.dhcp);
    prefs_.putUInt("ip", cfg_.ip);
    prefs_.putUInt("gateway", cfg_.gateway);
    prefs_.putUInt("subnet", cfg_.subnet);
    prefs_.putUInt("dns", cfg_.dns);

    prefs_.putBool("mqttEn", cfg_.mqttEnabled);
    prefs_.putBool("mqttTLS", cfg_.mqttTLS);
    prefs_.putString("mqttSrv", cfg_.mqttServer);
    prefs_.putUShort("mqttPort", cfg_.mqttPort);
    prefs_.putString("mqttUser", cfg_.mqttUser);
    prefs_.putString("mqttPass", cfg_.mqttPassword);
    prefs_.putString("mqttTopic", cfg_.mqttTopic);

    prefs_.putBool("apiEn", cfg_.apiEnabled);
    prefs_.putBool("apiTLS", cfg_.apiTLS);
    prefs_.putString("apiEP", cfg_.apiEndpoint);
    prefs_.putString("apiUser", cfg_.apiUser);
    prefs_.putString("apiToken", cfg_.apiToken);

    prefs_.putInt("srvMin", cfg_.servoMin);
    prefs_.putInt("srvMax", cfg_.servoMax);
    prefs_.putInt("fillMax", cfg_.fillAngleMax);
    prefs_.putInt("fillMin", cfg_.fillAngleMin);
    prefs_.putInt("fineAng", cfg_.fineAngle);

    prefs_.putFloat("targetW", cfg_.targetWeight);
    prefs_.putFloat("emptyW", cfg_.emptyGlassWeight);
    prefs_.putFloat("glassTol", cfg_.glassTolerance);
    prefs_.putFloat("finePct", cfg_.fineThresholdPct);

    prefs_.putString("batch", cfg_.batchNumber);
    prefs_.putString("fillDate", cfg_.fillDate);
    prefs_.putString("honeyType", cfg_.honeyType);
    prefs_.putString("harvest", cfg_.harvestDate);
    prefs_.putUInt("bucketNr", cfg_.bucketNumber);

    prefs_.putFloat("calFact", cfg_.calibrationFactor);
    prefs_.putLong("tareOff", cfg_.tareOffset);
}

void ConfigManager::loadFromNVS() {
    memset(&cfg_, 0, sizeof(cfg_));

    cfg_.apMode = prefs_.getBool("apMode", true);
    prefs_.getString("ssid", cfg_.ssid, sizeof(cfg_.ssid));
    log_i("loadFromNVS: apMode=%d ssid='%s'", (int)cfg_.apMode, cfg_.ssid);
    prefs_.getString("password", cfg_.password, sizeof(cfg_.password));
    cfg_.dhcp = prefs_.getBool("dhcp", true);
    cfg_.ip = prefs_.getUInt("ip", 0);
    cfg_.gateway = prefs_.getUInt("gateway", 0);
    cfg_.subnet = prefs_.getUInt("subnet", 0);
    cfg_.dns = prefs_.getUInt("dns", 0);

    cfg_.mqttEnabled = prefs_.getBool("mqttEn", false);
    cfg_.mqttTLS = prefs_.getBool("mqttTLS", false);
    prefs_.getString("mqttSrv", cfg_.mqttServer, sizeof(cfg_.mqttServer));
    cfg_.mqttPort = prefs_.getUShort("mqttPort", 1883);
    prefs_.getString("mqttUser", cfg_.mqttUser, sizeof(cfg_.mqttUser));
    prefs_.getString("mqttPass", cfg_.mqttPassword, sizeof(cfg_.mqttPassword));
    prefs_.getString("mqttTopic", cfg_.mqttTopic, sizeof(cfg_.mqttTopic));

    cfg_.apiEnabled = prefs_.getBool("apiEn", false);
    cfg_.apiTLS = prefs_.getBool("apiTLS", false);
    prefs_.getString("apiEP", cfg_.apiEndpoint, sizeof(cfg_.apiEndpoint));
    prefs_.getString("apiUser", cfg_.apiUser, sizeof(cfg_.apiUser));
    prefs_.getString("apiToken", cfg_.apiToken, sizeof(cfg_.apiToken));

    cfg_.servoMin = prefs_.getInt("srvMin", DEFAULT_SERVO_MIN_ANGLE);
    cfg_.servoMax = prefs_.getInt("srvMax", DEFAULT_SERVO_MAX_ANGLE);
    cfg_.fillAngleMax = prefs_.getInt("fillMax", DEFAULT_FILL_ANGLE_MAX);
    cfg_.fillAngleMin = prefs_.getInt("fillMin", DEFAULT_FILL_ANGLE_MIN);
    cfg_.fineAngle = prefs_.getInt("fineAng", DEFAULT_FINE_ANGLE);

    cfg_.targetWeight = prefs_.getFloat("targetW", DEFAULT_TARGET_WEIGHT);
    cfg_.emptyGlassWeight = prefs_.getFloat("emptyW", DEFAULT_EMPTY_GLASS_WEIGHT);
    cfg_.glassTolerance = prefs_.getFloat("glassTol", DEFAULT_GLASS_TOLERANCE);
    cfg_.fineThresholdPct = prefs_.getFloat("finePct", DEFAULT_FINE_THRESHOLD_PCT);

    prefs_.getString("batch", cfg_.batchNumber, sizeof(cfg_.batchNumber));
    prefs_.getString("fillDate", cfg_.fillDate, sizeof(cfg_.fillDate));
    prefs_.getString("honeyType", cfg_.honeyType, sizeof(cfg_.honeyType));
    prefs_.getString("harvest", cfg_.harvestDate, sizeof(cfg_.harvestDate));
    cfg_.bucketNumber = prefs_.getUInt("bucketNr", 0);

    cfg_.calibrationFactor = prefs_.getFloat("calFact", 1.0f);
    cfg_.tareOffset = prefs_.getLong("tareOff", 0);
}

// --- Network Setters ---

void ConfigManager::setAPMode(bool ap) {
    cfg_.apMode = ap;
    size_t written = prefs_.putBool("apMode", ap);
    log_i("setAPMode(%d) -> NVS written=%d bytes", (int)ap, (int)written);
    if (written == 0) log_w("NVS write failed: apMode");
}

void ConfigManager::setSSID(const char* ssid) {
    strncpy(cfg_.ssid, ssid, sizeof(cfg_.ssid) - 1);
    cfg_.ssid[sizeof(cfg_.ssid) - 1] = '\0';
    // Trim trailing whitespace (scan results may include trailing spaces)
    int len = strlen(cfg_.ssid);
    while (len > 0 && (cfg_.ssid[len - 1] == ' ' || cfg_.ssid[len - 1] == '\t')) {
        cfg_.ssid[--len] = '\0';
    }
    NVS_CHECK_STR(prefs_.putString("ssid", cfg_.ssid), "ssid");
}

void ConfigManager::setPassword(const char* password) {
    strncpy(cfg_.password, password, sizeof(cfg_.password) - 1);
    cfg_.password[sizeof(cfg_.password) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("password", cfg_.password), "password");
}

void ConfigManager::setDHCP(bool dhcp) {
    cfg_.dhcp = dhcp;
    NVS_CHECK_NUM(prefs_.putBool("dhcp", dhcp), "dhcp");
}

void ConfigManager::setIP(uint32_t ip) {
    cfg_.ip = ip;
    NVS_CHECK_NUM(prefs_.putUInt("ip", ip), "ip");
}

void ConfigManager::setGateway(uint32_t gw) {
    cfg_.gateway = gw;
    NVS_CHECK_NUM(prefs_.putUInt("gateway", gw), "gateway");
}

void ConfigManager::setSubnet(uint32_t subnet) {
    cfg_.subnet = subnet;
    NVS_CHECK_NUM(prefs_.putUInt("subnet", subnet), "subnet");
}

void ConfigManager::setDNS(uint32_t dns) {
    cfg_.dns = dns;
    NVS_CHECK_NUM(prefs_.putUInt("dns", dns), "dns");
}

// --- MQTT Setters ---

void ConfigManager::setMqttEnabled(bool enabled) {
    cfg_.mqttEnabled = enabled;
    NVS_CHECK_NUM(prefs_.putBool("mqttEn", enabled), "mqttEn");
}

void ConfigManager::setMqttTLS(bool tls) {
    cfg_.mqttTLS = tls;
    NVS_CHECK_NUM(prefs_.putBool("mqttTLS", tls), "mqttTLS");
}

void ConfigManager::setMqttServer(const char* server) {
    strncpy(cfg_.mqttServer, server, sizeof(cfg_.mqttServer) - 1);
    cfg_.mqttServer[sizeof(cfg_.mqttServer) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("mqttSrv", cfg_.mqttServer), "mqttSrv");
}

void ConfigManager::setMqttPort(uint16_t port) {
    cfg_.mqttPort = port;
    NVS_CHECK_NUM(prefs_.putUShort("mqttPort", port), "mqttPort");
}

void ConfigManager::setMqttUser(const char* user) {
    strncpy(cfg_.mqttUser, user, sizeof(cfg_.mqttUser) - 1);
    cfg_.mqttUser[sizeof(cfg_.mqttUser) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("mqttUser", cfg_.mqttUser), "mqttUser");
}

void ConfigManager::setMqttPassword(const char* password) {
    strncpy(cfg_.mqttPassword, password, sizeof(cfg_.mqttPassword) - 1);
    cfg_.mqttPassword[sizeof(cfg_.mqttPassword) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("mqttPass", cfg_.mqttPassword), "mqttPass");
}

void ConfigManager::setMqttTopic(const char* topic) {
    strncpy(cfg_.mqttTopic, topic, sizeof(cfg_.mqttTopic) - 1);
    cfg_.mqttTopic[sizeof(cfg_.mqttTopic) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("mqttTopic", cfg_.mqttTopic), "mqttTopic");
}

// --- API Setters ---

void ConfigManager::setApiEnabled(bool enabled) {
    cfg_.apiEnabled = enabled;
    NVS_CHECK_NUM(prefs_.putBool("apiEn", enabled), "apiEn");
}

void ConfigManager::setApiTLS(bool tls) {
    cfg_.apiTLS = tls;
    NVS_CHECK_NUM(prefs_.putBool("apiTLS", tls), "apiTLS");
}

void ConfigManager::setApiEndpoint(const char* endpoint) {
    strncpy(cfg_.apiEndpoint, endpoint, sizeof(cfg_.apiEndpoint) - 1);
    cfg_.apiEndpoint[sizeof(cfg_.apiEndpoint) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("apiEP", cfg_.apiEndpoint), "apiEP");
}

void ConfigManager::setApiUser(const char* user) {
    strncpy(cfg_.apiUser, user, sizeof(cfg_.apiUser) - 1);
    cfg_.apiUser[sizeof(cfg_.apiUser) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("apiUser", cfg_.apiUser), "apiUser");
}

void ConfigManager::setApiToken(const char* token) {
    strncpy(cfg_.apiToken, token, sizeof(cfg_.apiToken) - 1);
    cfg_.apiToken[sizeof(cfg_.apiToken) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("apiToken", cfg_.apiToken), "apiToken");
}

// --- Servo Setters (with bounds validation) ---

void ConfigManager::setServoMin(int angle) {
    cfg_.servoMin = constrain(angle, 0, 180);
    NVS_CHECK_NUM(prefs_.putInt("srvMin", cfg_.servoMin), "srvMin");
}

void ConfigManager::setServoMax(int angle) {
    cfg_.servoMax = constrain(angle, 0, 180);
    NVS_CHECK_NUM(prefs_.putInt("srvMax", cfg_.servoMax), "srvMax");
}

void ConfigManager::setFillAngleMax(int angle) {
    cfg_.fillAngleMax = constrain(angle, 0, 180);
    NVS_CHECK_NUM(prefs_.putInt("fillMax", cfg_.fillAngleMax), "fillMax");
}

void ConfigManager::setFillAngleMin(int angle) {
    cfg_.fillAngleMin = constrain(angle, 0, 180);
    NVS_CHECK_NUM(prefs_.putInt("fillMin", cfg_.fillAngleMin), "fillMin");
}

void ConfigManager::setFineAngle(int angle) {
    cfg_.fineAngle = constrain(angle, 0, 180);
    NVS_CHECK_NUM(prefs_.putInt("fineAng", cfg_.fineAngle), "fineAng");
}

// --- Filling Setters (with bounds validation) ---

void ConfigManager::setTargetWeight(float weight) {
    if (weight < 1.0f) weight = 1.0f;
    if (weight > 10000.0f) weight = 10000.0f;
    cfg_.targetWeight = weight;
    NVS_CHECK_NUM(prefs_.putFloat("targetW", weight), "targetW");
}

void ConfigManager::setEmptyGlassWeight(float weight) {
    if (weight < 0.0f) weight = 0.0f;
    if (weight > 5000.0f) weight = 5000.0f;
    cfg_.emptyGlassWeight = weight;
    NVS_CHECK_NUM(prefs_.putFloat("emptyW", weight), "emptyW");
}

void ConfigManager::setGlassTolerance(float tolerance) {
    if (tolerance < 0.0f) tolerance = 0.0f;
    if (tolerance > 500.0f) tolerance = 500.0f;
    cfg_.glassTolerance = tolerance;
    NVS_CHECK_NUM(prefs_.putFloat("glassTol", tolerance), "glassTol");
}

void ConfigManager::setFineThresholdPct(float pct) {
    if (pct < 0.5f) pct = 0.5f;
    if (pct > 0.99f) pct = 0.99f;
    cfg_.fineThresholdPct = pct;
    NVS_CHECK_NUM(prefs_.putFloat("finePct", pct), "finePct");
}

// --- Batch Setters ---

void ConfigManager::setBatchNumber(const char* batch) {
    strncpy(cfg_.batchNumber, batch, sizeof(cfg_.batchNumber) - 1);
    cfg_.batchNumber[sizeof(cfg_.batchNumber) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("batch", cfg_.batchNumber), "batch");
}

void ConfigManager::setFillDate(const char* date) {
    strncpy(cfg_.fillDate, date, sizeof(cfg_.fillDate) - 1);
    cfg_.fillDate[sizeof(cfg_.fillDate) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("fillDate", cfg_.fillDate), "fillDate");
}

void ConfigManager::setHoneyType(const char* type) {
    strncpy(cfg_.honeyType, type, sizeof(cfg_.honeyType) - 1);
    cfg_.honeyType[sizeof(cfg_.honeyType) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("honeyType", cfg_.honeyType), "honeyType");
}

void ConfigManager::setHarvestDate(const char* date) {
    strncpy(cfg_.harvestDate, date, sizeof(cfg_.harvestDate) - 1);
    cfg_.harvestDate[sizeof(cfg_.harvestDate) - 1] = '\0';
    NVS_CHECK_STR(prefs_.putString("harvest", cfg_.harvestDate), "harvest");
}

void ConfigManager::setBucketNumber(uint32_t num) {
    cfg_.bucketNumber = num;
    NVS_CHECK_NUM(prefs_.putUInt("bucketNr", num), "bucketNr");
}

// --- Scale Setters ---

void ConfigManager::setCalibrationFactor(float factor) {
    cfg_.calibrationFactor = factor;
    NVS_CHECK_NUM(prefs_.putFloat("calFact", factor), "calFact");
}

void ConfigManager::setTareOffset(long offset) {
    cfg_.tareOffset = offset;
    NVS_CHECK_NUM(prefs_.putLong("tareOff", offset), "tareOff");
}
