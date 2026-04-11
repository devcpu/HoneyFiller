/**
 * @file FillingTypes.h
 * @brief Common enums and structs for the filling system.
 *
 * This file defines all shared type definitions used by multiple
 * modules (FillingStateMachine, SmartFilling, SafetyManager, WebServer).
 */

#pragma once

#include <cstdint>
#include <cstdio>

/**
 * @brief States of the filling state machine.
 */
enum class FillingState : uint8_t {
    IDLE,               ///< Waiting for jar
    GLASS_DETECTED,     ///< Jar detected on scale, tare initiated
    TARING,             ///< Tare operation in progress
    FILLING_MAIN,       ///< Main filling (large angle)
    FILLING_FINE,       ///< Fine filling (small angle)
    CLOSING,            ///< Valve closing, drip phase
    COOLDOWN,           ///< 3s wait period, measuring final weight
    COMPLETE,           ///< Done — buzzer + green LED
    GLASS_REMOVED,      ///< Jar removed, preparing for next
    PANIC,              ///< Emergency stop active
    ERROR               ///< Non-panic error
};

/**
 * @brief Operating modes of the machine.
 */
enum class OperatingMode : uint8_t {
    STOPPED,            ///< Stopped, no automation
    MANUAL,             ///< Manual operation (touch/web buttons)
    AUTOMATIC           ///< Fully automatic with smart filling
};

/**
 * @brief Reasons for a panic stop.
 */
enum class PanicReason : uint8_t {
    NONE,               ///< No panic active
    TOUCH_PANIC,        ///< Panic touch sensor triggered
    NO_WEIGHT_CHANGE,   ///< No weight increase with open valve (5s)
    WEIGHT_DROP,        ///< Weight dropped by >10g during filling
    WEIGHT_OVERSHOOT,   ///< Weight > target weight + 10g
    WATCHDOG,           ///< Watchdog timeout (FillingTask hung)
    SYSTEM_ERROR        ///< General system error
};

/**
 * @brief Result of a completed jar filling.
 *
 * Enqueued into the resultQueue for MQTT/API reporting.
 */
struct FillingResult {
    float targetWeight;         ///< Configured target weight in g
    float actualWeight;         ///< Actual final weight in g
    float dripAmount;           ///< Post-closure drip amount in g
    uint32_t fillTimeMs;        ///< Fill duration in milliseconds
    uint32_t jarNumber;         ///< Running jar number for this session
    uint32_t bootTs;            ///< Unix epoch at boot (NTP), 0 if unavailable — session ID
    uint32_t bucketNumber;      ///< Honey bucket number
    char batchNumber[33];       ///< Batch number
    char fillDate[11];          ///< Fill date (YYYY-MM-DD)
    char harvestDate[11];       ///< Harvest date (YYYY-MM-DD)
    char honeyType[33];         ///< Honey type
    // --- Diagnostic fields (serialized only with -DFILL_REPORT_VERBOSE) ---
    int fillAngle;              ///< Main fill angle used in degrees
    float fineThresholdWeight;  ///< Weight at switch main→fine fill in g
    float cutoffWeight;         ///< Cutoff weight (valve close threshold) in g
};

/**
 * @brief Empirically learned servo angles for a jar fill session.
 *
 * Learned at the end of each jar (mainAngle = angle at fine fill entry,
 * fineAngle = angle at valve close). The next jar starts at these angles
 * and the ±5° feedback loop takes over.
 */
struct AngleProfile {
    int   mainAngle;       ///< Main fill servo angle (empirical — last working angle)
    int   fineAngle;       ///< Fine fill servo angle (empirical — last working angle)
    float fineThreshold;   ///< Switch weight main→fine fill
    bool  valid;           ///< true only when actual fill data is available
};

/**
 * @brief Serialize a FillingResult as JSON into a caller-supplied buffer.
 *
 * Shared by MqttClient and ApiClient to avoid code duplication.
 * With -DFILL_REPORT_VERBOSE, also appends diagnostic fields.
 *
 * @param result  The filling result to serialize.
 * @param buf     Destination buffer.
 * @param bufLen  Destination buffer size in bytes.
 * @return Number of bytes written (excluding null terminator).
 */
inline int formatFillingResultJson(const FillingResult& result, char* buf, size_t bufLen) {
    int n = snprintf(buf, bufLen,
        "{\"jar\":%u,\"boot\":%u"
        ",\"target\":%.1f,\"actual\":%.1f,\"drip\":%.1f,\"time_ms\":%u"
        ",\"batch\":\"%s\",\"date\":\"%s\",\"harvest\":\"%s\""
        ",\"type\":\"%s\",\"bucket\":%u",
        (unsigned)result.jarNumber,
        (unsigned)result.bootTs,
        result.targetWeight,
        result.actualWeight,
        result.dripAmount,
        (unsigned)result.fillTimeMs,
        result.batchNumber,
        result.fillDate,
        result.harvestDate,
        result.honeyType,
        (unsigned)result.bucketNumber);
#ifdef FILL_REPORT_VERBOSE
    n += snprintf(buf + n, bufLen - (size_t)n,
        ",\"angle\":%d,\"fine_thr\":%.1f,\"cutoff\":%.1f",
        result.fillAngle,
        result.fineThresholdWeight,
        result.cutoffWeight);
#endif
    if (n < (int)bufLen - 1) {
        buf[n++] = '}';
        buf[n] = '\0';
    }
    return n;
}
