/**
 * @file FillingTypes.h
 * @brief Common enums and structs for the filling system.
 *
 * This file defines all shared type definitions used by multiple
 * modules (FillingStateMachine, SmartFilling, SafetyManager, WebServer).
 */

#pragma once

#include <cstdint>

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
    float targetWeight;     ///< Configured target weight in g
    float actualWeight;     ///< Actual final weight in g
    float dripAmount;       ///< Post-closure drip amount in g
    uint32_t fillTimeMs;    ///< Fill time in milliseconds
    uint32_t jarNumber;     ///< Running jar number for this session
    char batchNumber[33];   ///< Batch number
    char fillDate[11];      ///< Fill date (YYYY-MM-DD)
    char honeyType[33];     ///< Honey type
};

/**
 * @brief Consistency profile, determined by SmartFilling.
 */
struct ConsistencyProfile {
    float flowRateGPerSec;          ///< Measured flow rate in g/s
    int recommendedFillAngle;       ///< Recommended main fill angle
    int recommendedFineAngle;       ///< Recommended fine fill angle
    float recommendedFineThreshold; ///< Switch threshold main->fine (0.85-0.90)
};
