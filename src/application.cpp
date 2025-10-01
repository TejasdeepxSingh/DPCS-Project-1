#include "application.h"
#include <iostream>
#include <algorithm>
#include <signal.h>
#include "gui/gui_loop.h" // new include for GUI scaffolding

namespace SysMon {

// Static member for signal handling
Application* Application::instance_ = nullptr;

Application::Application()
    : shouldStop_(false)
    , isRunning_(false)
    , startTime_(std::chrono::steady_clock::now())
    , totalSamples_(0)
    , totalErrors_(0)
    , lowResourceModeActive_(false)
    , lastResourceCheck_(std::chrono::steady_clock::now()) {
    
    instance_ = this;
    
    // Initialize core components
    settings_ = std::make_unique<Settings>();
    processEnumerator_ = std::make_unique<ProcessEnumerator>();
    dashboard_ = std::make_unique<Dashboard>();
    latestSystemMetrics_.memoryTotalBytes = 1;
}

Application::~Application() {
    shutdown();
    instance_ = nullptr;
}

ErrorCode Application::initialize(int argc, char* argv[]) {
    LOG_INFO("Initializing System Resource Monitor v" + std::string(VERSION_STRING));
    auto args = parseCommandLine(argc, argv);
    if (args.showHelp) { printUsage(argv[0]); return ErrorCode::Success; }
    if (args.showVersion) { printVersion(); return ErrorCode::Success; }
    if (!initializeLogging(args)) { std::cerr << "Failed to initialize logging system" << std::endl; return ErrorCode::InitializationFailed; }
    useGuiMode_ = args.useGui; // record selection
    
    // Load configuration
    if (!args.configFile.empty()) {
        if (!settings_->loadFromFile(args.configFile)) {
            LOG_WARNING("Failed to load config file: " + args.configFile);
        }
    } else {
        loadConfiguration();
    }
    
    // Apply command line overrides
    if (args.refreshInterval != DEFAULT_REFRESH_INTERVAL_MS) {
        settings_->refreshIntervalMs = args.refreshInterval;
    }
    if (args.enableLowResourceMode) {
        settings_->setLowResourceMode(true);
    }
    if (!args.logDirectory.empty()) {
        settings_->logPath = args.logDirectory;
    }
    
    // Validate settings
    if (!settings_->validate()) {
        LOG_WARNING("Invalid settings detected, applying defaults");
        settings_->applyDefaults();
    }
    
    // Apply settings to subsystems
    applySettings();
    
    // Validate system requirements
    if (!validateSystemRequirements()) {
        LOG_ERROR("System requirements not met");
        return ErrorCode::SystemError;
    }
    
    // Initialize core components
    if (!initializeComponents()) {
        LOG_ERROR("Failed to initialize core components");
        return ErrorCode::InitializationFailed;
    }
    
    // Setup signal handlers
    setupSignalHandlers();
    
    LOG_INFO("Application initialized successfully");
    return ErrorCode::Success;
}

ErrorCode Application::run() {
    if (isRunning_.load()) return ErrorCode::InvalidConfiguration;
    isRunning_ = true;
    LOG_INFO("Starting System Resource Monitor");
    metricsThread_ = std::thread(&Application::metricsCollectionThread, this);
    if (useGuiMode_) {
#ifdef USE_IMGUI
        try { GuiLoop gui(*this); gui.run(); }
        catch(const std::exception& e){ LOG_CRITICAL(std::string("GUI exception: ")+e.what()); handleCriticalError("GUI exception"); return ErrorCode::UnknownError; }
#else
        LOG_WARNING("--gui requested but not built with USE_IMGUI; falling back to console dashboard");
        try { dashboard_->Run(); } catch(const std::exception& e){ LOG_CRITICAL(std::string("Dashboard exception: ")+e.what()); handleCriticalError("Dashboard exception"); return ErrorCode::UnknownError; }
#endif
    } else {
        try { dashboard_->Run(); } catch(const std::exception& e){ LOG_CRITICAL(std::string("Dashboard exception: ")+e.what()); handleCriticalError("Dashboard exception"); return ErrorCode::UnknownError; }
    }
    shouldStop_ = true;
    if (metricsThread_.joinable()) metricsThread_.join();
    LOG_INFO("Application main loop ended");
    return ErrorCode::Success;
}

void Application::shutdown() {
    if (!isRunning_.load()) {
        return;
    }
    
    LOG_INFO("Shutting down System Resource Monitor");
    
    shouldStop_ = true;
    if (dashboard_) {
        dashboard_->Stop();
    }
    
    // Wait for threads to complete
    if (metricsThread_.joinable()) {
        metricsThread_.join();
    }
    if (uiThread_.joinable()) {
        uiThread_.join();
    }
    
    // Save configuration
    saveConfiguration();
    
    // Log final statistics
    logStatistics();
    
    isRunning_ = false;
    
    LOG_INFO("Application shutdown complete");
}

Application::CommandLineArgs Application::parseCommandLine(int argc, char* argv[]) {
    CommandLineArgs args;
    auto requireValue = [&](const std::string& optionName, int& index, std::string valueHint = {}) -> std::string {
        if (!valueHint.empty()) {
            return valueHint;
        }
        if (index + 1 < argc) {
            return argv[++index];
        }
        std::cerr << "Warning: Option '" << optionName << "' requires a value" << std::endl;
        return {};
    };

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--") {
            break;
        }

        if (arg.rfind("--", 0) == 0) {
            auto eqPos = arg.find('=');
            std::string name = eqPos == std::string::npos ? arg.substr(2) : arg.substr(2, eqPos - 2);
            std::string value = eqPos == std::string::npos ? std::string{} : arg.substr(eqPos + 1);

            auto matches = [&](const std::string& option) { return name == option; };

            if (matches("config")) {
                auto raw = requireValue("--config", i, value);
                if (!raw.empty()) {
                    args.configFile = raw;
                }
            } else if (matches("refresh-interval")) {
                auto raw = requireValue("--refresh-interval", i, value);
                if (!raw.empty()) {
                    try {
                        args.refreshInterval = std::stoul(raw);
                        if (args.refreshInterval < MIN_REFRESH_INTERVAL_MS ||
                            args.refreshInterval > MAX_REFRESH_INTERVAL_MS) {
                            std::cerr << "Warning: Refresh interval out of range, using default" << std::endl;
                            args.refreshInterval = DEFAULT_REFRESH_INTERVAL_MS;
                        }
                    } catch (const std::exception&) {
                        std::cerr << "Warning: Invalid refresh interval, using default" << std::endl;
                        args.refreshInterval = DEFAULT_REFRESH_INTERVAL_MS;
                    }
                }
            } else if (matches("log-level")) {
                auto raw = requireValue("--log-level", i, value);
                if (!raw.empty()) {
                    args.logLevel = Logger::stringToLogLevel(raw);
                }
            } else if (matches("log-dir")) {
                auto raw = requireValue("--log-dir", i, value);
                if (!raw.empty()) {
                    args.logDirectory = raw;
                }
            } else if (matches("no-console-log")) {
                args.enableConsoleLog = false;
            } else if (matches("no-file-log")) {
                args.enableFileLog = false;
            } else if (matches("low-resource")) {
                args.enableLowResourceMode = true;
            } else if (matches("help")) {
                args.showHelp = true;
            } else if (matches("version")) {
                args.showVersion = true;
            } else if (matches("gui")) {
                args.useGui = true;
            } else {
                std::cerr << "Warning: Unknown option '--" << name << "'" << std::endl;
            }
            continue;
        } else if (arg.size()>=2 && arg[0]=='-') {
            for (size_t j=1;j<arg.size();++j){
                char opt = arg[j];
                switch(opt){
                    case 'g': args.useGui = true; break;
                    case 'c': {
                        auto raw = extractValue('c');
                        if (!raw.empty()) {
                            args.configFile = raw;
                        }
                        break;
                    }
                    case 'r': {
                        auto raw = extractValue('r');
                        if (!raw.empty()) {
                            try {
                                args.refreshInterval = std::stoul(raw);
                                if (args.refreshInterval < MIN_REFRESH_INTERVAL_MS ||
                                    args.refreshInterval > MAX_REFRESH_INTERVAL_MS) {
                                    std::cerr << "Warning: Refresh interval out of range, using default" << std::endl;
                                    args.refreshInterval = DEFAULT_REFRESH_INTERVAL_MS;
                                }
                            } catch (const std::exception&) {
                                std::cerr << "Warning: Invalid refresh interval, using default" << std::endl;
                                args.refreshInterval = DEFAULT_REFRESH_INTERVAL_MS;
                            }
                        }
                        break;
                    }
                    case 'l': {
                        auto raw = extractValue('l');
                        if (!raw.empty()) {
                            args.logLevel = Logger::stringToLogLevel(raw);
                        }
                        break;
                    }
                    case 'd': {
                        auto raw = extractValue('d');
                        if (!raw.empty()) {
                            args.logDirectory = raw;
                        }
                        break;
                    }
                    case 'n':
                        args.enableConsoleLog = false;
                        break;
                    case 'f':
                        args.enableFileLog = false;
                        break;
                    case 'm':
                        args.enableLowResourceMode = true;
                        break;
                    case 'h':
                        args.showHelp = true;
                        break;
                    case 'v':
                        args.showVersion = true;
                        break;
                    default:
                        std::cerr << "Warning: Unknown option '-" << option << "'" << std::endl;
                        break;
                }

                if (option == 'c' || option == 'r' || option == 'l' || option == 'd') {
                    break; // value already consumed, move to next argument
                }
            }
            continue;
        }

        std::cerr << "Warning: Ignoring unexpected argument '" << arg << "'" << std::endl;
    }
    
    return args;
}

void Application::printUsage(const std::string& programName) {
    std::cout << "Usage: " << programName << " [OPTIONS]\n\n";
    std::cout << "System Resource Monitor - Lightweight Windows performance monitoring tool\n\n";
    std::cout << "Options:\n";
    std::cout << "  -c, --config FILE         Load configuration from FILE\n";
    std::cout << "  -r, --refresh-interval MS Set refresh interval in milliseconds (100-60000)\n";
    std::cout << "  -l, --log-level LEVEL     Set log level (debug, info, warning, error, critical)\n";
    std::cout << "  -d, --log-dir DIR         Set log file directory\n";
    std::cout << "  -n, --no-console-log      Disable console logging\n";
    std::cout << "  -f, --no-file-log         Disable file logging\n";
    std::cout << "  -m, --low-resource        Enable low resource mode\n";
    std::cout << "  -h, --help                Show this help message\n";
    std::cout << "  -v, --version             Show version information\n";
    std::cout << "  -g, --gui                 Run experimental ImGui GUI (if built with USE_IMGUI)\n\n";
    std::cout << "Examples:\n";
    std::cout << "  " << programName << "                    # Run with default settings\n";
    std::cout << "  " << programName << " -r 2000           # 2 second refresh interval\n";
    std::cout << "  " << programName << " -m -l debug       # Low resource mode with debug logging\n";
    std::cout << "  " << programName << " -c config.json    # Load custom configuration\n\n";
    std::cout << "Keyboard shortcuts:\n";
    std::cout << "  Q        Quit application\n";
    std::cout << "  S        Sort processes by different columns\n";
    std::cout << "  F        Filter processes by name\n";
    std::cout << "  K        Kill selected process (with confirmation)\n";
    std::cout << "  T        Toggle light/dark theme\n";
    std::cout << "  C        Open settings\n";
    std::cout << "  Up/Down  Navigate process list\n\n";
}

void Application::printVersion() {
    std::cout << APPLICATION_NAME << " v" << VERSION_STRING << "\n";
    std::cout << "Built on " << __DATE__ << " " << __TIME__ << "\n";
    std::cout << "Platform: Windows (64-bit)\n";
    std::cout << "Team: " << ORGANIZATION_NAME << "\n\n";
    std::cout << "Features:\n";
    std::cout << "  ✓ Real-time system monitoring\n";
    std::cout << "  ✓ Process management and termination\n";
    std::cout << "  ✓ CPU, memory, disk, and network tracking\n";
    std::cout << "  ✓ Low resource mode optimization\n";
    std::cout << "  ✓ CSV/JSON logging and export\n";
    std::cout << "  ✓ Configurable refresh intervals\n";
    std::cout << "  ✓ Console-based dashboard\n";
}

bool Application::loadConfiguration() {
    std::string configPath = settings_->getSettingsFilePath();
    
    if (fileExists(configPath)) {
        if (settings_->loadFromFile(configPath)) {
            LOG_INFO("Configuration loaded from: " + configPath);
            return true;
        } else {
            LOG_WARNING("Failed to load configuration from: " + configPath);
        }
    } else {
        LOG_INFO("No existing configuration found, using defaults");
    }
    
    // Apply defaults
    settings_->resetToDefaults();
    return true;
}

bool Application::saveConfiguration() {
    std::string configPath = settings_->getSettingsFilePath();
    
    // Ensure directory exists
    std::string configDir = expandEnvironmentPath(DEFAULT_CONFIG_DIR);
    createDirectoryRecursive(configDir);
    
    if (settings_->saveToFile(configPath)) {
        LOG_INFO("Configuration saved to: " + configPath);
        return true;
    } else {
        LOG_ERROR("Failed to save configuration to: " + configPath);
        return false;
    }
}

void Application::applySettings() {
    // Apply logging settings
    Logger& logger = Logger::getInstance();
    logger.enableConsoleOutput(!settings_->enableDebugLogging);
    logger.enableFileOutput(settings_->logEnabled);
    logger.setLogDirectory(expandEnvironmentPath(settings_->logPath));
    logger.setMaxFileSize(settings_->maxLogFileSize);
    logger.setMaxRotationCount(settings_->logRotationCount);
    
    if (settings_->enableDebugLogging) {
        logger.setLogLevel(LogLevel::Debug);
    } else {
        logger.setLogLevel(LogLevel::Info);
    }
    
    // Apply low resource mode if enabled
    if (settings_->isLowResourceMode()) {
        enableLowResourceMode(true);
    }
    
    LOG_INFO("Settings applied successfully");
}

bool Application::collectSystemMetrics() {
    SCOPED_TIMER("collectSystemMetrics");
    
    try {
        MetricSample sample = collectCurrentMetrics();
        
        if (sample.isValid()) {
            processMetricsSample(sample);
            totalSamples_++;
            return true;
        } else {
            LOG_WARNING("Collected invalid metric sample");
            totalErrors_++;
            return false;
        }
    } catch (const std::exception& e) {
        LOG_ERROR("Exception in collectSystemMetrics: " + std::string(e.what()));
        totalErrors_++;
        return false;
    }
}

bool Application::updateProcessList() {
    SCOPED_TIMER("updateProcessList");
    
    try {
        auto processesResult = processEnumerator_->enumerateProcesses();
        if (processesResult.hasError()) {
            LOG_WARNING("Failed to enumerate processes: " + processesResult.errorMessage());
            totalErrors_++;
            return false;
        }
        
        const auto& processInfos = processesResult.value();
        std::vector<ProcessRow> newProcessList;
        newProcessList.reserve(processInfos.size());
        
        // Convert ProcessInfo to ProcessRow
        for (const auto& info : processInfos) {
            auto rowResult = processEnumerator_->getProcessRow(info.pid);
            if (rowResult.isOk()) {
                newProcessList.push_back(rowResult.value());
            }
        }
        
        // Update current process list
        {
            std::unique_lock<std::shared_mutex> lock(processListMutex_);
            currentProcesses_ = std::move(newProcessList);
        }
        
        return true;
    } catch (const std::exception& e) {
        LOG_ERROR("Exception in updateProcessList: " + std::string(e.what()));
        totalErrors_++;
        return false;
    }
}

void Application::processMetricsSample(const MetricSample& sample) {
    // Add to history
    metricsHistory_.push(sample);
    
    // Log to CSV if enabled
    if (settings_->logEnabled) {
        Logger::getInstance().logMetric(sample);
    }
    
    {
        std::lock_guard<std::mutex> lock(metricsMutex_);
        latestSystemMetrics_.cpuUsagePercent = sample.cpuTotalPercent;
        latestSystemMetrics_.memoryUsedBytes = sample.memUsedBytes;
        latestSystemMetrics_.memoryTotalBytes = std::max<uint64_t>(1, sample.memTotalBytes);
        latestSystemMetrics_.diskReadBytesPerSec = sample.diskReadBps;
        latestSystemMetrics_.diskWriteBytesPerSec = sample.diskWriteBps;
        latestSystemMetrics_.networkSentBytesPerSec = sample.netUpBps;
        latestSystemMetrics_.networkReceivedBytesPerSec = sample.netDownBps;
    }

    // Check for resource warnings
    if (sample.getMemoryPercent() > settings_->memoryThresholdWarning) {
        LOG_WARNING("Memory usage high: " + 
                   std::to_string(sample.getMemoryPercent()) + "%");
    }
    
    if (sample.cpuTotalPercent > settings_->cpuThresholdWarning) {
        LOG_WARNING("CPU usage high: " + 
                   std::to_string(sample.cpuTotalPercent) + "%");
    }
}

void Application::checkResourceUsage() {
    auto now = std::chrono::steady_clock::now();
    if (now - lastResourceCheck_ < std::chrono::seconds(10)) {
        return; // Check every 10 seconds
    }
    lastResourceCheck_ = now;
    
    // Check system memory
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    if (GlobalMemoryStatusEx(&memInfo)) {
        uint64_t availableMemoryMB = memInfo.ullAvailPhys / (1024 * 1024);
        
        if (availableMemoryMB < LOW_MEMORY_THRESHOLD_MB && !lowResourceModeActive_) {
            LOG_WARNING("Low memory detected, enabling low resource mode");
            enableLowResourceMode(true);
        } else if (availableMemoryMB > (LOW_MEMORY_THRESHOLD_MB * 2) && lowResourceModeActive_) {
            LOG_INFO("Memory pressure relieved, disabling low resource mode");
            enableLowResourceMode(false);
        }
    }
}

void Application::enableLowResourceMode(bool enable) {
    if (lowResourceModeActive_ == enable) {
        return;
    }
    
    lowResourceModeActive_ = enable;
    settings_->setLowResourceMode(enable);
    
    if (enable) {
        optimizeForLowResources();
        LOG_INFO("Low resource mode enabled");
    } else {
        restoreNormalOperations();
        LOG_INFO("Low resource mode disabled");
    }
}

Application::ApplicationStatistics Application::getStatistics() const {
    ApplicationStatistics stats;
    stats.startTime = startTime_;
    stats.uptime = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - startTime_);
    stats.totalSamples = totalSamples_.load();
    stats.totalErrors = totalErrors_.load();
    stats.processCount = getCurrentProcesses().size();
    stats.metricsHistorySize = metricsHistory_.size();
    stats.lowResourceMode = lowResourceModeActive_;
    
    // Get memory usage for our process
    PROCESS_MEMORY_COUNTERS_EX memInfo;
    if (GetProcessMemoryInfo(GetCurrentProcess(), 
                            reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memInfo), 
                            sizeof(memInfo))) {
        stats.memoryUsage = memInfo.WorkingSetSize;
    }
    
    return stats;
}

void Application::logStatistics() {
    auto stats = getStatistics();
    
    LOG_INFO("Application Statistics:");
    LOG_INFO("  Uptime: " + std::to_string(stats.uptime.count()) + "ms");
    LOG_INFO("  Total samples: " + std::to_string(stats.totalSamples));
    LOG_INFO("  Total errors: " + std::to_string(stats.totalErrors));
    LOG_INFO("  Memory usage: " + DataUtils::formatBytes(stats.memoryUsage));
    LOG_INFO("  Process count: " + std::to_string(stats.processCount));
    LOG_INFO("  Low resource mode: " + std::string(stats.lowResourceMode ? "Yes" : "No"));
    
    // Log process enumerator statistics
    auto procStats = processEnumerator_->getStatistics();
    LOG_DEBUG("Process Enumerator Statistics:");
    LOG_DEBUG("  Enumerations: " + std::to_string(procStats.enumerationCount));
    LOG_DEBUG("  Cache hits: " + std::to_string(procStats.cacheHits));
    LOG_DEBUG("  Cache misses: " + std::to_string(procStats.cacheMisses));
    LOG_DEBUG("  Cache hit ratio: " + std::to_string(procStats.cacheHitRatio * 100.0) + "%");
}

void Application::handleError(ErrorCode error, const std::string& context) {
    std::string errorMsg = "Error in " + context + ": " + std::to_string(static_cast<int>(error));
    LOG_ERROR(errorMsg);
    totalErrors_++;
}

void Application::handleCriticalError(const std::string& message) {
    LOG_CRITICAL("CRITICAL ERROR: " + message);
    shouldStop_ = true;
}

std::vector<ProcessRow> Application::getCurrentProcesses() const {
    std::shared_lock<std::shared_mutex> lock(processListMutex_);
    return currentProcesses_;
}

std::vector<MetricSample> Application::getMetricsHistory() const {
    return metricsHistory_.getAll();
}

MetricSample Application::getLatestMetrics() const {
    auto history = metricsHistory_.getAll();
    if (!history.empty()) {
        return history.back();
    }
    return MetricSample();
}

void Application::onSettingsChanged() {
    applySettings();
    LOG_INFO("Settings reloaded");
}

void Application::onSystemShutdown() {
    LOG_INFO("System shutdown detected");
    shutdown();
}

void Application::onLowMemoryWarning() {
    LOG_WARNING("Low memory warning received");
    enableLowResourceMode(true);
}

// Private implementation methods

void Application::metricsCollectionThread() {
    LOG_INFO("Metrics collection thread started");
    
    while (!shouldStop_.load()) {
        auto startTime = std::chrono::steady_clock::now();
        
        try {
            // Collect system metrics
            collectSystemMetrics();
            
            // Update process list
            updateProcessList();
            
            // Update dashboard with latest data
            if (dashboard_) {
                SystemMetrics metricsCopy;
                {
                    std::lock_guard<std::mutex> metricsLock(metricsMutex_);
                    metricsCopy = latestSystemMetrics_;
                }

                std::vector<ProcessRow> processesCopy;
                {
                    std::shared_lock<std::shared_mutex> lock(processListMutex_);
                    processesCopy = currentProcesses_;
                }

                dashboard_->UpdateData(metricsCopy, processesCopy);
            }
            
        } catch (const std::exception& e) {
            LOG_ERROR("Metrics collection error: " + std::string(e.what()));
            totalErrors_++;
        }
        
        // Calculate sleep time to maintain refresh interval
        auto endTime = std::chrono::steady_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
        auto sleepTime = std::chrono::milliseconds(settings_->refreshIntervalMs) - elapsed;
        
        if (sleepTime > std::chrono::milliseconds(0)) {
            std::this_thread::sleep_for(sleepTime);
        }
    }
    
    LOG_INFO("Metrics collection thread ended");
}

void Application::uiUpdateThread() {
    LOG_INFO("UI update thread started");
    
    // This will be implemented when we add the UI components
    while (!shouldStop_.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1000 / settings_->uiRefreshRate));
    }
    
    LOG_INFO("UI update thread ended");
}

bool Application::initializeLogging(const CommandLineArgs& args) {
    Logger& logger = Logger::getInstance();
    
    logger.setLogLevel(args.logLevel);
    logger.enableConsoleOutput(args.enableConsoleLog);
    logger.enableFileOutput(args.enableFileLog);
    
    if (!args.logDirectory.empty()) {
        logger.setLogDirectory(args.logDirectory);
    }
    // If file logging is disabled, treat logging init as success (console-only mode)
    if (!args.enableFileLog) {
        return true;
    }

    // Attempt to initialize file logging; if it fails, fall back to console-only
    if (!logger.initializeLogFiles()) {
        logger.enableFileOutput(false);
        LOG_WARNING("File logging initialization failed; continuing with console logging only");
        return true; // do not abort application startup
    }
    return true;
}

bool Application::initializeComponents() {
    // Initialize process enumerator
    if (!processEnumerator_) {
        LOG_ERROR("Process enumerator not initialized");
        return false;
    }
    
    // Test process enumeration
    auto testResult = processEnumerator_->enumerateProcesses();
    if (testResult.hasError()) {
        LOG_ERROR("Failed to test process enumeration: " + testResult.errorMessage());
        return false;
    }
    
    LOG_INFO("Process enumerator initialized successfully");
    return true;
}

bool Application::validateSystemRequirements() {
    // Check Windows version
    if (!IsWindows7OrGreater()) {
        LOG_ERROR("Requires Windows 7 or later");
        return false;
    }
    
    // Check available memory
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    if (GlobalMemoryStatusEx(&memInfo)) {
        uint64_t totalMemoryMB = memInfo.ullTotalPhys / (1024 * 1024);
        if (totalMemoryMB < 1024) { // Require at least 1GB RAM
            LOG_WARNING("Low system memory detected: " + std::to_string(totalMemoryMB) + "MB");
        }
    }
    
    return true;
}

MetricSample Application::collectCurrentMetrics() {
    MetricSample sample;
    
    // Collect CPU metrics
    collectSystemCpuMetrics(sample);
    
    // Collect memory metrics
    collectSystemMemoryMetrics(sample);
    
    // Collect disk metrics
    collectSystemDiskMetrics(sample);
    
    // Collect network metrics
    collectSystemNetworkMetrics(sample);
    
    return sample;
}

bool Application::collectSystemCpuMetrics(MetricSample& sample) {
    // This is a simplified implementation
    // A full implementation would use performance counters or GetSystemTimes
    
    FILETIME idleTime, kernelTime, userTime;
    if (GetSystemTimes(&idleTime, &kernelTime, &userTime)) {
        // Convert to 64-bit values
    auto idle = (static_cast<uint64_t>(idleTime.dwHighDateTime) << 32) | idleTime.dwLowDateTime;
    auto kernel = (static_cast<uint64_t>(kernelTime.dwHighDateTime) << 32) | kernelTime.dwLowDateTime;
    auto user = (static_cast<uint64_t>(userTime.dwHighDateTime) << 32) | userTime.dwLowDateTime;
    (void)idle;
    (void)kernel;
    (void)user;
        
        // For now, just set a placeholder value
        // Real implementation would calculate delta from previous sample
        sample.cpuTotalPercent = 15.0f; // Placeholder
        sample.numCores = std::thread::hardware_concurrency();
        
        // Fill per-core percentages with placeholder values
        for (size_t i = 0; i < sample.numCores && i < MAX_CPU_CORES; ++i) {
            sample.cpuPerCorePercent[i] = 10.0f + (i * 2.0f); // Placeholder
        }
        
        return true;
    }
    
    return false;
}

bool Application::collectSystemMemoryMetrics(MetricSample& sample) {
    MEMORYSTATUSEX memInfo;
    memInfo.dwLength = sizeof(MEMORYSTATUSEX);
    
    if (GlobalMemoryStatusEx(&memInfo)) {
        sample.memTotalBytes = memInfo.ullTotalPhys;
        sample.memAvailableBytes = memInfo.ullAvailPhys;
        sample.memUsedBytes = sample.memTotalBytes - sample.memAvailableBytes;
        sample.pageFileTotalBytes = memInfo.ullTotalPageFile;
        sample.pageFileUsedBytes = memInfo.ullTotalPageFile - memInfo.ullAvailPageFile;
        return true;
    }
    
    return false;
}

bool Application::collectSystemDiskMetrics(MetricSample& sample) {
    // Placeholder implementation
    // Real implementation would use performance counters
    sample.diskReadBps = 1024 * 1024; // 1MB/s placeholder
    sample.diskWriteBps = 512 * 1024; // 512KB/s placeholder
    sample.diskQueueLength = 0;
    return true;
}

bool Application::collectSystemNetworkMetrics(MetricSample& sample) {
    // Placeholder implementation
    // Real implementation would use GetIfTable2 or performance counters
    sample.netUpBps = 100 * 1024; // 100KB/s placeholder
    sample.netDownBps = 500 * 1024; // 500KB/s placeholder
    sample.netConnectionCount = 50; // Placeholder
    return true;
}

void Application::optimizeForLowResources() {
    // Reduce refresh frequency
    settings_->refreshIntervalMs = std::max(settings_->refreshIntervalMs, 2000u);
    
    // Limit process count
    settings_->maxProcessCount = std::min(settings_->maxProcessCount, 50u);
    
    // Reduce history length
    settings_->historyLength = std::min(settings_->historyLength, 30u);
    
    // Disable expensive features
    settings_->enableGraphs = false;
    settings_->enableSmoothingEMA = false;
}

void Application::restoreNormalOperations() {
    // Restore normal settings
    settings_->refreshIntervalMs = DEFAULT_REFRESH_INTERVAL_MS;
    settings_->maxProcessCount = DEFAULT_MAX_PROCESSES;
    settings_->historyLength = DEFAULT_HISTORY_LENGTH;
    settings_->enableGraphs = true;
}

void Application::setupSignalHandlers() {
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);
    
#ifdef _WIN32
    // Windows console control handler
    SetConsoleCtrlHandler([](DWORD ctrlType) -> BOOL {
        switch (ctrlType) {
            case CTRL_C_EVENT:
            case CTRL_CLOSE_EVENT:
            case CTRL_SHUTDOWN_EVENT:
                if (Application::instance_) {
                    Application::instance_->shouldStop_ = true;
                }
                return TRUE;
            default:
                return FALSE;
        }
    }, TRUE);
#endif
}

void Application::signalHandler(int signal) {
    if (instance_) {
        LOG_INFO("Signal received: " + std::to_string(signal));
        instance_->shouldStop_ = true;
    }
}

// Global application instance
Application& getApplication() {
    static Application app;
    return app;
}

} // namespace SysMon