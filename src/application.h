#pragma once

#include "common.h"
#include "core/metrics.h"
#include "core/proc_enum.h"
#include "utils/logger.h"
#include "ui/dashboard.h"
#include <mutex>
#include <shared_mutex>

namespace SysMon {

/**
 * @brief Main application class that coordinates all system monitoring components
 */
class Application {
private:
    // Core components
    std::unique_ptr<Settings> settings_;
    std::unique_ptr<ProcessEnumerator> processEnumerator_;
    std::unique_ptr<Dashboard> dashboard_;
    
    // Threading and synchronization
    std::thread metricsThread_;
    std::thread uiThread_;
    std::atomic<bool> shouldStop_;
    std::atomic<bool> isRunning_;
    
    // Metrics and performance
    RingBuffer<MetricSample, DEFAULT_HISTORY_LENGTH> metricsHistory_;
    std::vector<ProcessRow> currentProcesses_;
    mutable std::shared_mutex processListMutex_;
    SystemMetrics latestSystemMetrics_;
    mutable std::mutex metricsMutex_;
    
    // Application state
    std::chrono::steady_clock::time_point startTime_;
    std::atomic<uint64_t> totalSamples_;
    std::atomic<uint64_t> totalErrors_;
    
    // Low resource mode tracking
    bool lowResourceModeActive_;
    std::chrono::steady_clock::time_point lastResourceCheck_;
    static Application* instance_;
    bool useGuiMode_ = false; // new: selected by --gui

public:
    Application();
    ~Application();
    
    // Main application lifecycle
    ErrorCode initialize(int argc, char* argv[]);
    ErrorCode run();
    void shutdown();
    
    // Command line argument processing
    struct CommandLineArgs {
        std::string configFile;
        LogLevel logLevel = LogLevel::Info;
        uint32_t refreshInterval = DEFAULT_REFRESH_INTERVAL_MS;
        bool enableConsoleLog = true;
        bool enableFileLog = true;
        bool enableLowResourceMode = false;
        bool useGui = false; // new flag
        bool showHelp = false;
        bool showVersion = false;
        std::string logDirectory;
    };
    
    CommandLineArgs parseCommandLine(int argc, char* argv[]);
    void printUsage(const std::string& programName);
    void printVersion();
    
    // Configuration management
    bool loadConfiguration();
    bool saveConfiguration();
    void applySettings();
    
    // Metrics and monitoring
    bool collectSystemMetrics();
    bool updateProcessList();
    void processMetricsSample(const MetricSample& sample);
    
    // Resource management
    void checkResourceUsage();
    void enableLowResourceMode(bool enable);
    bool isLowResourceModeActive() const { return lowResourceModeActive_; }
    
    // Statistics and diagnostics
    struct ApplicationStatistics {
        std::chrono::steady_clock::time_point startTime;
        std::chrono::milliseconds uptime;
        uint64_t totalSamples;
        uint64_t totalErrors;
        uint64_t memoryUsage;
        double cpuUsage;
        size_t processCount;
        size_t metricsHistorySize;
        bool lowResourceMode;
    };
    
    ApplicationStatistics getStatistics() const;
    void logStatistics();
    
    // Error handling
    void handleError(ErrorCode error, const std::string& context);
    void handleCriticalError(const std::string& message);
    
    // Getters for UI and other components
    const Settings& getSettings() const { return *settings_; }
    Settings& getSettings() { return *settings_; }
    
    std::vector<ProcessRow> getCurrentProcesses() const;
    std::vector<MetricSample> getMetricsHistory() const;
    MetricSample getLatestMetrics() const;
    
    // Event handling
    void onSettingsChanged();
    void onSystemShutdown();
    void onLowMemoryWarning();

private:
    // Threading functions
    void metricsCollectionThread();
    void uiUpdateThread();
    
    // Initialization helpers
    bool initializeLogging(const CommandLineArgs& args);
    bool initializeComponents();
    bool validateSystemRequirements();
    
    // Metrics collection helpers
    MetricSample collectCurrentMetrics();
    bool collectSystemCpuMetrics(MetricSample& sample);
    bool collectSystemMemoryMetrics(MetricSample& sample);
    bool collectSystemDiskMetrics(MetricSample& sample);
    bool collectSystemNetworkMetrics(MetricSample& sample);
    
    // Process monitoring helpers
    bool refreshProcessList();
    void updateProcessMetrics();
    void cleanupStaleProcesses();
    
    // Performance optimization
    void optimizeForLowResources();
    void restoreNormalOperations();
    
    // Signal handling
    void setupSignalHandlers();
    static void signalHandler(int signal);
    static Application* instance_;
};

/**
 * @brief Global application instance access
 */
Application& getApplication();

/**
 * @brief Performance metrics collector for system resources
 */
class MetricsCollector {
private:
    HANDLE systemHandle_;
    std::vector<HANDLE> cpuCounters_;
    std::vector<HANDLE> diskCounters_;
    std::vector<HANDLE> networkCounters_;
    
    // Previous sample values for delta calculation
    MetricSample previousSample_;
    std::chrono::steady_clock::time_point previousSampleTime_;
    
public:
    MetricsCollector();
    ~MetricsCollector();
    
    bool initialize();
    void cleanup();
    
    Result<MetricSample> collectMetrics();
    
private:
    bool initializePerformanceCounters();
    bool collectCpuMetrics(MetricSample& sample);
    bool collectMemoryMetrics(MetricSample& sample);
    bool collectDiskMetrics(MetricSample& sample);
    bool collectNetworkMetrics(MetricSample& sample);
    
    // Performance counter helpers
    bool getSystemCpuTimes(uint64_t& idleTime, uint64_t& kernelTime, uint64_t& userTime);
    bool getSystemMemoryInfo(uint64_t& totalMemory, uint64_t& availableMemory);
    bool getDiskIoCounters(uint64_t& readBytes, uint64_t& writeBytes);
    bool getNetworkIoCounters(uint64_t& bytesSent, uint64_t& bytesReceived);
    
    // Delta calculation
    template<typename T>
    T calculateDelta(T current, T previous, bool& overflow) {
        if (current >= previous) {
            overflow = false;
            return current - previous;
        } else {
            // Handle counter overflow
            overflow = true;
            return (std::numeric_limits<T>::max() - previous) + current + 1;
        }
    }
};

} // namespace SysMon