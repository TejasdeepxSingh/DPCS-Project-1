#include "utils/logger.h"
#include <iomanip>
#include <sstream>
#include <filesystem>
#include <iostream>

#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

namespace SysMon {

// Static member initialization
std::atomic<uint64_t> MemoryTracker::totalAllocated_{0};
std::atomic<uint64_t> MemoryTracker::totalDeallocated_{0};
std::atomic<uint64_t> MemoryTracker::peakUsage_{0};
std::atomic<uint64_t> MemoryTracker::currentUsage_{0};

Logger::Logger()
    : shouldStop_(false)
    , currentLogLevel_(LogLevel::Info)
    , logDirectory_(expandEnvironmentPath(DEFAULT_LOG_DIR))
    , logFileName_("application.log")
    , errorFileName_("errors.log")
    , metricsFileName_("metrics.csv")
    , maxLogFileSize_(MAX_LOG_FILE_SIZE)
    , maxRotationCount_(5)
    , currentLogSize_(0)
    , enableConsoleOutput_(true)
    , enableFileOutput_(true)
    , totalEntries_(0)
    , droppedEntries_(0)
    , rotationCount_(0)
    , lastRotationTime_(std::chrono::system_clock::now()) {
    
    // Initialize log files
    if (enableFileOutput_) {
        if (!initializeLogFiles()) {
            enableFileOutput_ = false;
            std::cerr << "Warning: Failed to initialize log files, falling back to console only\n";
        }
    }
    
    // Start worker thread
    logWorkerThread_ = std::thread(&Logger::workerThread, this);
}

Logger::~Logger() {
    // Stop worker thread
    shouldStop_ = true;
    logQueue_.shutdown();
    
    if (logWorkerThread_.joinable()) {
        logWorkerThread_.join();
    }
    
    // Close files
    if (logFile_ && logFile_->is_open()) {
        logFile_->close();
    }
    if (errorFile_ && errorFile_->is_open()) {
        errorFile_->close();
    }
    if (metricsFile_ && metricsFile_->is_open()) {
        metricsFile_->close();
    }
}

void Logger::log(LogLevel level, const std::string& message, const std::string& file, int line) {
    if (level < currentLogLevel_.load()) {
        return;
    }
    
    totalEntries_++;
    
    LogEntry entry(level, message, file, line);
    
    // Try to add to queue, drop if queue is full
    if (!logQueue_.push(entry)) {
        droppedEntries_++;
    }
}

void Logger::logMetric(const MetricSample& sample) {
    if (!enableFileOutput_ || !metricsFile_) {
        return;
    }
    
    // Write CSV data directly to metrics file
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    static bool headerWritten = false;
    if (!headerWritten) {
        *metricsFile_ << MetricSample::csvHeader() << "\n";
        headerWritten = true;
    }
    
    *metricsFile_ << sample.toCsv() << "\n";
    metricsFile_->flush();
}

void Logger::logProcessAction(const std::string& action, uint32_t pid, const std::string& details) {
    std::ostringstream oss;
    oss << "Process Action: " << action << " PID=" << pid;
    if (!details.empty()) {
        oss << " Details: " << details;
    }
    log(LogLevel::Info, oss.str());
}

void Logger::setLogLevel(LogLevel level) {
    currentLogLevel_ = level;
}

void Logger::setLogDirectory(const std::string& directory) {
    logDirectory_ = directory;
    ensureDirectoryExists(logDirectory_);
}

void logMessage(LogLevel level, const std::string& message, const char* file, int line) {
    Logger::getInstance().log(level, message, file, line);
}

void Logger::setMaxFileSize(uint64_t maxSize) {
    maxLogFileSize_ = maxSize;
}

void Logger::setMaxRotationCount(uint32_t count) {
    maxRotationCount_ = count;
}

void Logger::enableConsoleOutput(bool enable) {
    enableConsoleOutput_ = enable;
}

void Logger::enableFileOutput(bool enable) {
    enableFileOutput_ = enable;
    if (enable && !isInitialized()) {
        initializeLogFiles();
    }
}

bool Logger::initializeLogFiles() {
    try {
        ensureDirectoryExists(logDirectory_);
        
        // Open main log file
        std::string logPath = logDirectory_ + "\\" + logFileName_;
        logFile_ = std::make_unique<std::ofstream>(logPath, std::ios::app);
        
        // Open error log file
        std::string errorPath = logDirectory_ + "\\" + errorFileName_;
        errorFile_ = std::make_unique<std::ofstream>(errorPath, std::ios::app);
        
        // Open metrics CSV file
        std::string metricsPath = logDirectory_ + "\\" + metricsFileName_;
        metricsFile_ = std::make_unique<std::ofstream>(metricsPath, std::ios::app);
        
        if (logFile_->is_open() && errorFile_->is_open() && metricsFile_->is_open()) {
            // Get current file size
            logFile_->seekp(0, std::ios::end);
            currentLogSize_ = static_cast<uint64_t>(logFile_->tellp());
            
            // Write startup message
            log(LogLevel::Info, "Logger initialized successfully");
            return true;
        }
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize log files: " << e.what() << std::endl;
    }
    
    return false;
}

void Logger::rotateLogFiles() {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    if (logFile_ && logFile_->is_open()) {
        logFile_->close();
    }
    
    // Rotate main log file
    std::string basePath = logDirectory_ + "\\" + logFileName_;
    rotateFile(basePath);
    
    // Reopen log file
    logFile_ = std::make_unique<std::ofstream>(basePath, std::ios::app);
    currentLogSize_ = 0;
    rotationCount_++;
    lastRotationTime_ = std::chrono::system_clock::now();
    
    log(LogLevel::Info, "Log file rotated");
}

void Logger::flush() {
    std::lock_guard<std::mutex> lock(fileMutex_);
    
    if (logFile_) logFile_->flush();
    if (errorFile_) errorFile_->flush();
    if (metricsFile_) metricsFile_->flush();
}

Logger::LogStatistics Logger::getStatistics() const {
    LogStatistics stats;
    stats.totalLogEntries = totalEntries_.load();
    stats.droppedEntries = droppedEntries_.load();
    stats.currentFileSize = currentLogSize_.load();
    stats.rotationCount = rotationCount_.load();
    stats.lastRotation = lastRotationTime_;
    stats.currentLevel = currentLogLevel_.load();
    return stats;
}

bool Logger::isInitialized() const {
    return logFile_ && logFile_->is_open();
}

std::string Logger::logLevelToString(LogLevel level) {
    switch (level) {
        case LogLevel::Debug: return "DEBUG";
        case LogLevel::Info: return "INFO";
        case LogLevel::Warning: return "WARNING";
        case LogLevel::Error: return "ERROR";
        case LogLevel::Critical: return "CRITICAL";
        default: return "UNKNOWN";
    }
}

LogLevel Logger::stringToLogLevel(const std::string& levelStr) {
    std::string upper = levelStr;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    
    if (upper == "DEBUG") return LogLevel::Debug;
    if (upper == "INFO") return LogLevel::Info;
    if (upper == "WARNING" || upper == "WARN") return LogLevel::Warning;
    if (upper == "ERROR") return LogLevel::Error;
    if (upper == "CRITICAL" || upper == "CRIT") return LogLevel::Critical;
    
    return LogLevel::Info; // Default
}

std::string Logger::formatLogEntry(const LogEntry& entry) {
    std::ostringstream oss;
    
    // Timestamp
    auto time_t = std::chrono::system_clock::to_time_t(entry.timestamp);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(entry.timestamp.time_since_epoch()) % 1000;
    
    oss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
    oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
    
    // Level
    oss << " [" << std::setw(8) << std::left << logLevelToString(entry.level) << "]";
    
    // Thread ID
    oss << " [" << entry.threadId << "]";
    
    // Message
    oss << " " << entry.message;
    
    // File and line (for debug builds)
    if (!entry.file.empty() && entry.line > 0) {
        std::filesystem::path filepath(entry.file);
        oss << " (" << filepath.filename().string() << ":" << entry.line << ")";
    }
    
    return oss.str();
}

void Logger::workerThread() {
    LogEntry entry(LogLevel::Debug, "");
    
    while (!shouldStop_.load()) {
        if (logQueue_.pop(entry, std::chrono::milliseconds(100))) {
            writeLogEntry(entry);
        }
    }
    
    // Process remaining entries
    while (logQueue_.pop(entry, std::chrono::milliseconds(10))) {
        writeLogEntry(entry);
    }
}

void Logger::writeLogEntry(const LogEntry& entry) {
    std::string formattedEntry = formatLogEntry(entry);
    
    // Console output
    if (enableConsoleOutput_) {
        writeToConsole(entry);
    }
    
    // File output
    if (enableFileOutput_) {
        std::lock_guard<std::mutex> lock(fileMutex_);
        
        if (entry.level >= LogLevel::Error && errorFile_) {
            writeToFile(*errorFile_, formattedEntry);
        }
        
        if (logFile_) {
            writeToFile(*logFile_, formattedEntry);
            currentLogSize_ += formattedEntry.length() + 1; // +1 for newline
            
            if (shouldRotateLog()) {
                // Unlock and rotate (will reacquire lock)
                lock.~lock_guard();
                rotateLogFiles();
            }
        }
    }
}

void Logger::writeToFile(std::ofstream& file, const std::string& content) {
    if (file.is_open()) {
        file << content << "\n";
        file.flush();
    }
}

void Logger::rotateFile(const std::string& basePath) {
    try {
        // Move existing rotated files
        for (int i = maxRotationCount_ - 1; i > 0; --i) {
            std::string oldFile = generateLogFileName(basePath, i);
            std::string newFile = generateLogFileName(basePath, i + 1);
            
            if (std::filesystem::exists(oldFile)) {
                std::filesystem::rename(oldFile, newFile);
            }
        }
        
        // Move current file to .1
        if (std::filesystem::exists(basePath)) {
            std::string rotatedFile = generateLogFileName(basePath, 1);
            std::filesystem::rename(basePath, rotatedFile);
        }
        
        cleanupOldLogFiles();
    } catch (const std::exception& e) {
        std::cerr << "Failed to rotate log file: " << e.what() << std::endl;
    }
}

bool Logger::shouldRotateLog() const {
    return currentLogSize_.load() >= maxLogFileSize_;
}

std::string Logger::generateLogFileName(const std::string& base, int rotation) const {
    if (rotation == 0) {
        return base;
    }
    return base + "." + std::to_string(rotation);
}

void Logger::cleanupOldLogFiles() {
    try {
        std::string basePath = logDirectory_ + "\\" + logFileName_;
        
    const int maxCount = static_cast<int>(maxRotationCount_);
    for (int i = maxCount + 1; i <= maxCount + 10; ++i) {
            std::string oldFile = generateLogFileName(basePath, i);
            if (std::filesystem::exists(oldFile)) {
                std::filesystem::remove(oldFile);
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Failed to cleanup old log files: " << e.what() << std::endl;
    }
}

void Logger::ensureDirectoryExists(const std::string& path) {
    try {
        if (!std::filesystem::exists(path)) {
            std::filesystem::create_directories(path);
        }
    } catch (const std::exception& e) {
        std::cerr << "Failed to create directory " << path << ": " << e.what() << std::endl;
    }
}

void Logger::writeToConsole(const LogEntry& entry) {
    setConsoleColor(entry.level);
    std::cout << formatLogEntry(entry) << std::endl;
    resetConsoleColor();
}

void Logger::setConsoleColor(LogLevel level) {
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    
    switch (level) {
        case LogLevel::Debug:
            SetConsoleTextAttribute(hConsole, FOREGROUND_INTENSITY);
            break;
        case LogLevel::Info:
            SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
            break;
        case LogLevel::Warning:
            SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
            break;
        case LogLevel::Error:
            SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_INTENSITY);
            break;
        case LogLevel::Critical:
            SetConsoleTextAttribute(hConsole, FOREGROUND_RED | BACKGROUND_RED | FOREGROUND_INTENSITY);
            break;
    }
#endif
}

void Logger::resetConsoleColor() {
#ifdef _WIN32
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
#endif
}

// ScopedTimer Implementation
ScopedTimer::ScopedTimer(const std::string& operation, LogLevel level)
    : operation_(operation), startTime_(std::chrono::high_resolution_clock::now()), logLevel_(level) {
}

ScopedTimer::~ScopedTimer() {
    finish();
}

void ScopedTimer::finish(const std::string& additionalInfo) {
    auto duration = elapsed();
    
    std::ostringstream oss;
    oss << "Timer [" << operation_ << "]: " << duration.count() << "ms";
    if (!additionalInfo.empty()) {
        oss << " - " << additionalInfo;
    }
    
    Logger::getInstance().log(logLevel_, oss.str());
}

std::chrono::milliseconds ScopedTimer::elapsed() const {
    auto endTime = std::chrono::high_resolution_clock::now();
    return std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime_);
}

// MemoryTracker Implementation
void MemoryTracker::recordAllocation(size_t size) {
    totalAllocated_ += size;
    uint64_t current = currentUsage_ += size;
    
    uint64_t peak = peakUsage_.load();
    while (current > peak && !peakUsage_.compare_exchange_weak(peak, current)) {
        // Retry if another thread updated peak
    }
}

void MemoryTracker::recordDeallocation(size_t size) {
    totalDeallocated_ += size;
    currentUsage_ -= size;
}

uint64_t MemoryTracker::getCurrentUsage() {
    return currentUsage_.load();
}

uint64_t MemoryTracker::getPeakUsage() {
    return peakUsage_.load();
}

void MemoryTracker::logCurrentStatus() {
    std::ostringstream oss;
    oss << "Memory Status - Current: " << (getCurrentUsage() / 1024) << " KB, "
        << "Peak: " << (getPeakUsage() / 1024) << " KB, "
        << "Total Allocated: " << (totalAllocated_.load() / 1024) << " KB";
    
    Logger::getInstance().log(LogLevel::Debug, oss.str());
}

void MemoryTracker::reset() {
    totalAllocated_ = 0;
    totalDeallocated_ = 0;
    peakUsage_ = 0;
    currentUsage_ = 0;
}

} // namespace SysMon