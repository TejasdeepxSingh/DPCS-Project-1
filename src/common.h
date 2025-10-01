#pragma once

// Standard library includes
#include <memory>
#include <string>
#include <vector>
#include <array>
#include <unordered_map>
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>
#include <condition_variable>
#include <queue>
#include <functional>
#include <algorithm>
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstdint>
#include <cassert>
#include <optional>

// Platform-specific includes
#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>
    #include <psapi.h>
    #include <pdh.h>
    #include <pdhmsg.h>
    #include <tlhelp32.h>
    #include <winbase.h>
    #include <winuser.h>
    #include <winsvc.h>
    #include <iphlpapi.h>
    #include <ws2tcpip.h>
    #include <shellapi.h>
    #include <shlobj.h>
    #include <versionhelpers.h>
    
    // Link required libraries when building with MSVC
    #ifdef _MSC_VER
        #pragma comment(lib, "psapi.lib")
        #pragma comment(lib, "pdh.lib")
        #pragma comment(lib, "ws2_32.lib")
        #pragma comment(lib, "iphlpapi.lib")
        #pragma comment(lib, "advapi32.lib")
        #pragma comment(lib, "shell32.lib")
        #pragma comment(lib, "version.lib")
    #endif
#endif

// Application-specific includes
#include "core/metrics.h"

namespace SysMon {

class Logger;

// Version information
constexpr int VERSION_MAJOR = 1;
constexpr int VERSION_MINOR = 0;
constexpr int VERSION_PATCH = 0;
constexpr const char* VERSION_STRING = "1.0.0";
constexpr const char* APPLICATION_NAME = "System Resource Monitor";
constexpr const char* ORGANIZATION_NAME = "404-Brain not found";

// Performance constants
constexpr size_t DEFAULT_HISTORY_LENGTH = 120;
constexpr uint32_t DEFAULT_REFRESH_INTERVAL_MS = 1000;
constexpr uint32_t MIN_REFRESH_INTERVAL_MS = 100;
constexpr uint32_t MAX_REFRESH_INTERVAL_MS = 60000;
constexpr size_t DEFAULT_MAX_PROCESSES = 200;
constexpr size_t MAX_PROCESS_NAME_LENGTH = 64;
constexpr size_t MAX_PATH_LENGTH = 512;

// Memory and performance limits
constexpr uint64_t LOW_MEMORY_THRESHOLD_MB = 512;
constexpr float LOW_CPU_THRESHOLD_PERCENT = 10.0f;
constexpr size_t MAX_LOG_FILE_SIZE = 10 * 1024 * 1024; // 10MB
constexpr size_t MAX_RING_BUFFER_SIZE = 1000;

// UI Constants
constexpr int CONSOLE_MIN_WIDTH = 100;
constexpr int CONSOLE_MIN_HEIGHT = 30;
constexpr int CHART_HEIGHT = 10;
constexpr int PROCESS_TABLE_HEIGHT = 15;

// File paths and directories
constexpr const char* DEFAULT_CONFIG_DIR = "%APPDATA%\\SystemResourceMonitor";
constexpr const char* DEFAULT_LOG_DIR = "%APPDATA%\\SystemResourceMonitor\\logs";
constexpr const char* SETTINGS_FILENAME = "settings.json";
constexpr const char* METRICS_LOG_FILENAME = "metrics.csv";
constexpr const char* ERROR_LOG_FILENAME = "errors.log";
constexpr const char* ACTION_LOG_FILENAME = "actions.log";

// Error codes
enum class ErrorCode : int {
    Success = 0,
    InvalidArgument = 1,
    AccessDenied = 2,
    InsufficientMemory = 3,
    FileNotFound = 4,
    NetworkError = 5,
    SystemError = 6,
    InitializationFailed = 7,
    InvalidConfiguration = 8,
    ProcessNotFound = 9,
    PermissionDenied = 10,
    ResourceExhausted = 11,
    UnknownError = 99
};

// Logging levels
enum class LogLevel : int {
    Debug = 0,
    Info = 1,
    Warning = 2,
    Error = 3,
    Critical = 4
};

// Result type for error handling
template<typename T>
class Result {
private:
    std::optional<T> value_;
    ErrorCode error_;
    std::string errorMessage_;

public:
    Result(T&& value)
        : value_(std::move(value)), error_(ErrorCode::Success) {}

    Result(const T& value)
        : value_(value), error_(ErrorCode::Success) {}

    Result(ErrorCode error, const std::string& message = "")
        : value_(std::nullopt), error_(error), errorMessage_(message) {}

    bool isOk() const { return value_.has_value(); }
    bool hasError() const { return !isOk(); }

    const T& value() const {
        assert(value_.has_value());
        return value_.value();
    }

    T& value() {
        assert(value_.has_value());
        return value_.value();
    }

    ErrorCode error() const { return error_; }
    const std::string& errorMessage() const { return errorMessage_; }

    T&& moveValue() {
        assert(value_.has_value());
        return std::move(value_.value());
    }
};

// Logging helper forward declarations
void logMessage(LogLevel level, const std::string& message, const char* file, int line);

// Utility macros
#define SYSMON_LOG_DEBUG(msg)    SysMon::logMessage(SysMon::LogLevel::Debug, msg, __FILE__, __LINE__)
#define SYSMON_LOG_INFO(msg)     SysMon::logMessage(SysMon::LogLevel::Info, msg, __FILE__, __LINE__)
#define SYSMON_LOG_WARNING(msg)  SysMon::logMessage(SysMon::LogLevel::Warning, msg, __FILE__, __LINE__)
#define SYSMON_LOG_ERROR(msg)    SysMon::logMessage(SysMon::LogLevel::Error, msg, __FILE__, __LINE__)
#define SYSMON_LOG_CRITICAL(msg) SysMon::logMessage(SysMon::LogLevel::Critical, msg, __FILE__, __LINE__)

// Performance measurement macro
#define SYSMON_MEASURE_PERFORMANCE(name) \
    SysMon::PerformanceMeasurer _perf_measure(name)

// Thread-safe singleton base class
template<typename T>
class Singleton {
protected:
    Singleton() = default;
    virtual ~Singleton() = default;
    
public:
    static T& getInstance() {
        static T instance;
        return instance;
    }
    
    // Delete copy constructor and assignment operator
    Singleton(const Singleton&) = delete;
    Singleton& operator=(const Singleton&) = delete;
    Singleton(Singleton&&) = delete;
    Singleton& operator=(Singleton&&) = delete;
};

// Performance measurement utility
class PerformanceMeasurer {
private:
    std::string name_;
    std::chrono::high_resolution_clock::time_point startTime_;
    
public:
    explicit PerformanceMeasurer(const std::string& name) 
        : name_(name), startTime_(std::chrono::high_resolution_clock::now()) {}
    
    ~PerformanceMeasurer() {
        auto endTime = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime_);
        SYSMON_LOG_DEBUG("Performance [" + name_ + "]: " + std::to_string(duration.count()) + "μs");
    }
};

// Thread-safe ring buffer for metric history
template<typename T, size_t Size>
class RingBuffer {
private:
    std::array<T, Size> buffer_;
    size_t head_ = 0;
    size_t tail_ = 0;
    size_t count_ = 0;
    mutable std::mutex mutex_;
    
public:
    void push(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        buffer_[head_] = item;
        head_ = (head_ + 1) % Size;
        
        if (count_ < Size) {
            ++count_;
        } else {
            tail_ = (tail_ + 1) % Size;
        }
    }
    
    bool pop(T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (count_ == 0) return false;
        
        item = buffer_[tail_];
        tail_ = (tail_ + 1) % Size;
        --count_;
        return true;
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return count_;
    }
    
    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return count_ == 0;
    }
    
    bool full() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return count_ == Size;
    }
    
    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        head_ = tail_ = count_ = 0;
    }
    
    std::vector<T> getAll() const {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<T> result;
        result.reserve(count_);
        
        for (size_t i = 0; i < count_; ++i) {
            size_t index = (tail_ + i) % Size;
            result.push_back(buffer_[index]);
        }
        
        return result;
    }
};

// Thread-safe metrics queue
template<typename T>
class MetricsQueue {
private:
    std::queue<T> queue_;
    mutable std::mutex mutex_;
    std::condition_variable condition_;
    bool shutdown_ = false;
    
public:
    bool push(const T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!shutdown_) {
            queue_.push(item);
            condition_.notify_one();
            return true;
        }
        return false;
    }
    
    bool pop(T& item, std::chrono::milliseconds timeout = std::chrono::milliseconds(1000)) {
        std::unique_lock<std::mutex> lock(mutex_);
        
        bool result = condition_.wait_for(lock, timeout, [this] { 
            return !queue_.empty() || shutdown_; 
        });
        
        if (!result || queue_.empty()) {
            return false;
        }
        
        item = queue_.front();
        queue_.pop();
        return true;
    }
    
    void shutdown() {
        std::lock_guard<std::mutex> lock(mutex_);
        shutdown_ = true;
        condition_.notify_all();
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }
};

// Forward declarations for core classes
class SettingsManager;
class MetricsCollector;
class ProcessManager;
class Dashboard;
class Application;

// Global utility functions
std::string getLastErrorString(DWORD errorCode = GetLastError());
std::string getCurrentTimestampString();
std::string expandEnvironmentPath(const std::string& path);
bool createDirectoryRecursive(const std::string& path);
bool fileExists(const std::string& path);
uint64_t getFileSize(const std::string& path);
std::string getExecutablePath();
std::string getExecutableDirectory();

// Windows-specific utility functions
#ifdef _WIN32
std::string getWindowsVersion();
std::string getComputerName();
std::string getCurrentUserName();
bool isRunningAsAdministrator();
bool enableDebugPrivilege();
DWORD getParentProcessId(DWORD processId);
std::string getProcessImageName(DWORD processId);
#endif

} // namespace SysMon