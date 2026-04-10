/**
 * @file SystemInfo.cpp
 * @brief Implementierung der System-Informationen.
 */

#include "SystemInfo.h"
#include <Arduino.h>
#include <esp_system.h>

void SystemInfo::toJson(JsonDocument& doc) const {
    doc["version"] = getVersion();
    doc["buildDate"] = getBuildDate();
    doc["gitHash"] = getGitHash();
    doc["uptime"] = getUptimeSeconds();

    // Chip-Info
    esp_chip_info_t chipInfo;
    esp_chip_info(&chipInfo);

    doc["chipModel"] = ESP.getChipModel();
    doc["chipRevision"] = ESP.getChipRevision();
    doc["chipCores"] = chipInfo.cores;
    doc["cpuFreqMHz"] = ESP.getCpuFreqMHz();

    // Chip-ID (MAC)
    uint64_t chipId = ESP.getEfuseMac();
    char chipIdStr[18];
    snprintf(chipIdStr, sizeof(chipIdStr), "%04X%08X",
             (uint16_t)(chipId >> 32), (uint32_t)chipId);
    doc["chipId"] = chipIdStr;

    // Reset-Reason
    doc["resetReason"] = (int)esp_reset_reason();

    // Flash
    doc["flashSize"] = ESP.getFlashChipSize();
    doc["flashSpeed"] = ESP.getFlashChipSpeed();
    doc["sketchSize"] = ESP.getSketchSize();
    doc["freeSketchSpace"] = ESP.getFreeSketchSpace();
    doc["sketchMD5"] = ESP.getSketchMD5();

    // Heap
    doc["heapSize"] = ESP.getHeapSize();
    doc["freeHeap"] = getFreeHeap();
    doc["minFreeHeap"] = getMinFreeHeap();
    doc["maxAllocHeap"] = ESP.getMaxAllocHeap();
    doc["heapFragmentation"] = getHeapFragmentation();

    // SDK
    doc["sdkVersion"] = ESP.getSdkVersion();
}

const char* SystemInfo::getVersion() const {
    return GIT_TAG;
}

const char* SystemInfo::getBuildDate() const {
    return BUILD_TIMESTAMP;
}

const char* SystemInfo::getGitHash() const {
    return GIT_HASH;
}

uint32_t SystemInfo::getFreeHeap() const {
    return ESP.getFreeHeap();
}

uint32_t SystemInfo::getMinFreeHeap() const {
    return ESP.getMinFreeHeap();
}

uint8_t SystemInfo::getHeapFragmentation() const {
    uint32_t freeHeap = ESP.getFreeHeap();
    uint32_t maxAlloc = ESP.getMaxAllocHeap();
    if (freeHeap == 0) return 100;
    return 100 - (maxAlloc * 100 / freeHeap);
}

uint32_t SystemInfo::getUptimeSeconds() const {
    return millis() / 1000;
}
