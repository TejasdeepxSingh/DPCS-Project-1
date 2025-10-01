#pragma once

#include <cstdint>
#include <chrono>
#include <string>
#include <vector>
#include <array>

// Forward declarations
struct json;

namespace SysMon {

// Maximum number of CPU cores we support
constexpr size_t MAX_CPU_CORES = 32;

/**
 * @brief Represents one coherent snapshot of global system metrics
 * 
 * This structure follows the MetricSample specification from spec.tex
 * Total size: approximately 200 bytes for efficient memory usage
 */
struct MetricSample {
    // Timestamp when this sample was collected
    std::chrono::system_clock::time_point timestamp;
    
    // CPU Usage (percentages 0.0-100.0)
    float cpuTotalPercent;                          // Overall CPU usage
    std::array<float, MAX_CPU_CORES> cpuPerCorePercent; // Per-core usage
    uint8_t numCores;                               // Actual number of cores
    
    // Memory Usage (bytes)
    uint64_t memUsedBytes;                          // Currently used memory
    uint64_t memTotalBytes;                         // Total system memory
    uint64_t memAvailableBytes;                     // Available memory
    uint64_t pageFileUsedBytes;                     // Page file usage
    uint64_t pageFileTotalBytes;                    // Total page file size
    
    // Disk I/O (bytes per second)
    uint64_t diskReadBps;                           // Disk read rate
    uint64_t diskWriteBps;                          // Disk write rate
    uint64_t diskQueueLength;                       // Avg disk queue length
    
    // Network I/O (bytes per second)
    uint64_t netUpBps;                              // Network upload rate
    uint64_t netDownBps;                            // Network download rate
    uint32_t netConnectionCount;                    // Active connections
    
    // System Load Indicators
    float systemLoadPercent;                        // Overall system load
    uint32_t processCount;                          // Total running processes
    uint32_t threadCount;                           // Total thread count
    uint64_t handleCount;                           // Total handle count
    
    // Constructors
    MetricSample();
    explicit MetricSample(const std::chrono::system_clock::time_point& ts);
    
    // Serialization methods
    std::string toJson() const;
    bool fromJson(const std::string& jsonStr);
    std::string toCsv() const;
    static std::string csvHeader();
    
    // Utility methods
    float getMemoryPercent() const;
    float getPageFilePercent() const;
    bool isValid() const;
    void reset();
};

/**
 * @brief Process priority levels as defined by Windows
 */
enum class ProcessPriority : uint8_t {
    Idle = 0,
    BelowNormal = 1,
    Normal = 2,
    AboveNormal = 3,
    High = 4,
    Realtime = 5,
    Unknown = 255
};

/**
 * @brief Process status indicators
 */
enum class ProcessStatus : uint8_t {
    Running = 0,
    Sleeping = 1,
    Suspended = 2,
    NotResponding = 3,
    Protected = 4,
    Terminating = 5,
    Unknown = 255
};

/**
 * @brief Represents display-centric process attributes
 * 
 * This structure follows the ProcessRow specification from spec.tex
 * Optimized for UI display and sorting operations
 * Total size: approximately 128 bytes
 */
struct ProcessRow {
    // Process identification
    uint32_t pid;                                   // Process ID
    uint32_t parentPid;                             // Parent process ID
    char name[64];                                  // Process name (null-terminated)
    char executablePath[256];                       // Full executable path
    
    // Resource usage (percentages 0.0-100.0)
    float cpuPercent;                               // CPU usage percentage
    float memPercent;                               // Memory usage percentage
    
    // Memory details (bytes)
    uint64_t memPrivateBytes;                       // Private working set
    uint64_t memWorkingSetBytes;                    // Working set size
    uint64_t memVirtualBytes;                       // Virtual memory size
    
    // I/O Statistics (bytes per second)
    uint64_t diskReadBps;                           // Process disk read rate
    uint64_t diskWriteBps;                          // Process disk write rate
    uint64_t netSendBps;                            // Network send rate
    uint64_t netReceiveBps;                         // Network receive rate
    
    // Process attributes
    ProcessStatus status;                           // Current status
    ProcessPriority priority;                       // Process priority
    uint32_t threadCount;                           // Number of threads
    uint32_t handleCount;                           // Number of handles
    
    // Timing information
    std::chrono::system_clock::time_point startTime; // Process start time
    uint64_t cpuTimeMs;                             // Total CPU time (milliseconds)
    
    // Security and access
    bool isAccessible;                              // Can we access this process?
    bool isSystem;                                  // Is this a system process?
    bool isProtected;                               // Is this a protected process?
    
    // Constructors
    ProcessRow();
    explicit ProcessRow(uint32_t processId);
    
    // Serialization methods
    std::string toJson() const;
    bool fromJson(const std::string& jsonStr);
    std::string toCsv() const;
    static std::string csvHeader();
    
    // Utility methods
    std::string getStatusString() const;
    std::string getPriorityString() const;
    std::string getFormattedCpuTime() const;
    std::string getFormattedMemory() const;
    bool isValid() const;
    void reset();
    
    // Comparison operators for sorting
    bool operator<(const ProcessRow& other) const;
    bool operator==(const ProcessRow& other) const;
};

/**
 * @brief Sorting criteria for process list
 */
enum class ProcessSortColumn : uint8_t {
    Name = 0,
    PID = 1,
    CPU = 2,
    Memory = 3,
    PrivateMemory = 4,
    WorkingSet = 5,
    Status = 6,
    Priority = 7,
    Threads = 8,
    Handles = 9,
    StartTime = 10,
    DiskIO = 11,
    NetworkIO = 12
};

/**
 * @brief Application settings with validation and persistence
 * 
 * This structure follows the Settings specification from spec.tex
 * All settings have sensible defaults and validation
 */
struct Settings {
    // Core monitoring settings
    uint32_t refreshIntervalMs;                     // Sampling interval (1000ms default)
    uint32_t historyLength;                         // Number of samples to keep (120 default)
    uint32_t maxProcessCount;                       // Max processes to monitor (200 default)
    bool lowResourceMode;                           // Enable low resource mode
    
    // UI and display settings
    std::string theme;                              // "light" or "dark"
    bool enableGraphs;                              // Enable real-time charts
    ProcessSortColumn sortColumn;                   // Default sort column
    bool sortAscending;                             // Sort direction
    bool showProtectedProcesses;                    // Show inaccessible processes
    uint32_t uiRefreshRate;                         // UI refresh rate (Hz)
    
    // Logging and persistence
    bool logEnabled;                                // Enable metric logging
    std::string logPath;                            // Log file directory
    uint64_t maxLogFileSize;                        // Max size before rotation (bytes)
    uint32_t logRotationCount;                      // Number of rotated logs to keep
    uint32_t autoSaveInterval;                      // Auto-save interval (ms)
    bool enableDebugLogging;                        // Enable debug output
    
    // Performance and resource management
    bool enableSmoothingEMA;                        // Enable exponential moving average
    float smoothingAlpha;                           // EMA smoothing factor (0.33 default)
    float memoryThresholdWarning;                   // Memory warning threshold (%)
    float cpuThresholdWarning;                      // CPU warning threshold (%)
    float diskThresholdWarning;                     // Disk warning threshold (%)
    float networkThresholdWarning;                  // Network warning threshold (%)
    
    // Process management settings
    bool confirmProcessTermination;                 // Require confirmation for kills
    bool enableProcessFiltering;                    // Enable process name filtering
    uint32_t processTerminationTimeout;             // Timeout for graceful termination (ms)
    bool enableAutoResourceManagement;             // Auto-manage system resources
    
    // Advanced settings
    bool enablePerformanceProfiling;                // Profile our own performance
    uint32_t cpuCoreCount;                          // Override CPU core detection (0 = auto)
    bool enableKeyboardShortcuts;                   // Enable keyboard shortcuts
    std::string windowTitle;                        // Application window title
    bool enableSystemTrayIntegration;               // Minimize to system tray
    
    // Constructors
    Settings();
    
    // Serialization methods
    std::string toJson() const;
    bool fromJson(const std::string& jsonStr);
    
    // File I/O methods
    bool loadFromFile(const std::string& filePath);
    bool saveToFile(const std::string& filePath) const;
    
    // Validation and defaults
    bool validate();
    void applyDefaults();
    void resetToDefaults();
    
    // Utility methods
    std::string getLogFilePath() const;
    std::string getSettingsFilePath() const;
    bool isLowResourceMode() const;
    void setLowResourceMode(bool enabled);
};

/**
 * @brief Utility functions for data structure management
 */
namespace DataUtils {
    // JSON conversion helpers
    std::string formatTimestamp(const std::chrono::system_clock::time_point& tp);
    std::chrono::system_clock::time_point parseTimestamp(const std::string& str);
    
    // Memory formatting
    std::string formatBytes(uint64_t bytes);
    std::string formatBytesPerSecond(uint64_t bps);
    
    // Percentage formatting
    std::string formatPercent(float percent, int precision = 1);
    
    // Time formatting
    std::string formatDuration(uint64_t milliseconds);
    
    // Process name utilities
    std::string sanitizeProcessName(const std::string& name);
    std::string getProcessNameFromPath(const std::string& path);
    
    // Validation helpers
    bool isValidRefreshInterval(uint32_t intervalMs);
    bool isValidThreshold(float threshold);
    bool isValidPath(const std::string& path);
    
    // Performance helpers
    uint64_t getCurrentTimestamp();
    void* alignedAlloc(size_t size, size_t alignment);
    void alignedFree(void* ptr);
}

} // namespace SysMon