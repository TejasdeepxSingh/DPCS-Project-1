#include "core/process_actions.h"
#include "utils/logger.h"
#include <algorithm>

namespace SysMon {

ProcessWatchdog::ProcessWatchdog() 
    : isRunning_(false)
    , watchInterval_(1000) // 1 second default
    , maxRestartAttempts_(3)
    , restartCooldownPeriod_(5000) // 5 seconds
{
    LOG_INFO("ProcessWatchdog initialized");
}

ProcessWatchdog::~ProcessWatchdog() {
    stop();
    LOG_INFO("ProcessWatchdog destroyed");
}

void ProcessWatchdog::start() {
    if (isRunning_.load()) {
        LOG_WARNING("ProcessWatchdog already running");
        return;
    }
    
    isRunning_.store(true);
    watchThread_ = std::thread(&ProcessWatchdog::watchLoop, this);
    
    LOG_INFO("ProcessWatchdog started");
}

void ProcessWatchdog::stop() {
    if (!isRunning_.load()) {
        return;
    }
    
    isRunning_.store(false);
    watchCondition_.notify_all();
    
    if (watchThread_.joinable()) {
        watchThread_.join();
    }
    
    LOG_INFO("ProcessWatchdog stopped");
}

void ProcessWatchdog::addWatchedProcess(const WatchedProcess& process) {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    // Check if process is already being watched
    auto it = std::find_if(watchedProcesses_.begin(), watchedProcesses_.end(),
        [&process](const WatchedProcess& wp) {
            return wp.pid == process.pid || wp.executablePath == process.executablePath;
        });
    
    if (it != watchedProcesses_.end()) {
        LOG_WARNING("Process " + std::to_string(process.pid) + " already being watched");
        return;
    }
    
    watchedProcesses_.push_back(process);
    LOG_INFO("Added process " + process.name + " (PID: " + std::to_string(process.pid) + ") to watchdog");
}

void ProcessWatchdog::removeWatchedProcess(uint32_t pid) {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    auto it = std::remove_if(watchedProcesses_.begin(), watchedProcesses_.end(),
        [pid](const WatchedProcess& wp) { return wp.pid == pid; });
    
    if (it != watchedProcesses_.end()) {
        LOG_INFO("Removed process PID " + std::to_string(pid) + " from watchdog");
        watchedProcesses_.erase(it, watchedProcesses_.end());
    }
}

void ProcessWatchdog::removeWatchedProcess(const std::string& executablePath) {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    auto it = std::remove_if(watchedProcesses_.begin(), watchedProcesses_.end(),
        [&executablePath](const WatchedProcess& wp) { return wp.executablePath == executablePath; });
    
    if (it != watchedProcesses_.end()) {
        LOG_INFO("Removed process " + executablePath + " from watchdog");
        watchedProcesses_.erase(it, watchedProcesses_.end());
    }
}

std::vector<ProcessWatchdog::WatchedProcess> ProcessWatchdog::getWatchedProcesses() const {
    std::lock_guard<std::mutex> lock(watchMutex_);
    return watchedProcesses_;
}

bool ProcessWatchdog::isProcessWatched(uint32_t pid) const {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    auto it = std::find_if(watchedProcesses_.begin(), watchedProcesses_.end(),
        [pid](const WatchedProcess& wp) { return wp.pid == pid; });
    
    return it != watchedProcesses_.end();
}

void ProcessWatchdog::setWatchInterval(uint32_t intervalMs) {
    watchInterval_ = intervalMs;
    LOG_INFO("ProcessWatchdog interval set to " + std::to_string(intervalMs) + "ms");
}

void ProcessWatchdog::setMaxRestartAttempts(uint32_t maxAttempts) {
    maxRestartAttempts_ = maxAttempts;
    LOG_INFO("ProcessWatchdog max restart attempts set to " + std::to_string(maxAttempts));
}

void ProcessWatchdog::setRestartCooldownPeriod(uint32_t cooldownMs) {
    restartCooldownPeriod_ = cooldownMs;
    LOG_INFO("ProcessWatchdog restart cooldown set to " + std::to_string(cooldownMs) + "ms");
}

ProcessWatchdog::WatchdogStatistics ProcessWatchdog::getStatistics() const {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    WatchdogStatistics stats;
    stats.totalProcessesWatched = static_cast<uint32_t>(watchedProcesses_.size());
    stats.totalRestartAttempts = 0;
    stats.successfulRestarts = 0;
    stats.failedRestarts = 0;
    
    for (const auto& process : watchedProcesses_) {
        stats.totalRestartAttempts += process.restartCount;
        if (process.lastRestartSuccessful) {
            stats.successfulRestarts++;
        } else if (process.restartCount > 0) {
            stats.failedRestarts++;
        }
    }
    
    stats.uptimeSeconds = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - startTime_).count();
    
    return stats;
}

// Private methods

void ProcessWatchdog::watchLoop() {
    startTime_ = std::chrono::steady_clock::now();
    LOG_INFO("ProcessWatchdog watch loop started");
    
    while (isRunning_.load()) {
        try {
            checkWatchedProcesses();
            
            // Wait for the specified interval or until stopped
            std::unique_lock<std::mutex> lock(watchMutex_);
            watchCondition_.wait_for(lock, std::chrono::milliseconds(watchInterval_),
                [this] { return !isRunning_.load(); });
            
        } catch (const std::exception& e) {
            LOG_ERROR("Exception in ProcessWatchdog watch loop: " + std::string(e.what()));
        }
    }
    
    LOG_INFO("ProcessWatchdog watch loop ended");
}

void ProcessWatchdog::checkWatchedProcesses() {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    for (auto& process : watchedProcesses_) {
        if (!isProcessRunning(process.pid)) {
            LOG_WARNING("Watched process " + process.name + " (PID: " + 
                       std::to_string(process.pid) + ") is no longer running");
            
            handleProcessTermination(process);
        } else {
            // Update last seen time
            process.lastSeenTime = std::chrono::steady_clock::now();
        }
    }
}

bool ProcessWatchdog::isProcessRunning(uint32_t pid) const {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (hProcess == nullptr) {
        return false;
    }
    
    DWORD exitCode;
    BOOL result = GetExitCodeProcess(hProcess, &exitCode);
    CloseHandle(hProcess);
    
    return result && exitCode == STILL_ACTIVE;
}

void ProcessWatchdog::handleProcessTermination(WatchedProcess& process) {
    process.terminationTime = std::chrono::steady_clock::now();
    
    if (!process.shouldRestart) {
        LOG_INFO("Process " + process.name + " terminated (no restart configured)");
        return;
    }
    
    // Check if we should attempt restart
    if (process.restartCount >= maxRestartAttempts_) {
        LOG_ERROR("Process " + process.name + " exceeded max restart attempts (" + 
                 std::to_string(maxRestartAttempts_) + ")");
        process.shouldRestart = false;
        return;
    }
    
    // Check cooldown period
    auto timeSinceLastRestart = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - process.lastRestartTime);
    
    if (timeSinceLastRestart.count() < restartCooldownPeriod_) {
        LOG_DEBUG("Process " + process.name + " restart cooldown in effect");
        return;
    }
    
    // Attempt restart
    attemptProcessRestart(process);
}

void ProcessWatchdog::attemptProcessRestart(WatchedProcess& process) {
    LOG_INFO("Attempting to restart process " + process.name);
    
    process.restartCount++;
    process.lastRestartTime = std::chrono::steady_clock::now();
    
    // Execute the restart command
    std::string command = "\"" + process.executablePath + "\"";
    if (!process.commandLineArgs.empty()) {
        command += " " + process.commandLineArgs;
    }
    
    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    
    if (CreateProcessA(
        nullptr,
        const_cast<char*>(command.c_str()),
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        process.workingDirectory.empty() ? nullptr : process.workingDirectory.c_str(),
        &si,
        &pi)) {
        
        // Update process information
        process.pid = pi.dwProcessId;
        process.lastRestartSuccessful = true;
        process.lastSeenTime = std::chrono::steady_clock::now();
        
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        
        LOG_INFO("Successfully restarted process " + process.name + 
                " with new PID: " + std::to_string(process.pid));
        
    } else {
        DWORD error = GetLastError();
        process.lastRestartSuccessful = false;
        
        LOG_ERROR("Failed to restart process " + process.name + 
                 ". Error: " + std::to_string(error));
        
        // If restart failed multiple times, disable auto-restart
        if (process.restartCount >= maxRestartAttempts_) {
            LOG_ERROR("Disabling auto-restart for " + process.name + 
                     " after " + std::to_string(maxRestartAttempts_) + " failed attempts");
            process.shouldRestart = false;
        }
    }
}

ProcessWatchdog::WatchedProcess ProcessWatchdog::createWatchedProcess(
    uint32_t pid, 
    const std::string& name,
    const std::string& executablePath,
    bool shouldRestart,
    const std::string& commandLineArgs,
    const std::string& workingDirectory) {
    
    WatchedProcess process;
    process.pid = pid;
    process.name = name;
    process.executablePath = executablePath;
    process.shouldRestart = shouldRestart;
    process.commandLineArgs = commandLineArgs;
    process.workingDirectory = workingDirectory;
    process.addedTime = std::chrono::steady_clock::now();
    process.lastSeenTime = std::chrono::steady_clock::now();
    process.restartCount = 0;
    process.lastRestartSuccessful = true;
    
    return process;
}

void ProcessWatchdog::clearStatistics() {
    std::lock_guard<std::mutex> lock(watchMutex_);
    
    for (auto& process : watchedProcesses_) {
        process.restartCount = 0;
        process.lastRestartSuccessful = true;
    }
    
    startTime_ = std::chrono::steady_clock::now();
    LOG_INFO("ProcessWatchdog statistics cleared");
}

bool ProcessWatchdog::isRunning() const {
    return isRunning_.load();
}

} // namespace SysMon