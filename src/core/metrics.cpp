#include "core/metrics.h"
#include "utils/json_helper.h"
#include "common.h"
#include <iomanip>
#include <sstream>
#include <cstring>

namespace SysMon {

// MetricSample Implementation
MetricSample::MetricSample() 
    : timestamp(std::chrono::system_clock::now())
    , cpuTotalPercent(0.0f)
    , numCores(0)
    , memUsedBytes(0)
    , memTotalBytes(0)
    , memAvailableBytes(0)
    , pageFileUsedBytes(0)
    , pageFileTotalBytes(0)
    , diskReadBps(0)
    , diskWriteBps(0)
    , diskQueueLength(0)
    , netUpBps(0)
    , netDownBps(0)
    , netConnectionCount(0)
    , systemLoadPercent(0.0f)
    , processCount(0)
    , threadCount(0)
    , handleCount(0) {
    cpuPerCorePercent.fill(0.0f);
}

MetricSample::MetricSample(const std::chrono::system_clock::time_point& ts)
    : MetricSample() {
    timestamp = ts;
}

std::string MetricSample::toJson() const {
    JsonValue json = JsonHelper::createObject();
    
    json["timestamp"] = JsonHelper::timestampToString(timestamp);
    json["cpuTotalPercent"] = cpuTotalPercent;
    json["numCores"] = static_cast<int64_t>(numCores);
    
    // CPU per-core array
    JsonValue cpuCores = JsonHelper::createArray();
    for (size_t i = 0; i < numCores && i < MAX_CPU_CORES; ++i) {
        cpuCores.push_back(JsonValue(cpuPerCorePercent[i]));
    }
    json["cpuPerCorePercent"] = cpuCores;
    
    // Memory
    json["memUsedBytes"] = static_cast<int64_t>(memUsedBytes);
    json["memTotalBytes"] = static_cast<int64_t>(memTotalBytes);
    json["memAvailableBytes"] = static_cast<int64_t>(memAvailableBytes);
    json["pageFileUsedBytes"] = static_cast<int64_t>(pageFileUsedBytes);
    json["pageFileTotalBytes"] = static_cast<int64_t>(pageFileTotalBytes);
    
    // Disk I/O
    json["diskReadBps"] = static_cast<int64_t>(diskReadBps);
    json["diskWriteBps"] = static_cast<int64_t>(diskWriteBps);
    json["diskQueueLength"] = static_cast<int64_t>(diskQueueLength);
    
    // Network I/O
    json["netUpBps"] = static_cast<int64_t>(netUpBps);
    json["netDownBps"] = static_cast<int64_t>(netDownBps);
    json["netConnectionCount"] = static_cast<int64_t>(netConnectionCount);
    
    // System load
    json["systemLoadPercent"] = systemLoadPercent;
    json["processCount"] = static_cast<int64_t>(processCount);
    json["threadCount"] = static_cast<int64_t>(threadCount);
    json["handleCount"] = static_cast<int64_t>(handleCount);
    
    return json.toString();
}

bool MetricSample::fromJson(const std::string& jsonStr) {
    auto result = JsonValue::parse(jsonStr);
    if (result.hasError()) {
        return false;
    }
    
    const JsonValue& json = result.value();
    if (!json.isObject()) {
        return false;
    }
    
    try {
        // Parse timestamp
        if (json.hasKey("timestamp")) {
            timestamp = JsonHelper::timestampFromString(json["timestamp"].asString());
        }
        
        // Parse CPU data
        cpuTotalPercent = static_cast<float>(json["cpuTotalPercent"].asDouble(0.0));
        numCores = static_cast<uint8_t>(json["numCores"].asInt(0));
        
        if (json.hasKey("cpuPerCorePercent") && json["cpuPerCorePercent"].isArray()) {
            const auto& coreArray = json["cpuPerCorePercent"].asArray();
            size_t coreCount = std::min(coreArray.size(), static_cast<size_t>(MAX_CPU_CORES));
            for (size_t i = 0; i < coreCount; ++i) {
                cpuPerCorePercent[i] = static_cast<float>(coreArray[i].asDouble(0.0));
            }
        }
        
        // Parse memory data
        memUsedBytes = static_cast<uint64_t>(json["memUsedBytes"].asInt(0));
        memTotalBytes = static_cast<uint64_t>(json["memTotalBytes"].asInt(0));
        memAvailableBytes = static_cast<uint64_t>(json["memAvailableBytes"].asInt(0));
        pageFileUsedBytes = static_cast<uint64_t>(json["pageFileUsedBytes"].asInt(0));
        pageFileTotalBytes = static_cast<uint64_t>(json["pageFileTotalBytes"].asInt(0));
        
        // Parse disk I/O data
        diskReadBps = static_cast<uint64_t>(json["diskReadBps"].asInt(0));
        diskWriteBps = static_cast<uint64_t>(json["diskWriteBps"].asInt(0));
        diskQueueLength = static_cast<uint64_t>(json["diskQueueLength"].asInt(0));
        
        // Parse network I/O data
        netUpBps = static_cast<uint64_t>(json["netUpBps"].asInt(0));
        netDownBps = static_cast<uint64_t>(json["netDownBps"].asInt(0));
        netConnectionCount = static_cast<uint32_t>(json["netConnectionCount"].asInt(0));
        
        // Parse system load data
        systemLoadPercent = static_cast<float>(json["systemLoadPercent"].asDouble(0.0));
        processCount = static_cast<uint32_t>(json["processCount"].asInt(0));
        threadCount = static_cast<uint32_t>(json["threadCount"].asInt(0));
        handleCount = static_cast<uint64_t>(json["handleCount"].asInt(0));
        
        return true;
    } catch (...) {
        return false;
    }
}

std::string MetricSample::toCsv() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    
    // Timestamp
    oss << JsonHelper::timestampToString(timestamp) << ",";
    
    // CPU data
    oss << cpuTotalPercent << "," << static_cast<int>(numCores) << ",";
    
    // Memory data (convert to MB for readability)
    oss << (memUsedBytes / 1024 / 1024) << ","
        << (memTotalBytes / 1024 / 1024) << ","
        << (memAvailableBytes / 1024 / 1024) << ","
        << (pageFileUsedBytes / 1024 / 1024) << ","
        << (pageFileTotalBytes / 1024 / 1024) << ",";
    
    // Disk I/O (convert to KB/s for readability)
    oss << (diskReadBps / 1024) << ","
        << (diskWriteBps / 1024) << ","
        << diskQueueLength << ",";
    
    // Network I/O (convert to KB/s for readability)
    oss << (netUpBps / 1024) << ","
        << (netDownBps / 1024) << ","
        << netConnectionCount << ",";
    
    // System load
    oss << systemLoadPercent << ","
        << processCount << ","
        << threadCount << ","
        << handleCount;
    
    return oss.str();
}

std::string MetricSample::csvHeader() {
    return "Timestamp,CPU_Total_%,CPU_Cores,Memory_Used_MB,Memory_Total_MB,"
           "Memory_Available_MB,PageFile_Used_MB,PageFile_Total_MB,"
           "Disk_Read_KB/s,Disk_Write_KB/s,Disk_Queue_Length,"
           "Network_Up_KB/s,Network_Down_KB/s,Network_Connections,"
           "System_Load_%,Process_Count,Thread_Count,Handle_Count";
}

float MetricSample::getMemoryPercent() const {
    if (memTotalBytes == 0) return 0.0f;
    return (static_cast<float>(memUsedBytes) / static_cast<float>(memTotalBytes)) * 100.0f;
}

float MetricSample::getPageFilePercent() const {
    if (pageFileTotalBytes == 0) return 0.0f;
    return (static_cast<float>(pageFileUsedBytes) / static_cast<float>(pageFileTotalBytes)) * 100.0f;
}

bool MetricSample::isValid() const {
    return memTotalBytes > 0 && numCores > 0 && numCores <= MAX_CPU_CORES;
}

void MetricSample::reset() {
    *this = MetricSample();
}

// ProcessRow Implementation
ProcessRow::ProcessRow()
    : pid(0)
    , parentPid(0)
    , cpuPercent(0.0f)
    , memPercent(0.0f)
    , memPrivateBytes(0)
    , memWorkingSetBytes(0)
    , memVirtualBytes(0)
    , diskReadBps(0)
    , diskWriteBps(0)
    , netSendBps(0)
    , netReceiveBps(0)
    , status(ProcessStatus::Unknown)
    , priority(ProcessPriority::Unknown)
    , threadCount(0)
    , handleCount(0)
    , startTime(std::chrono::system_clock::now())
    , cpuTimeMs(0)
    , isAccessible(false)
    , isSystem(false)
    , isProtected(false) {
    std::memset(name, 0, sizeof(name));
    std::memset(executablePath, 0, sizeof(executablePath));
}

ProcessRow::ProcessRow(uint32_t processId) : ProcessRow() {
    pid = processId;
}

std::string ProcessRow::toJson() const {
    JsonValue json = JsonHelper::createObject();
    
    json["pid"] = static_cast<int64_t>(pid);
    json["parentPid"] = static_cast<int64_t>(parentPid);
    json["name"] = std::string(name);
    json["executablePath"] = std::string(executablePath);
    
    // Resource usage
    json["cpuPercent"] = cpuPercent;
    json["memPercent"] = memPercent;
    json["memPrivateBytes"] = static_cast<int64_t>(memPrivateBytes);
    json["memWorkingSetBytes"] = static_cast<int64_t>(memWorkingSetBytes);
    json["memVirtualBytes"] = static_cast<int64_t>(memVirtualBytes);
    
    // I/O statistics
    json["diskReadBps"] = static_cast<int64_t>(diskReadBps);
    json["diskWriteBps"] = static_cast<int64_t>(diskWriteBps);
    json["netSendBps"] = static_cast<int64_t>(netSendBps);
    json["netReceiveBps"] = static_cast<int64_t>(netReceiveBps);
    
    // Process attributes
    json["status"] = static_cast<int>(status);
    json["priority"] = static_cast<int>(priority);
    json["threadCount"] = static_cast<int64_t>(threadCount);
    json["handleCount"] = static_cast<int64_t>(handleCount);
    
    // Timing
    json["startTime"] = JsonHelper::timestampToString(startTime);
    json["cpuTimeMs"] = static_cast<int64_t>(cpuTimeMs);
    
    // Flags
    json["isAccessible"] = isAccessible;
    json["isSystem"] = isSystem;
    json["isProtected"] = isProtected;
    
    return json.toString();
}

bool ProcessRow::fromJson(const std::string& jsonStr) {
    auto result = JsonValue::parse(jsonStr);
    if (result.hasError()) {
        return false;
    }
    
    const JsonValue& json = result.value();
    if (!json.isObject()) {
        return false;
    }
    
    try {
        pid = static_cast<uint32_t>(json["pid"].asInt(0));
        parentPid = static_cast<uint32_t>(json["parentPid"].asInt(0));
        
        std::string nameStr = json["name"].asString("");
        std::string pathStr = json["executablePath"].asString("");
        
        std::strncpy(name, nameStr.c_str(), sizeof(name) - 1);
        std::strncpy(executablePath, pathStr.c_str(), sizeof(executablePath) - 1);
        name[sizeof(name) - 1] = '\0';
        executablePath[sizeof(executablePath) - 1] = '\0';
        
        // Resource usage
        cpuPercent = static_cast<float>(json["cpuPercent"].asDouble(0.0));
        memPercent = static_cast<float>(json["memPercent"].asDouble(0.0));
        memPrivateBytes = static_cast<uint64_t>(json["memPrivateBytes"].asInt(0));
        memWorkingSetBytes = static_cast<uint64_t>(json["memWorkingSetBytes"].asInt(0));
        memVirtualBytes = static_cast<uint64_t>(json["memVirtualBytes"].asInt(0));
        
        // I/O statistics
        diskReadBps = static_cast<uint64_t>(json["diskReadBps"].asInt(0));
        diskWriteBps = static_cast<uint64_t>(json["diskWriteBps"].asInt(0));
        netSendBps = static_cast<uint64_t>(json["netSendBps"].asInt(0));
        netReceiveBps = static_cast<uint64_t>(json["netReceiveBps"].asInt(0));
        
        // Process attributes
        status = static_cast<ProcessStatus>(json["status"].asInt(static_cast<int>(ProcessStatus::Unknown)));
        priority = static_cast<ProcessPriority>(json["priority"].asInt(static_cast<int>(ProcessPriority::Unknown)));
        threadCount = static_cast<uint32_t>(json["threadCount"].asInt(0));
        handleCount = static_cast<uint32_t>(json["handleCount"].asInt(0));
        
        // Timing
        if (json.hasKey("startTime")) {
            startTime = JsonHelper::timestampFromString(json["startTime"].asString());
        }
        cpuTimeMs = static_cast<uint64_t>(json["cpuTimeMs"].asInt(0));
        
        // Flags
        isAccessible = json["isAccessible"].asBool(false);
        isSystem = json["isSystem"].asBool(false);
        isProtected = json["isProtected"].asBool(false);
        
        return true;
    } catch (...) {
        return false;
    }
}

std::string ProcessRow::toCsv() const {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(2);
    
    oss << pid << ","
        << parentPid << ","
        << "\"" << name << "\","
        << "\"" << executablePath << "\","
        << cpuPercent << ","
        << memPercent << ","
        << (memPrivateBytes / 1024) << ","     // KB
        << (memWorkingSetBytes / 1024) << ","  // KB
        << (memVirtualBytes / 1024) << ","     // KB
        << (diskReadBps / 1024) << ","         // KB/s
        << (diskWriteBps / 1024) << ","        // KB/s
        << (netSendBps / 1024) << ","          // KB/s
        << (netReceiveBps / 1024) << ","       // KB/s
        << getStatusString() << ","
        << getPriorityString() << ","
        << threadCount << ","
        << handleCount << ","
        << JsonHelper::timestampToString(startTime) << ","
        << cpuTimeMs << ","
        << (isAccessible ? "1" : "0") << ","
        << (isSystem ? "1" : "0") << ","
        << (isProtected ? "1" : "0");
    
    return oss.str();
}

std::string ProcessRow::csvHeader() {
    return "PID,Parent_PID,Name,Executable_Path,CPU_%,Memory_%,"
           "Private_Memory_KB,Working_Set_KB,Virtual_Memory_KB,"
           "Disk_Read_KB/s,Disk_Write_KB/s,Network_Send_KB/s,Network_Receive_KB/s,"
           "Status,Priority,Thread_Count,Handle_Count,Start_Time,CPU_Time_Ms,"
           "Accessible,System,Protected";
}

std::string ProcessRow::getStatusString() const {
    switch (status) {
        case ProcessStatus::Running: return "Running";
        case ProcessStatus::Sleeping: return "Sleeping";
        case ProcessStatus::Suspended: return "Suspended";
        case ProcessStatus::NotResponding: return "Not Responding";
        case ProcessStatus::Protected: return "Protected";
        case ProcessStatus::Terminating: return "Terminating";
        default: return "Unknown";
    }
}

std::string ProcessRow::getPriorityString() const {
    switch (priority) {
        case ProcessPriority::Idle: return "Idle";
        case ProcessPriority::BelowNormal: return "Below Normal";
        case ProcessPriority::Normal: return "Normal";
        case ProcessPriority::AboveNormal: return "Above Normal";
        case ProcessPriority::High: return "High";
        case ProcessPriority::Realtime: return "Realtime";
        default: return "Unknown";
    }
}

std::string ProcessRow::getFormattedCpuTime() const {
    return DataUtils::formatDuration(cpuTimeMs);
}

std::string ProcessRow::getFormattedMemory() const {
    return DataUtils::formatBytes(memWorkingSetBytes);
}

bool ProcessRow::isValid() const {
    return pid > 0 && std::strlen(name) > 0;
}

void ProcessRow::reset() {
    *this = ProcessRow();
}

bool ProcessRow::operator<(const ProcessRow& other) const {
    return pid < other.pid;
}

bool ProcessRow::operator==(const ProcessRow& other) const {
    return pid == other.pid;
}

// Settings Implementation
Settings::Settings() {
    resetToDefaults();
}

std::string Settings::toJson() const {
    JsonValue json = JsonHelper::createObject();
    
    // Core monitoring settings
    json["refreshIntervalMs"] = static_cast<int64_t>(refreshIntervalMs);
    json["historyLength"] = static_cast<int64_t>(historyLength);
    json["maxProcessCount"] = static_cast<int64_t>(maxProcessCount);
    json["lowResourceMode"] = lowResourceMode;
    
    // UI and display settings
    json["theme"] = theme;
    json["enableGraphs"] = enableGraphs;
    json["sortColumn"] = static_cast<int>(sortColumn);
    json["sortAscending"] = sortAscending;
    json["showProtectedProcesses"] = showProtectedProcesses;
    json["uiRefreshRate"] = static_cast<int64_t>(uiRefreshRate);
    
    // Logging and persistence
    json["logEnabled"] = logEnabled;
    json["logPath"] = logPath;
    json["maxLogFileSize"] = static_cast<int64_t>(maxLogFileSize);
    json["logRotationCount"] = static_cast<int64_t>(logRotationCount);
    json["autoSaveInterval"] = static_cast<int64_t>(autoSaveInterval);
    json["enableDebugLogging"] = enableDebugLogging;
    
    // Performance and resource management
    json["enableSmoothingEMA"] = enableSmoothingEMA;
    json["smoothingAlpha"] = smoothingAlpha;
    json["memoryThresholdWarning"] = memoryThresholdWarning;
    json["cpuThresholdWarning"] = cpuThresholdWarning;
    json["diskThresholdWarning"] = diskThresholdWarning;
    json["networkThresholdWarning"] = networkThresholdWarning;
    
    // Process management settings
    json["confirmProcessTermination"] = confirmProcessTermination;
    json["enableProcessFiltering"] = enableProcessFiltering;
    json["processTerminationTimeout"] = static_cast<int64_t>(processTerminationTimeout);
    json["enableAutoResourceManagement"] = enableAutoResourceManagement;
    
    // Advanced settings
    json["enablePerformanceProfiling"] = enablePerformanceProfiling;
    json["cpuCoreCount"] = static_cast<int64_t>(cpuCoreCount);
    json["enableKeyboardShortcuts"] = enableKeyboardShortcuts;
    json["windowTitle"] = windowTitle;
    json["enableSystemTrayIntegration"] = enableSystemTrayIntegration;
    
    return json.toString(true);
}

bool Settings::fromJson(const std::string& jsonStr) {
    auto result = JsonValue::parse(jsonStr);
    if (result.hasError()) {
        return false;
    }
    
    const JsonValue& json = result.value();
    if (!json.isObject()) {
        return false;
    }
    
    try {
        // Core monitoring settings
        refreshIntervalMs = static_cast<uint32_t>(json["refreshIntervalMs"].asInt(refreshIntervalMs));
        historyLength = static_cast<uint32_t>(json["historyLength"].asInt(historyLength));
        maxProcessCount = static_cast<uint32_t>(json["maxProcessCount"].asInt(maxProcessCount));
        lowResourceMode = json["lowResourceMode"].asBool(lowResourceMode);
        
        // UI and display settings
        theme = json["theme"].asString(theme);
        enableGraphs = json["enableGraphs"].asBool(enableGraphs);
        sortColumn = static_cast<ProcessSortColumn>(json["sortColumn"].asInt(static_cast<int>(sortColumn)));
        sortAscending = json["sortAscending"].asBool(sortAscending);
        showProtectedProcesses = json["showProtectedProcesses"].asBool(showProtectedProcesses);
        uiRefreshRate = static_cast<uint32_t>(json["uiRefreshRate"].asInt(uiRefreshRate));
        
        // Logging and persistence
        logEnabled = json["logEnabled"].asBool(logEnabled);
        logPath = json["logPath"].asString(logPath);
        maxLogFileSize = static_cast<uint64_t>(json["maxLogFileSize"].asInt(maxLogFileSize));
        logRotationCount = static_cast<uint32_t>(json["logRotationCount"].asInt(logRotationCount));
        autoSaveInterval = static_cast<uint32_t>(json["autoSaveInterval"].asInt(autoSaveInterval));
        enableDebugLogging = json["enableDebugLogging"].asBool(enableDebugLogging);
        
        // Performance and resource management
        enableSmoothingEMA = json["enableSmoothingEMA"].asBool(enableSmoothingEMA);
        smoothingAlpha = static_cast<float>(json["smoothingAlpha"].asDouble(smoothingAlpha));
        memoryThresholdWarning = static_cast<float>(json["memoryThresholdWarning"].asDouble(memoryThresholdWarning));
        cpuThresholdWarning = static_cast<float>(json["cpuThresholdWarning"].asDouble(cpuThresholdWarning));
        diskThresholdWarning = static_cast<float>(json["diskThresholdWarning"].asDouble(diskThresholdWarning));
        networkThresholdWarning = static_cast<float>(json["networkThresholdWarning"].asDouble(networkThresholdWarning));
        
        // Process management settings
        confirmProcessTermination = json["confirmProcessTermination"].asBool(confirmProcessTermination);
        enableProcessFiltering = json["enableProcessFiltering"].asBool(enableProcessFiltering);
        processTerminationTimeout = static_cast<uint32_t>(json["processTerminationTimeout"].asInt(processTerminationTimeout));
        enableAutoResourceManagement = json["enableAutoResourceManagement"].asBool(enableAutoResourceManagement);
        
        // Advanced settings
        enablePerformanceProfiling = json["enablePerformanceProfiling"].asBool(enablePerformanceProfiling);
        cpuCoreCount = static_cast<uint32_t>(json["cpuCoreCount"].asInt(cpuCoreCount));
        enableKeyboardShortcuts = json["enableKeyboardShortcuts"].asBool(enableKeyboardShortcuts);
        windowTitle = json["windowTitle"].asString(windowTitle);
        enableSystemTrayIntegration = json["enableSystemTrayIntegration"].asBool(enableSystemTrayIntegration);
        
        return validate();
    } catch (...) {
        return false;
    }
}

bool Settings::loadFromFile(const std::string& filePath) {
    auto result = JsonHelper::parseFile(filePath);
    if (result.hasError()) {
        return false;
    }
    
    return fromJson(result.value().toString());
}

bool Settings::saveToFile(const std::string& filePath) const {
    auto result = JsonValue::parse(toJson());
    if (result.hasError()) {
        return false;
    }
    
    return JsonHelper::writeFile(filePath, result.value(), true);
}

bool Settings::validate() {
    bool isValid = true;
    
    // Validate refresh interval
    if (refreshIntervalMs < MIN_REFRESH_INTERVAL_MS || refreshIntervalMs > MAX_REFRESH_INTERVAL_MS) {
        refreshIntervalMs = DEFAULT_REFRESH_INTERVAL_MS;
        isValid = false;
    }
    
    // Validate history length
    if (historyLength == 0 || historyLength > MAX_RING_BUFFER_SIZE) {
        historyLength = DEFAULT_HISTORY_LENGTH;
        isValid = false;
    }
    
    // Validate max process count
    if (maxProcessCount == 0 || maxProcessCount > 10000) {
        maxProcessCount = DEFAULT_MAX_PROCESSES;
        isValid = false;
    }
    
    // Validate theme
    if (theme != "light" && theme != "dark") {
        theme = "dark";
        isValid = false;
    }
    
    // Validate smoothing alpha
    if (smoothingAlpha < 0.0f || smoothingAlpha > 1.0f) {
        smoothingAlpha = 0.33f;
        isValid = false;
    }
    
    // Validate thresholds
    if (memoryThresholdWarning < 0.0f || memoryThresholdWarning > 100.0f) {
        memoryThresholdWarning = 80.0f;
        isValid = false;
    }
    if (cpuThresholdWarning < 0.0f || cpuThresholdWarning > 100.0f) {
        cpuThresholdWarning = 90.0f;
        isValid = false;
    }
    if (diskThresholdWarning < 0.0f || diskThresholdWarning > 100.0f) {
        diskThresholdWarning = 95.0f;
        isValid = false;
    }
    if (networkThresholdWarning < 0.0f || networkThresholdWarning > 100.0f) {
        networkThresholdWarning = 80.0f;
        isValid = false;
    }
    
    // Validate UI refresh rate
    if (uiRefreshRate < 1 || uiRefreshRate > 120) {
        uiRefreshRate = 60;
        isValid = false;
    }
    
    // Validate timeouts
    if (processTerminationTimeout < 1000 || processTerminationTimeout > 60000) {
        processTerminationTimeout = 5000;
        isValid = false;
    }
    
    if (autoSaveInterval < 10000 || autoSaveInterval > 300000) {
        autoSaveInterval = 30000;
        isValid = false;
    }
    
    return isValid;
}

void Settings::applyDefaults() {
    resetToDefaults();
}

void Settings::resetToDefaults() {
    // Core monitoring settings
    refreshIntervalMs = DEFAULT_REFRESH_INTERVAL_MS;
    historyLength = DEFAULT_HISTORY_LENGTH;
    maxProcessCount = DEFAULT_MAX_PROCESSES;
    lowResourceMode = false;
    
    // UI and display settings
    theme = "dark";
    enableGraphs = true;
    sortColumn = ProcessSortColumn::CPU;
    sortAscending = false;
    showProtectedProcesses = true;
    uiRefreshRate = 60;
    
    // Logging and persistence
    logEnabled = true;
    logPath = DEFAULT_LOG_DIR;
    maxLogFileSize = MAX_LOG_FILE_SIZE;
    logRotationCount = 5;
    autoSaveInterval = 30000;
    enableDebugLogging = false;
    
    // Performance and resource management
    enableSmoothingEMA = false;
    smoothingAlpha = 0.33f;
    memoryThresholdWarning = 80.0f;
    cpuThresholdWarning = 90.0f;
    diskThresholdWarning = 95.0f;
    networkThresholdWarning = 80.0f;
    
    // Process management settings
    confirmProcessTermination = true;
    enableProcessFiltering = true;
    processTerminationTimeout = 5000;
    enableAutoResourceManagement = false;
    
    // Advanced settings
    enablePerformanceProfiling = false;
    cpuCoreCount = 0; // Auto-detect
    enableKeyboardShortcuts = true;
    windowTitle = APPLICATION_NAME;
    enableSystemTrayIntegration = false;
}

std::string Settings::getLogFilePath() const {
    return expandEnvironmentPath(logPath) + "\\" + METRICS_LOG_FILENAME;
}

std::string Settings::getSettingsFilePath() const {
    return expandEnvironmentPath(DEFAULT_CONFIG_DIR) + "\\" + SETTINGS_FILENAME;
}

bool Settings::isLowResourceMode() const {
    return lowResourceMode;
}

void Settings::setLowResourceMode(bool enabled) {
    lowResourceMode = enabled;
    if (enabled) {
        // Adjust settings for low resource mode
        refreshIntervalMs = std::max(refreshIntervalMs, 2000u);
        maxProcessCount = std::min(maxProcessCount, 50u);
        enableGraphs = false;
        enableSmoothingEMA = false;
        historyLength = std::min(historyLength, 30u);
    }
}

// DataUtils Implementation
namespace DataUtils {

std::string formatTimestamp(const std::chrono::system_clock::time_point& tp) {
    auto time_t = std::chrono::system_clock::to_time_t(tp);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(tp.time_since_epoch()) % 1000;
    
    std::ostringstream oss;
    oss << std::put_time(std::gmtime(&time_t), "%Y-%m-%dT%H:%M:%S");
    oss << '.' << std::setfill('0') << std::setw(3) << ms.count() << 'Z';
    return oss.str();
}

std::chrono::system_clock::time_point parseTimestamp(const std::string& str) {
    // Simple ISO 8601 parsing - this could be enhanced
    std::tm tm = {};
    std::istringstream ss(str);
    ss >> std::get_time(&tm, "%Y-%m-%dT%H:%M:%S");
    
    auto tp = std::chrono::system_clock::from_time_t(std::mktime(&tm));
    
    // Parse milliseconds if present
    auto dotPos = str.find('.');
    if (dotPos != std::string::npos) {
        auto msStr = str.substr(dotPos + 1, 3);
        if (!msStr.empty() && msStr != "Z") {
            int ms = std::stoi(msStr);
            tp += std::chrono::milliseconds(ms);
        }
    }
    
    return tp;
}

std::string formatBytes(uint64_t bytes) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double size = static_cast<double>(bytes);
    int unitIndex = 0;
    
    while (size >= 1024.0 && unitIndex < 4) {
        size /= 1024.0;
        ++unitIndex;
    }
    
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(1) << size << " " << units[unitIndex];
    return oss.str();
}

std::string formatBytesPerSecond(uint64_t bps) {
    return formatBytes(bps) + "/s";
}

std::string formatPercent(float percent, int precision) {
    std::ostringstream oss;
    oss << std::fixed << std::setprecision(precision) << percent << "%";
    return oss.str();
}

std::string formatDuration(uint64_t milliseconds) {
    uint64_t hours = milliseconds / (1000 * 60 * 60);
    uint64_t minutes = (milliseconds % (1000 * 60 * 60)) / (1000 * 60);
    uint64_t seconds = (milliseconds % (1000 * 60)) / 1000;
    
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << hours << ":"
        << std::setw(2) << minutes << ":"
        << std::setw(2) << seconds;
    return oss.str();
}

std::string sanitizeProcessName(const std::string& name) {
    std::string result = name;
    
    // Remove file extension if present
    auto dotPos = result.find_last_of('.');
    if (dotPos != std::string::npos) {
        result = result.substr(0, dotPos);
    }
    
    // Limit length
    if (result.length() > MAX_PROCESS_NAME_LENGTH - 1) {
        result = result.substr(0, MAX_PROCESS_NAME_LENGTH - 4) + "...";
    }
    
    return result;
}

std::string getProcessNameFromPath(const std::string& path) {
    auto slashPos = path.find_last_of("\\/");
    if (slashPos != std::string::npos) {
        return path.substr(slashPos + 1);
    }
    return path;
}

bool isValidRefreshInterval(uint32_t intervalMs) {
    return intervalMs >= MIN_REFRESH_INTERVAL_MS && intervalMs <= MAX_REFRESH_INTERVAL_MS;
}

bool isValidThreshold(float threshold) {
    return threshold >= 0.0f && threshold <= 100.0f;
}

bool isValidPath(const std::string& path) {
    return !path.empty() && path.length() < MAX_PATH_LENGTH;
}

uint64_t getCurrentTimestamp() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

void* alignedAlloc(size_t size, size_t alignment) {
#ifdef _WIN32
    return _aligned_malloc(size, alignment);
#else
    void* ptr;
    return posix_memalign(&ptr, alignment, size) == 0 ? ptr : nullptr;
#endif
}

void alignedFree(void* ptr) {
#ifdef _WIN32
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

} // namespace DataUtils

} // namespace SysMon