/**
 * @file ConfigManager.h
 * @brief NVS-basierte Konfigurationsverwaltung.
 *
 * Alle Einstellungen werden im NVS (Non-Volatile Storage) des ESP32
 * persistiert und im RAM gecacht. Lese-Zugriffe erfolgen direkt aus
 * dem Cache (kein NVS-Zugriff), Schreib-Zugriffe aktualisieren
 * sowohl NVS als auch Cache.
 */

#pragma once

#include <Preferences.h>
#include <cstdint>

/**
 * @brief Gecachte Konfigurationsstruktur.
 *
 * Alle Konfigurationswerte in einem zusammenhaengenden Struct,
 * einmalig allokiert — kein Heap-Fragmentierungsrisiko.
 */
struct Config {
    // --- Netzwerk ---
    bool apMode;                ///< true = Access-Point, false = Client
    char ssid[33];              ///< WLAN SSID
    char password[65];          ///< WLAN Passwort
    bool dhcp;                  ///< true = DHCP, false = statische IP
    uint32_t ip;                ///< Statische IP (Network-Byte-Order)
    uint32_t gateway;           ///< Gateway
    uint32_t subnet;            ///< Subnetzmaske
    uint32_t dns;               ///< DNS-Server

    // --- MQTT ---
    bool mqttEnabled;           ///< MQTT aktiv
    bool mqttTLS;               ///< MQTT mit TLS
    char mqttServer[65];        ///< MQTT-Broker Adresse
    uint16_t mqttPort;          ///< MQTT-Port (default 1883/8883)
    char mqttUser[33];          ///< MQTT-Benutzername
    char mqttPassword[65];      ///< MQTT-Passwort
    char mqttTopic[65];         ///< MQTT-Topic

    // --- API ---
    bool apiEnabled;            ///< REST-API Reporting aktiv
    bool apiTLS;                ///< API mit TLS
    char apiEndpoint[129];      ///< API-Endpoint (IP/Name + Pfad)
    char apiUser[33];           ///< API-Benutzername
    char apiToken[129];         ///< API-Passwort/Token

    // --- Servo ---
    int servoMin;               ///< Minimaler Servo-Winkel (geschlossen)
    int servoMax;               ///< Maximaler Servo-Winkel
    int fillAngleMax;           ///< Hauptfuellung max. Winkel
    int fillAngleMin;           ///< Hauptfuellung min. Winkel
    int fineAngle;              ///< Feinfuell-Winkel

    // --- Abfuellung ---
    float targetWeight;         ///< Zielgewicht in Gramm
    float emptyGlassWeight;     ///< Leergewicht Glas in Gramm
    float glassTolerance;       ///< Toleranz fuer Glas-Erkennung in Gramm
    float fineThresholdPct;     ///< Umschalt-Schwelle auf Feinfuellung (0.85-0.90)

    // --- Charge ---
    char batchNumber[33];       ///< Chargennummer
    char fillDate[11];          ///< Abfuelldatum (YYYY-MM-DD)
    char honeyType[33];         ///< Honigsorte
    char harvestDate[11];       ///< Erntedatum
    uint32_t bucketNumber;      ///< Eimernummer

    // --- Waage ---
    float calibrationFactor;    ///< HX711 Kalibrierfaktor
    long tareOffset;            ///< HX711 Tara-Offset
};

/**
 * @class ConfigManager
 * @brief Verwaltet alle Konfigurationseinstellungen via NVS.
 *
 * Verwendung:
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
     * @brief NVS oeffnen und alle Werte in den Cache laden.
     * @return true bei Erfolg, false bei NVS-Fehler.
     */
    bool begin();

    /**
     * @brief Alle Konfigurationswerte auf Compile-time Defaults setzen und in NVS speichern.
     */
    void loadDefaults();

    // --- Netzwerk Getter ---
    bool isAPMode() const { return cfg_.apMode; }
    const char* getSSID() const { return cfg_.ssid; }
    const char* getPassword() const { return cfg_.password; }
    bool isDHCP() const { return cfg_.dhcp; }
    uint32_t getIP() const { return cfg_.ip; }
    uint32_t getGateway() const { return cfg_.gateway; }
    uint32_t getSubnet() const { return cfg_.subnet; }
    uint32_t getDNS() const { return cfg_.dns; }

    // --- MQTT Getter ---
    bool isMqttEnabled() const { return cfg_.mqttEnabled; }
    bool isMqttTLS() const { return cfg_.mqttTLS; }
    const char* getMqttServer() const { return cfg_.mqttServer; }
    uint16_t getMqttPort() const { return cfg_.mqttPort; }
    const char* getMqttUser() const { return cfg_.mqttUser; }
    const char* getMqttPassword() const { return cfg_.mqttPassword; }
    const char* getMqttTopic() const { return cfg_.mqttTopic; }

    // --- API Getter ---
    bool isApiEnabled() const { return cfg_.apiEnabled; }
    bool isApiTLS() const { return cfg_.apiTLS; }
    const char* getApiEndpoint() const { return cfg_.apiEndpoint; }
    const char* getApiUser() const { return cfg_.apiUser; }
    const char* getApiToken() const { return cfg_.apiToken; }

    // --- Servo Getter ---
    int getServoMin() const { return cfg_.servoMin; }
    int getServoMax() const { return cfg_.servoMax; }
    int getFillAngleMax() const { return cfg_.fillAngleMax; }
    int getFillAngleMin() const { return cfg_.fillAngleMin; }
    int getFineAngle() const { return cfg_.fineAngle; }

    // --- Abfuellung Getter ---
    float getTargetWeight() const { return cfg_.targetWeight; }
    float getEmptyGlassWeight() const { return cfg_.emptyGlassWeight; }
    float getGlassTolerance() const { return cfg_.glassTolerance; }
    float getFineThresholdPct() const { return cfg_.fineThresholdPct; }

    // --- Charge Getter ---
    const char* getBatchNumber() const { return cfg_.batchNumber; }
    const char* getFillDate() const { return cfg_.fillDate; }
    const char* getHoneyType() const { return cfg_.honeyType; }
    const char* getHarvestDate() const { return cfg_.harvestDate; }
    uint32_t getBucketNumber() const { return cfg_.bucketNumber; }

    // --- Waage Getter ---
    float getCalibrationFactor() const { return cfg_.calibrationFactor; }
    long getTareOffset() const { return cfg_.tareOffset; }

    // --- Setter (schreiben NVS + aktualisieren Cache) ---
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
     * @brief Direkter Zugriff auf die gecachte Config-Struktur (read-only).
     * @return Konstante Referenz auf die Config.
     */
    const Config& getConfig() const { return cfg_; }

private:
    Preferences prefs_;     ///< ESP32 NVS-Wrapper
    Config cfg_;            ///< Gecachter Konfigurationszustand

    /**
     * @brief Alle Werte aus NVS in den Cache laden.
     */
    void loadFromNVS();
};
