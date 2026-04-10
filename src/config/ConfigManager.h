/**
 * @file ConfigManager.h
 * @brief NVS-based configuration management.
 *
 * All settings are persisted in the ESP32's NVS (Non-Volatile Storage)
 * and cached in RAM. Read accesses are served directly from the cache
 * (no NVS access), write accesses update both NVS and cache.
 */

#pragma once

#include <Preferences.h>
#include <cstdint>

/**
 * @brief Cached configuration structure.
 *
 * All configuration values in a contiguous struct,
 * allocated once — no heap fragmentation risk.
 */
struct Config {
    // --- Network ---
    bool apMode;                ///< true = Access Point, false = Client
    char ssid[33];              ///< WiFi SSID
    char password[65];          ///< WiFi password
    bool dhcp;                  ///< true = DHCP, false = static IP
    uint32_t ip;                ///< Static IP (network byte order)
    uint32_t gateway;           ///< Gateway
    uint32_t subnet;            ///< Subnet mask
    uint32_t dns;               ///< DNS server

    // --- MQTT ---
    bool mqttEnabled;           ///< MQTT enabled
    bool mqttTLS;               ///< MQTT with TLS
    char mqttServer[65];        ///< MQTT broker address
    uint16_t mqttPort;          ///< MQTT port (default 1883/8883)
    char mqttUser[33];          ///< MQTT username
    char mqttPassword[65];      ///< MQTT password
    char mqttTopic[65];         ///< MQTT topic

    // --- API ---
    bool apiEnabled;            ///< REST API reporting enabled
    bool apiTLS;                ///< API with TLS
    char apiEndpoint[129];      ///< API endpoint (IP/hostname + path)
    char apiUser[33];           ///< API username
    char apiToken[129];         ///< API password/token

    // --- Servo ---
    int servoMin;               ///< Minimum servo angle (closed)
    int servoMax;               ///< Maximum servo angle
    int fillAngleMax;           ///< Main filling max angle
    int fillAngleMin;           ///< Main filling min angle
    int fineAngle;              ///< Fine filling angle

    // --- Filling ---
    float targetWeight;         ///< Target weight in grams
    float emptyGlassWeight;     ///< Empty glass weight in grams
    float glassTolerance;       ///< Tolerance for glass detection in grams
    float fineThresholdPct;     ///< Threshold for switching to fine filling (0.85-0.90)

    // --- Batch ---
    char batchNumber[33];       ///< Batch number
    char fillDate[11];          ///< Fill date (YYYY-MM-DD)
    char honeyType[33];         ///< Honey variety
    char harvestDate[11];       ///< Harvest date
    uint32_t bucketNumber;      ///< Bucket number

    // --- Scale ---
    float calibrationFactor;    ///< HX711 calibration factor
    long tareOffset;            ///< HX711 tare offset
};

/**
 * @class ConfigManager
 * @brief Manages all configuration settings via NVS.
 *
 * Usage:
 * @code
 *   ConfigManager config;
 *   config.begin();
 *   float target = config.getTargetWeight();
 *   config.setTargetWeight(250.0f);
 * @endcode
 */
class ConfigManager {
public:
    /**
     * @brief Open NVS and load all values into the cache.
     * @return true on success, false on NVS error.
     */
    bool begin();

    /**
     * @brief Reset all configuration values to compile-time defaults and persist to NVS.
     */
    void loadDefaults();

    // --- Network Getters ---
    bool isAPMode() const { return cfg_.apMode; }
    const char* getSSID() const { return cfg_.ssid; }
    const char* getPassword() const { return cfg_.password; }
    bool isDHCP() const { return cfg_.dhcp; }
    uint32_t getIP() const { return cfg_.ip; }
    uint32_t getGateway() const { return cfg_.gateway; }
    uint32_t getSubnet() const { return cfg_.subnet; }
    uint32_t getDNS() const { return cfg_.dns; }

    // --- MQTT Getters ---
    bool isMqttEnabled() const { return cfg_.mqttEnabled; }
    bool isMqttTLS() const { return cfg_.mqttTLS; }
    const char* getMqttServer() const { return cfg_.mqttServer; }
    uint16_t getMqttPort() const { return cfg_.mqttPort; }
    const char* getMqttUser() const { return cfg_.mqttUser; }
    const char* getMqttPassword() const { return cfg_.mqttPassword; }
    const char* getMqttTopic() const { return cfg_.mqttTopic; }

    // --- API Getters ---
    bool isApiEnabled() const { return cfg_.apiEnabled; }
    bool isApiTLS() const { return cfg_.apiTLS; }
    const char* getApiEndpoint() const { return cfg_.apiEndpoint; }
    const char* getApiUser() const { return cfg_.apiUser; }
    const char* getApiToken() const { return cfg_.apiToken; }

    // --- Servo Getters ---
    int getServoMin() const { return cfg_.servoMin; }
    int getServoMax() const { return cfg_.servoMax; }
    int getFillAngleMax() const { return cfg_.fillAngleMax; }
    int getFillAngleMin() const { return cfg_.fillAngleMin; }
    int getFineAngle() const { return cfg_.fineAngle; }

    // --- Filling Getters ---
    float getTargetWeight() const { return cfg_.targetWeight; }
    float getEmptyGlassWeight() const { return cfg_.emptyGlassWeight; }
    float getGlassTolerance() const { return cfg_.glassTolerance; }
    float getFineThresholdPct() const { return cfg_.fineThresholdPct; }

    // --- Batch Getters ---
    const char* getBatchNumber() const { return cfg_.batchNumber; }
    const char* getFillDate() const { return cfg_.fillDate; }
    const char* getHoneyType() const { return cfg_.honeyType; }
    const char* getHarvestDate() const { return cfg_.harvestDate; }
    uint32_t getBucketNumber() const { return cfg_.bucketNumber; }

    // --- Scale Getters ---
    float getCalibrationFactor() const { return cfg_.calibrationFactor; }
    long getTareOffset() const { return cfg_.tareOffset; }

    // --- Setters (write NVS + update cache) ---
    void setAPMode(bool ap);
    void setSSID(const char* ssid);
    void setPassword(const char* password);
    void setDHCP(bool dhcp);
    void setIP(uint32_t ip);
    void setGateway(uint32_t gw);
    void setSubnet(uint32_t subnet);
    void setDNS(uint32_t dns);

    void setMqttEnabled(bool enabled);
    void setMqttTLS(bool tls);
    void setMqttServer(const char* server);
    void setMqttPort(uint16_t port);
    void setMqttUser(const char* user);
    void setMqttPassword(const char* password);
    void setMqttTopic(const char* topic);

    void setApiEnabled(bool enabled);
    void setApiTLS(bool tls);
    void setApiEndpoint(const char* endpoint);
    void setApiUser(const char* user);
    void setApiToken(const char* token);

    void setServoMin(int angle);
    void setServoMax(int angle);
    void setFillAngleMax(int angle);
    void setFillAngleMin(int angle);
    void setFineAngle(int angle);

    void setTargetWeight(float weight);
    void setEmptyGlassWeight(float weight);
    void setGlassTolerance(float tolerance);
    void setFineThresholdPct(float pct);

    void setBatchNumber(const char* batch);
    void setFillDate(const char* date);
    void setHoneyType(const char* type);
    void setHarvestDate(const char* date);
    void setBucketNumber(uint32_t num);

    void setCalibrationFactor(float factor);
    void setTareOffset(long offset);

    /**
     * @brief Direct access to the cached config structure (read-only).
     * @return Constant reference to the Config.
     */
    const Config& getConfig() const { return cfg_; }

private:
    Preferences prefs_;     ///< ESP32 NVS wrapper
    Config cfg_;            ///< Cached configuration state

    /**
     * @brief Load all values from NVS into the cache.
     */
    void loadFromNVS();
};
