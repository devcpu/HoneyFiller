/**
 * @file ConfigManager.cpp
 * @brief Implementierung der NVS-basierten Konfigurationsverwaltung.
 */

#include "ConfigManager.h"
#include "config_defaults.h"
#include <cstring>

static const char* NVS_NAMESPACE = "honeycfg";

bool ConfigManager::begin() {
    if (!prefs_.begin(NVS_NAMESPACE, false)) {
        return false;
    }

    // Pruefen ob bereits initialisiert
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

    // Netzwerk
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

    // Abfuellung
    cfg_.targetWeight = DEFAULT_TARGET_WEIGHT;
    cfg_.emptyGlassWeight = DEFAULT_EMPTY_GLASS_WEIGHT;
    cfg_.glassTolerance = DEFAULT_GLASS_TOLERANCE;
    cfg_.fineThresholdPct = DEFAULT_FINE_THRESHOLD_PCT;

    // Charge
    cfg_.bucketNumber = 0;

    // Waage
    cfg_.calibrationFactor = 1.0f;
    cfg_.tareOffset = 0;

    // In NVS persistieren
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

// --- Netzwerk Setter ---

void ConfigManager::setAPMode(bool ap) {
    cfg_.apMode = ap;
    prefs_.putBool("apMode", ap);
}

void ConfigManager::setSSID(const char* ssid) {
    strncpy(cfg_.ssid, ssid, sizeof(cfg_.ssid) - 1);
    cfg_.ssid[sizeof(cfg_.ssid) - 1] = '\0';
    prefs_.putString("ssid", cfg_.ssid);
}

void ConfigManager::setPassword(const char* password) {
    strncpy(cfg_.password, password, sizeof(cfg_.password) - 1);
    cfg_.password[sizeof(cfg_.password) - 1] = '\0';
    prefs_.putString("password", cfg_.password);
}

void ConfigManager::setDHCP(bool dhcp) {
    cfg_.dhcp = dhcp;
    prefs_.putBool("dhcp", dhcp);
}

void ConfigManager::setIP(uint32_t ip) {
    cfg_.ip = ip;
    prefs_.putUInt("ip", ip);
}

void ConfigManager::setGateway(uint32_t gw) {
    cfg_.gateway = gw;
    prefs_.putUInt("gateway", gw);
}

void ConfigManager::setSubnet(uint32_t subnet) {
    cfg_.subnet = subnet;
    prefs_.putUInt("subnet", subnet);
}

void ConfigManager::setDNS(uint32_t dns) {
    cfg_.dns = dns;
    prefs_.putUInt("dns", dns);
}

// --- MQTT Setter ---

void ConfigManager::setMqttEnabled(bool enabled) {
    cfg_.mqttEnabled = enabled;
    prefs_.putBool("mqttEn", enabled);
}

void ConfigManager::setMqttTLS(bool tls) {
    cfg_.mqttTLS = tls;
    prefs_.putBool("mqttTLS", tls);
}

void ConfigManager::setMqttServer(const char* server) {
    strncpy(cfg_.mqttServer, server, sizeof(cfg_.mqttServer) - 1);
    cfg_.mqttServer[sizeof(cfg_.mqttServer) - 1] = '\0';
    prefs_.putString("mqttSrv", cfg_.mqttServer);
}

void ConfigManager::setMqttPort(uint16_t port) {
    cfg_.mqttPort = port;
    prefs_.putUShort("mqttPort", port);
}

void ConfigManager::setMqttUser(const char* user) {
    strncpy(cfg_.mqttUser, user, sizeof(cfg_.mqttUser) - 1);
    cfg_.mqttUser[sizeof(cfg_.mqttUser) - 1] = '\0';
    prefs_.putString("mqttUser", cfg_.mqttUser);
}

void ConfigManager::setMqttPassword(const char* password) {
    strncpy(cfg_.mqttPassword, password, sizeof(cfg_.mqttPassword) - 1);
    cfg_.mqttPassword[sizeof(cfg_.mqttPassword) - 1] = '\0';
    prefs_.putString("mqttPass", cfg_.mqttPassword);
}

void ConfigManager::setMqttTopic(const char* topic) {
    strncpy(cfg_.mqttTopic, topic, sizeof(cfg_.mqttTopic) - 1);
    cfg_.mqttTopic[sizeof(cfg_.mqttTopic) - 1] = '\0';
    prefs_.putString("mqttTopic", cfg_.mqttTopic);
}

// --- API Setter ---

void ConfigManager::setApiEnabled(bool enabled) {
    cfg_.apiEnabled = enabled;
    prefs_.putBool("apiEn", enabled);
}

void ConfigManager::setApiTLS(bool tls) {
    cfg_.apiTLS = tls;
    prefs_.putBool("apiTLS", tls);
}

void ConfigManager::setApiEndpoint(const char* endpoint) {
    strncpy(cfg_.apiEndpoint, endpoint, sizeof(cfg_.apiEndpoint) - 1);
    cfg_.apiEndpoint[sizeof(cfg_.apiEndpoint) - 1] = '\0';
    prefs_.putString("apiEP", cfg_.apiEndpoint);
}

void ConfigManager::setApiUser(const char* user) {
    strncpy(cfg_.apiUser, user, sizeof(cfg_.apiUser) - 1);
    cfg_.apiUser[sizeof(cfg_.apiUser) - 1] = '\0';
    prefs_.putString("apiUser", cfg_.apiUser);
}

void ConfigManager::setApiToken(const char* token) {
    strncpy(cfg_.apiToken, token, sizeof(cfg_.apiToken) - 1);
    cfg_.apiToken[sizeof(cfg_.apiToken) - 1] = '\0';
    prefs_.putString("apiToken", cfg_.apiToken);
}

// --- Servo Setter ---

void ConfigManager::setServoMin(int angle) {
    cfg_.servoMin = angle;
    prefs_.putInt("srvMin", angle);
}

void ConfigManager::setServoMax(int angle) {
    cfg_.servoMax = angle;
    prefs_.putInt("srvMax", angle);
}

void ConfigManager::setFillAngleMax(int angle) {
    cfg_.fillAngleMax = angle;
    prefs_.putInt("fillMax", angle);
}

void ConfigManager::setFillAngleMin(int angle) {
    cfg_.fillAngleMin = angle;
    prefs_.putInt("fillMin", angle);
}

void ConfigManager::setFineAngle(int angle) {
    cfg_.fineAngle = angle;
    prefs_.putInt("fineAng", angle);
}

// --- Abfuellung Setter ---

void ConfigManager::setTargetWeight(float weight) {
    cfg_.targetWeight = weight;
    prefs_.putFloat("targetW", weight);
}

void ConfigManager::setEmptyGlassWeight(float weight) {
    cfg_.emptyGlassWeight = weight;
    prefs_.putFloat("emptyW", weight);
}

void ConfigManager::setGlassTolerance(float tolerance) {
    cfg_.glassTolerance = tolerance;
    prefs_.putFloat("glassTol", tolerance);
}

void ConfigManager::setFineThresholdPct(float pct) {
    cfg_.fineThresholdPct = pct;
    prefs_.putFloat("finePct", pct);
}

// --- Charge Setter ---

void ConfigManager::setBatchNumber(const char* batch) {
    strncpy(cfg_.batchNumber, batch, sizeof(cfg_.batchNumber) - 1);
    cfg_.batchNumber[sizeof(cfg_.batchNumber) - 1] = '\0';
    prefs_.putString("batch", cfg_.batchNumber);
}

void ConfigManager::setFillDate(const char* date) {
    strncpy(cfg_.fillDate, date, sizeof(cfg_.fillDate) - 1);
    cfg_.fillDate[sizeof(cfg_.fillDate) - 1] = '\0';
    prefs_.putString("fillDate", cfg_.fillDate);
}

void ConfigManager::setHoneyType(const char* type) {
    strncpy(cfg_.honeyType, type, sizeof(cfg_.honeyType) - 1);
    cfg_.honeyType[sizeof(cfg_.honeyType) - 1] = '\0';
    prefs_.putString("honeyType", cfg_.honeyType);
}

void ConfigManager::setHarvestDate(const char* date) {
    strncpy(cfg_.harvestDate, date, sizeof(cfg_.harvestDate) - 1);
    cfg_.harvestDate[sizeof(cfg_.harvestDate) - 1] = '\0';
    prefs_.putString("harvest", cfg_.harvestDate);
}

void ConfigManager::setBucketNumber(uint32_t num) {
    cfg_.bucketNumber = num;
    prefs_.putUInt("bucketNr", num);
}

// --- Waage Setter ---

void ConfigManager::setCalibrationFactor(float factor) {
    cfg_.calibrationFactor = factor;
    prefs_.putFloat("calFact", factor);
}

void ConfigManager::setTareOffset(long offset) {
    cfg_.tareOffset = offset;
    prefs_.putLong("tareOff", offset);
}
