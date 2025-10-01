#pragma once

#include "common.h"
#include <fstream>
#include <memory>

namespace SysMon {

/**
 * @brief Thread-safe logging system with file rotation and performance optimization
 * 
 * Implements asynchronous logging to minimize impact on monitoring performance.
 * Supports multiple log levels, file rotation, and CSV metric logging.
 */
class Logger : public Singleton<Logger> {
public:
    struct LogEntry {
        std::chrono::system_clock::time_point timestamp;
        LogLevel level;
        std::string message;
        std::string file;
        int line;
        std::thread::id threadId;
        
        LogEntry(LogLevel lvl, std::string msg, std::string f = "", int l = 0)
            : timestamp(std::chrono::system_clock::now())
            , level(lvl)
            , message(std::move(msg))
            , file(std::move(f))
            , line(l)
            , threadId(std::this_thread::get_id()) {}
    };

private:
    std::unique_ptr<std::ofstream> logFile_;
    std::unique_ptr<std::ofstream> errorFile_;
    std::unique_ptr<std::ofstream> metricsFile_;
    
    MetricsQueue<LogEntry> logQueue_;
    std::thread logWorkerThread_;
    std::atomic<bool> shouldStop_;
    std::atomic<LogLevel> currentLogLevel_;
    
    std::string logDirectory_;
    std::string logFileName_;
    std::string errorFileName_;
    std::string metricsFileName_;
    
    uint64_t maxLogFileSize_;
    uint32_t maxRotationCount_;
    std::atomic<uint64_t> currentLogSize_;
    
    mutable std::mutex fileMutex_;
    bool enableConsoleOutput_;
    bool enableFileOutput_;

public:
    Logger();
    ~Logger();
    
    // Main logging interface
    void log(LogLevel level, const std::string& message, const std::string& file = "", int line = 0);
    void logMetric(const MetricSample& sample);
    void logProcessAction(const std::string& action, uint32_t pid, const std::string& details = "");
    
    // Configuration
    void setLogLevel(LogLevel level);
    void setLogDirectory(const std::string& directory);
    void setMaxFileSize(uint64_t maxSize);
    void setMaxRotationCount(uint32_t count);
    void enableConsoleOutput(bool enable);
    void enableFileOutput(bool enable);
    
    // File management
    bool initializeLogFiles();
    void rotateLogFiles();
    void flush();
    
    // Status and statistics
    struct LogStatistics {
        uint64_t totalLogEntries;
        uint64_t droppedEntries;
        uint64_t currentFileSize;
        uint32_t rotationCount;
        std::chrono::system_clock::time_point lastRotation;
        LogLevel currentLevel;
    };
    
    LogStatistics getStatistics() const;
    bool isInitialized() const;
    
    // Utility methods
    static std::string logLevelToString(LogLevel level);
    static LogLevel stringToLogLevel(const std::string& levelStr);
    static std::string formatLogEntry(const LogEntry& entry);

private:
    void workerThread();
    void writeLogEntry(const LogEntry& entry);
    void writeToFile(std::ofstream& file, const std::string& content);
    void rotateFile(const std::string& basePath);
    bool shouldRotateLog() const;
    std::string generateLogFileName(const std::string& base, int rotation = 0) const;
    void cleanupOldLogFiles();
    void ensureDirectoryExists(const std::string& path);

    // Console output with colors (Windows-specific)
    void writeToConsole(const LogEntry& entry);
    void setConsoleColor(LogLevel level);
    void resetConsoleColor();
    
    // Performance tracking
    mutable std::atomic<uint64_t> totalEntries_;
    mutable std::atomic<uint64_t> droppedEntries_;
    mutable std::atomic<uint32_t> rotationCount_;
    std::chrono::system_clock::time_point lastRotationTime_;
};

/**
 * @brief Scoped performance logger for timing operations
 */
class ScopedTimer {
private:
    std::string operation_;
    std::chrono::high_resolution_clock::time_point startTime_;
    LogLevel logLevel_;
    
public:
    explicit ScopedTimer(const std::string& operation, LogLevel level = LogLevel::Debug);
    ~ScopedTimer();
    
    void finish(const std::string& additionalInfo = "");
    std::chrono::milliseconds elapsed() const;
};

/**
 * @brief Memory usage tracker for debugging memory leaks
 */
class MemoryTracker {
private:
    static std::atomic<uint64_t> totalAllocated_;
    static std::atomic<uint64_t> totalDeallocated_;
    static std::atomic<uint64_t> peakUsage_;
    static std::atomic<uint64_t> currentUsage_;
    
public:
    static void recordAllocation(size_t size);
    static void recordDeallocation(size_t size);
    static uint64_t getCurrentUsage();
    static uint64_t getPeakUsage();
    static void logCurrentStatus();
    static void reset();
};

// Convenience macros for logging with file/line information
#define LOG_DEBUG(msg)    Logger::getInstance().log(LogLevel::Debug, msg, __FILE__, __LINE__)
#define LOG_INFO(msg)     Logger::getInstance().log(LogLevel::Info, msg, __FILE__, __LINE__)
#define LOG_WARNING(msg)  Logger::getInstance().log(LogLevel::Warning, msg, __FILE__, __LINE__)
#define LOG_ERROR(msg)    Logger::getInstance().log(LogLevel::Error, msg, __FILE__, __LINE__)
#define LOG_CRITICAL(msg) Logger::getInstance().log(LogLevel::Critical, msg, __FILE__, __LINE__)

// Performance timing macros
#define SCOPED_TIMER(name) ScopedTimer _timer(name)
#define SCOPED_TIMER_LEVEL(name, level) ScopedTimer _timer(name, level)

} // namespace SysMon