#include "core/proc_enum.h"
#include "utils/logger.h"
#include <algorithm>
#include <filesystem>
#include <regex>
#include <cstring>

namespace SysMon {

// System process names that should be treated as system processes
const std::vector<std::string> ProcessUtils::SYSTEM_PROCESS_NAMES = {
    "System", "Registry", "smss.exe", "csrss.exe", "wininit.exe", "winlogon.exe",
    "services.exe", "lsass.exe", "svchost.exe", "spoolsv.exe", "explorer.exe",
    "dwm.exe", "audiodg.exe", "conhost.exe", "dllhost.exe", "rundll32.exe"
};

// Critical processes that should never be terminated
const std::vector<std::string> ProcessUtils::CRITICAL_PROCESS_NAMES = {
    "System", "Registry", "smss.exe", "csrss.exe", "wininit.exe", "winlogon.exe",
    "services.exe", "lsass.exe"
};

// Service host process names
const std::vector<std::string> ProcessUtils::SERVICE_HOST_NAMES = {
    "svchost.exe", "dllhost.exe", "rundll32.exe"
};

ProcessEnumerator::ProcessEnumerator() 
    : cacheTimeout_(std::chrono::milliseconds(5000))
    , enumerationCount_(0)
    , cacheHits_(0)
    , cacheMisses_(0)
    , systemProcessCount_(0)
    , isElevated_(false) {
    
    // Check if running with elevated privileges
    isElevated_ = isRunningElevated();
    
    // Enable debug privilege if running elevated
    if (isElevated_) {
        enableDebugPrivilege();
    }
    
    SYSMON_LOG_INFO("ProcessEnumerator initialized. Elevated: " + std::to_string(isElevated_));
}

ProcessEnumerator::~ProcessEnumerator() {
    SYSMON_LOG_DEBUG("ProcessEnumerator destroyed. Statistics: " + 
                     std::to_string(enumerationCount_) + " enumerations, " +
                     std::to_string(cacheHits_) + " cache hits");
}

Result<std::vector<ProcessEnumerator::ProcessInfo>> ProcessEnumerator::enumerateProcesses() {
    SYSMON_MEASURE_PERFORMANCE("ProcessEnumerator::enumerateProcesses");
    
    auto startTime = std::chrono::high_resolution_clock::now();
    
    // Check cache validity
    if (isCacheValid() && !processCache_.empty()) {
        ++cacheHits_;
        std::vector<ProcessInfo> result;
        result.reserve(processCache_.size());
        
        for (const auto& [pid, info] : processCache_) {
            result.push_back(info);
        }
        
        return Result<std::vector<ProcessInfo>>(std::move(result));
    }
    
    ++cacheMisses_;
    ++enumerationCount_;
    
    // Enumerate process entries using Windows API
    auto entriesResult = enumerateProcessEntries();
    if (entriesResult.hasError()) {
        SYSMON_LOG_ERROR("Failed to enumerate process entries: " + entriesResult.errorMessage());
        return Result<std::vector<ProcessInfo>>(entriesResult.error(), entriesResult.errorMessage());
    }
    
    const auto& entries = entriesResult.value();
    std::vector<ProcessInfo> processes;
    processes.reserve(entries.size());
    
    // Convert entries to ProcessInfo structures
    for (const auto& entry : entries) {
        auto infoResult = getProcessInfoFromEntry(entry);
        if (infoResult.isOk()) {
            processes.push_back(infoResult.value());
        } else {
            // Log but don't fail entire enumeration for individual process failures
            SYSMON_LOG_DEBUG("Failed to get info for process " + std::to_string(entry.th32ProcessID) + 
                            ": " + infoResult.errorMessage());
        }
    }
    
    // Update cache
    updateProcessCache(processes);
    systemProcessCount_ = static_cast<uint32_t>(processes.size());
    
    auto endTime = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    SYSMON_LOG_DEBUG("Enumerated " + std::to_string(processes.size()) + " processes in " + 
                     std::to_string(duration.count()) + "ms");
    
    return Result<std::vector<ProcessInfo>>(std::move(processes));
}

Result<ProcessEnumerator::ProcessDetails> ProcessEnumerator::getProcessDetails(uint32_t pid) {
    SYSMON_MEASURE_PERFORMANCE("ProcessEnumerator::getProcessDetails");
    
    // Check details cache first
    auto it = detailsCache_.find(pid);
    if (it != detailsCache_.end() && isCacheValid()) {
        ++cacheHits_;
        return Result<ProcessDetails>(it->second);
    }
    
    ++cacheMisses_;
    
    // Query fresh details
    auto detailsResult = queryProcessDetails(pid);
    if (detailsResult.hasError()) {
        return detailsResult;
    }
    
    // Update cache
    detailsCache_[pid] = detailsResult.value();
    
    return detailsResult;
}

Result<ProcessRow> ProcessEnumerator::getProcessRow(uint32_t pid) {
    SYSMON_MEASURE_PERFORMANCE("ProcessEnumerator::getProcessRow");
    
    ProcessRow row(pid);
    
    // Get basic process info
    auto it = processCache_.find(pid);
    if (it == processCache_.end()) {
        // If not in cache, try to get info for this specific process
        ProcessSnapshot snapshot;
        if (!snapshot.isValid()) {
            return Result<ProcessRow>(ErrorCode::SystemError, "Failed to create process snapshot");
        }
        
        PROCESSENTRY32 entry;
        bool found = false;
        
        if (snapshot.getFirstProcess(entry)) {
            do {
                if (entry.th32ProcessID == pid) {
                    auto infoResult = getProcessInfoFromEntry(entry);
                    if (infoResult.isOk()) {
                        it = processCache_.insert({pid, infoResult.value()}).first;
                        found = true;
                        break;
                    }
                }
            } while (snapshot.getNextProcess(entry));
        }
        
        if (!found) {
            return Result<ProcessRow>(ErrorCode::ProcessNotFound, "Process not found: " + std::to_string(pid));
        }
    }
    
    const ProcessInfo& info = it->second;
    
    // Fill basic info
    row.pid = info.pid;
    row.parentPid = info.parentPid;
    std::strncpy(row.name, info.name.c_str(), sizeof(row.name) - 1);
    std::strncpy(row.executablePath, info.executablePath.c_str(), sizeof(row.executablePath) - 1);
    row.priority = info.priority;
    row.threadCount = info.threadCount;
    row.startTime = info.startTime;
    row.isAccessible = info.isAccessible;
    row.isSystem = info.isSystem;
    row.isProtected = info.isProtected;
    
    // Get detailed info
    auto detailsResult = getProcessDetails(pid);
    if (detailsResult.isOk()) {
        const ProcessDetails& details = detailsResult.value();
        row.memPrivateBytes = details.memPrivateBytes;
        row.memWorkingSetBytes = details.memWorkingSetBytes;
        row.memVirtualBytes = details.memVirtualBytes;
        row.cpuTimeMs = details.cpuTimeMs;
        row.handleCount = details.handleCount;
        row.status = details.status;
    } else {
        // Fill with placeholder values if details can't be retrieved
        row.status = ProcessStatus::Protected;
        SYSMON_LOG_DEBUG("Could not get details for process " + std::to_string(pid) + 
                        ": " + detailsResult.errorMessage());
    }
    
    return Result<ProcessRow>(std::move(row));
}

bool ProcessEnumerator::isProcessAccessible(uint32_t pid) const {
    ProcessHandle handle(pid, PROCESS_QUERY_LIMITED_INFORMATION);
    return handle.isValid();
}

bool ProcessEnumerator::isSystemProcess(uint32_t pid) const {
    auto it = processCache_.find(pid);
    if (it != processCache_.end()) {
        return it->second.isSystem;
    }
    
    // For uncached processes, make a quick determination
    return isKnownSystemProcess(getProcessImageName(pid));
}

bool ProcessEnumerator::isProtectedProcess(uint32_t pid) const {
    // Try to open with PROCESS_ALL_ACCESS to test if protected
    ProcessHandle handle(pid, PROCESS_ALL_ACCESS);
    if (!handle.isValid()) {
        DWORD error = GetLastError();
        return (error == ERROR_ACCESS_DENIED);
    }
    return false;
}

std::string ProcessEnumerator::getProcessImageName(uint32_t pid) const {
    ProcessHandle handle(pid, PROCESS_QUERY_LIMITED_INFORMATION);
    if (!handle.isValid()) {
        return "";
    }
    
    return getProcessExecutablePath(handle.get());
}

std::string ProcessEnumerator::getProcessCommandLine(uint32_t pid) const {
    (void)pid;
    // This requires more complex implementation using NtQueryInformationProcess
    // For now, return empty string as it's not essential for core functionality
    return "";
}

std::vector<uint32_t> ProcessEnumerator::getChildProcesses(uint32_t parentPid) const {
    std::vector<uint32_t> children;
    
    for (const auto& [pid, info] : processCache_) {
        if (info.parentPid == parentPid) {
            children.push_back(pid);
        }
    }
    
    return children;
}

Result<uint32_t> ProcessEnumerator::getParentProcess(uint32_t pid) const {
    auto it = processCache_.find(pid);
    if (it != processCache_.end()) {
        return Result<uint32_t>(it->second.parentPid);
    }
    
    return Result<uint32_t>(ErrorCode::ProcessNotFound, "Process not in cache");
}

std::vector<uint32_t> ProcessEnumerator::getProcessTree(uint32_t rootPid) const {
    std::vector<uint32_t> tree;
    std::vector<uint32_t> toProcess = {rootPid};
    
    while (!toProcess.empty()) {
        uint32_t currentPid = toProcess.back();
        toProcess.pop_back();
        
        tree.push_back(currentPid);
        
        auto children = getChildProcesses(currentPid);
        toProcess.insert(toProcess.end(), children.begin(), children.end());
    }
    
    return tree;
}

void ProcessEnumerator::invalidateCache() {
    processCache_.clear();
    detailsCache_.clear();
    lastCacheUpdate_ = std::chrono::steady_clock::time_point{};
    SYSMON_LOG_DEBUG("Process cache invalidated");
}

void ProcessEnumerator::setCacheTimeout(std::chrono::milliseconds timeout) {
    cacheTimeout_ = timeout;
    SYSMON_LOG_DEBUG("Cache timeout set to " + std::to_string(timeout.count()) + "ms");
}

bool ProcessEnumerator::isCacheValid() const {
    if (processCache_.empty()) return false;
    
    auto now = std::chrono::steady_clock::now();
    return (now - lastCacheUpdate_) < cacheTimeout_;
}

ProcessEnumerator::Statistics ProcessEnumerator::getStatistics() const {
    Statistics stats;
    stats.enumerationCount = enumerationCount_;
    stats.cacheHits = cacheHits_;
    stats.cacheMisses = cacheMisses_;
    stats.cachedProcessCount = static_cast<uint32_t>(processCache_.size());
    
    if (cacheHits_ + cacheMisses_ > 0) {
        stats.cacheHitRatio = static_cast<double>(cacheHits_) / (cacheHits_ + cacheMisses_);
    } else {
        stats.cacheHitRatio = 0.0;
    }
    
    return stats;
}

void ProcessEnumerator::resetStatistics() {
    enumerationCount_ = 0;
    cacheHits_ = 0;
    cacheMisses_ = 0;
    SYSMON_LOG_DEBUG("Process enumerator statistics reset");
}

bool ProcessEnumerator::enableDebugPrivilege() {
    TOKEN_PRIVILEGES tokenPrivileges;
    HANDLE tokenHandle = nullptr;
    LUID luid;
    
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tokenHandle)) {
        return false;
    }
    
    if (!LookupPrivilegeValue(nullptr, SE_DEBUG_NAME, &luid)) {
        CloseHandle(tokenHandle);
        return false;
    }
    
    tokenPrivileges.PrivilegeCount = 1;
    tokenPrivileges.Privileges[0].Luid = luid;
    tokenPrivileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    
    bool result = AdjustTokenPrivileges(tokenHandle, FALSE, &tokenPrivileges, 
                                       sizeof(TOKEN_PRIVILEGES), nullptr, nullptr);
    
    CloseHandle(tokenHandle);
    
    if (result) {
        SYSMON_LOG_INFO("Debug privilege enabled successfully");
    } else {
        SYSMON_LOG_WARNING("Failed to enable debug privilege");
    }
    
    return result;
}

bool ProcessEnumerator::isRunningElevated() const {
    HANDLE tokenHandle = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tokenHandle)) {
        return false;
    }
    
    TOKEN_ELEVATION elevation;
    DWORD size = sizeof(TOKEN_ELEVATION);
    
    bool result = false;
    if (GetTokenInformation(tokenHandle, TokenElevation, &elevation, size, &size)) {
        result = elevation.TokenIsElevated != 0;
    }
    
    CloseHandle(tokenHandle);
    return result;
}

// Private implementation methods

Result<std::vector<PROCESSENTRY32>> ProcessEnumerator::enumerateProcessEntries() {
    ProcessSnapshot snapshot;
    if (!snapshot.isValid()) {
        return Result<std::vector<PROCESSENTRY32>>(ErrorCode::SystemError, 
                                                  "Failed to create process snapshot");
    }
    
    std::vector<PROCESSENTRY32> entries;
    PROCESSENTRY32 entry;
    
    if (snapshot.getFirstProcess(entry)) {
        do {
            entries.push_back(entry);
        } while (snapshot.getNextProcess(entry));
    }
    
    return Result<std::vector<PROCESSENTRY32>>(std::move(entries));
}

Result<ProcessEnumerator::ProcessInfo> ProcessEnumerator::getProcessInfoFromEntry(const PROCESSENTRY32& entry) {
    ProcessInfo info;
    info.pid = entry.th32ProcessID;
    info.parentPid = entry.th32ParentProcessID;
    info.threadCount = entry.cntThreads;
    info.name = entry.szExeFile;
    
    // Determine if process is accessible
    info.isAccessible = isProcessAccessible(info.pid);
    
    // Determine if it's a system process
    info.isSystem = isKnownSystemProcess(info.name);
    
    // Determine if it's protected
    info.isProtected = !info.isAccessible && (info.pid > 0);
    
    // Get executable path if accessible
    if (info.isAccessible) {
        info.executablePath = getProcessExecutablePathFromPid(info.pid);
        
        // Get additional information that requires process handle
        ProcessHandle handle(info.pid, PROCESS_QUERY_LIMITED_INFORMATION);
        if (handle.isValid()) {
            info.priority = getProcessPriorityClass(handle.get());
            
            // Get process start time
            FILETIME createTime, exitTime, kernelTime, userTime;
            if (GetProcessTimes(handle.get(), &createTime, &exitTime, &kernelTime, &userTime)) {
                ULARGE_INTEGER uli;
                uli.LowPart = createTime.dwLowDateTime;
                uli.HighPart = createTime.dwHighDateTime;
                
                // Convert from Windows FILETIME to std::chrono::system_clock::time_point
                auto tp = std::chrono::system_clock::from_time_t(0);
                tp += std::chrono::duration_cast<std::chrono::system_clock::duration>(
                    std::chrono::microseconds((uli.QuadPart - 116444736000000000ULL) / 10));
                info.startTime = tp;
            }
        }
    } else {
        info.executablePath = info.name;
        info.priority = ProcessPriority::Unknown;
        info.startTime = std::chrono::system_clock::now(); // Placeholder
    }
    
    return Result<ProcessInfo>(std::move(info));
}

Result<ProcessEnumerator::ProcessDetails> ProcessEnumerator::queryProcessDetails(uint32_t pid) {
    ProcessDetails details;
    
    ProcessHandle handle(pid, PROCESS_QUERY_INFORMATION | PROCESS_VM_READ);
    if (!handle.isValid()) {
        return Result<ProcessDetails>(ErrorCode::AccessDenied, 
                                     "Cannot open process " + std::to_string(pid));
    }
    
    // Get memory information
    auto memResult = getProcessMemoryInfo(handle.get());
    if (memResult.isOk()) {
        const auto& memInfo = memResult.value();
        details.memPrivateBytes = memInfo.PrivateUsage;
        details.memWorkingSetBytes = memInfo.WorkingSetSize;
        details.memVirtualBytes = memInfo.PagefileUsage;
    }
    
    // Get CPU time
    auto cpuResult = getProcessCpuTime(handle.get());
    if (cpuResult.isOk()) {
        details.cpuTimeMs = cpuResult.value();
    }
    
    // Get handle count
    auto handleResult = getProcessHandleCount(handle.get());
    if (handleResult.isOk()) {
        details.handleCount = handleResult.value();
    }
    
    // Determine process status
    details.status = determineProcessStatus(pid, handle.get());
    
    return Result<ProcessDetails>(std::move(details));
}

Result<PROCESS_MEMORY_COUNTERS_EX> ProcessEnumerator::getProcessMemoryInfo(HANDLE hProcess) {
    PROCESS_MEMORY_COUNTERS_EX memInfo;
    memInfo.cb = sizeof(PROCESS_MEMORY_COUNTERS_EX);
    
    if (!GetProcessMemoryInfo(hProcess, reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memInfo), sizeof(memInfo))) {
        return Result<PROCESS_MEMORY_COUNTERS_EX>(ErrorCode::SystemError, 
                                                 "GetProcessMemoryInfo failed: " + getLastErrorString());
    }
    
    return Result<PROCESS_MEMORY_COUNTERS_EX>(std::move(memInfo));
}

Result<uint64_t> ProcessEnumerator::getProcessCpuTime(HANDLE hProcess) {
    FILETIME createTime, exitTime, kernelTime, userTime;
    
    if (!GetProcessTimes(hProcess, &createTime, &exitTime, &kernelTime, &userTime)) {
        return Result<uint64_t>(ErrorCode::SystemError, 
                               "GetProcessTimes failed: " + getLastErrorString());
    }
    
    // Convert FILETIME to milliseconds
    ULARGE_INTEGER kernelTimeUli, userTimeUli;
    kernelTimeUli.LowPart = kernelTime.dwLowDateTime;
    kernelTimeUli.HighPart = kernelTime.dwHighDateTime;
    userTimeUli.LowPart = userTime.dwLowDateTime;
    userTimeUli.HighPart = userTime.dwHighDateTime;
    
    uint64_t totalCpuTime = (kernelTimeUli.QuadPart + userTimeUli.QuadPart) / 10000; // Convert to milliseconds
    
    return Result<uint64_t>(totalCpuTime);
}

Result<uint32_t> ProcessEnumerator::getProcessHandleCount(HANDLE hProcess) {
    DWORD handleCount = 0;
    
    if (!GetProcessHandleCount(hProcess, &handleCount)) {
        return Result<uint32_t>(ErrorCode::SystemError, 
                               "GetProcessHandleCount failed: " + getLastErrorString());
    }
    
    return Result<uint32_t>(static_cast<uint32_t>(handleCount));
}

HANDLE ProcessEnumerator::openProcessSafe(uint32_t pid, DWORD desiredAccess) const {
    HANDLE hProcess = OpenProcess(desiredAccess, FALSE, pid);
    if (hProcess == nullptr) {
        DWORD error = GetLastError();
        SYSMON_LOG_DEBUG("Failed to open process " + std::to_string(pid) + 
                        " with access " + std::to_string(desiredAccess) + 
                        ": " + getLastErrorString(error));
    }
    return hProcess;
}

bool ProcessEnumerator::checkProcessAccess(uint32_t pid) const {
    ProcessHandle handle(pid, PROCESS_QUERY_LIMITED_INFORMATION);
    return handle.isValid();
}

ProcessPriority ProcessEnumerator::getProcessPriorityClass(HANDLE hProcess) const {
    DWORD priorityClass = GetPriorityClass(hProcess);
    
    switch (priorityClass) {
        case IDLE_PRIORITY_CLASS: return ProcessPriority::Idle;
        case BELOW_NORMAL_PRIORITY_CLASS: return ProcessPriority::BelowNormal;
        case NORMAL_PRIORITY_CLASS: return ProcessPriority::Normal;
        case ABOVE_NORMAL_PRIORITY_CLASS: return ProcessPriority::AboveNormal;
        case HIGH_PRIORITY_CLASS: return ProcessPriority::High;
        case REALTIME_PRIORITY_CLASS: return ProcessPriority::Realtime;
        default: return ProcessPriority::Unknown;
    }
}

ProcessStatus ProcessEnumerator::determineProcessStatus(uint32_t pid, HANDLE hProcess) const {
    (void)hProcess;
    // Check if process is responding
    if (!ProcessUtils::isProcessResponding(pid)) {
        return ProcessStatus::NotResponding;
    }
    
    // Check if process is suspended
    if (ProcessUtils::isProcessSuspended(pid)) {
        return ProcessStatus::Suspended;
    }
    
    // Default to running
    return ProcessStatus::Running;
}

std::string ProcessEnumerator::getProcessExecutablePath(HANDLE hProcess) const {
    WCHAR path[MAX_PATH];
    DWORD size = MAX_PATH;
    
    if (QueryFullProcessImageNameW(hProcess, 0, path, &size)) {
        // Convert wide string to regular string
        int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, path, -1, nullptr, 0, nullptr, nullptr);
        std::string result(sizeNeeded, 0);
        WideCharToMultiByte(CP_UTF8, 0, path, -1, &result[0], sizeNeeded, nullptr, nullptr);
        result.resize(sizeNeeded - 1); // Remove null terminator
        return result;
    }
    
    return "";
}

std::string ProcessEnumerator::getProcessExecutablePathFromPid(uint32_t pid) const {
    ProcessHandle handle(pid, PROCESS_QUERY_LIMITED_INFORMATION);
    if (!handle.isValid()) {
        return "";
    }
    
    return getProcessExecutablePath(handle.get());
}

bool ProcessEnumerator::isKnownSystemProcess(const std::string& processName) const {
    return std::find(ProcessUtils::SYSTEM_PROCESS_NAMES.begin(), 
                    ProcessUtils::SYSTEM_PROCESS_NAMES.end(), 
                    processName) != ProcessUtils::SYSTEM_PROCESS_NAMES.end();
}

bool ProcessEnumerator::isWindowsServiceProcess(uint32_t pid) const {
    std::string processName = getProcessImageName(pid);
    std::string fileName = ProcessUtils::extractProcessNameFromPath(processName);
    
    return std::find(ProcessUtils::SERVICE_HOST_NAMES.begin(),
                    ProcessUtils::SERVICE_HOST_NAMES.end(),
                    fileName) != ProcessUtils::SERVICE_HOST_NAMES.end();
}

void ProcessEnumerator::updateProcessCache(const std::vector<ProcessInfo>& processes) {
    processCache_.clear();
    for (const auto& process : processes) {
        processCache_[process.pid] = process;
    }
    lastCacheUpdate_ = std::chrono::steady_clock::now();
}

void ProcessEnumerator::cleanupCache() {
    // Remove entries for processes that no longer exist
    std::vector<uint32_t> toRemove;
    
    for (const auto& [pid, info] : processCache_) {
        if (!checkProcessAccess(pid)) {
            toRemove.push_back(pid);
        }
    }
    
    for (uint32_t pid : toRemove) {
        processCache_.erase(pid);
        detailsCache_.erase(pid);
    }
}

std::string ProcessEnumerator::formatProcessName(const std::string& fullPath) const {
    return ProcessUtils::extractProcessNameFromPath(fullPath);
}

std::string ProcessEnumerator::getProcessErrorDescription(uint32_t pid, DWORD errorCode) const {
    std::string description = "Process " + std::to_string(pid) + " error: ";
    description += getLastErrorString(errorCode);
    return description;
}

// ProcessUtils Implementation
namespace ProcessUtils {

bool isCurrentProcess(uint32_t pid) {
    return pid == GetCurrentProcessId();
}

uint32_t getCurrentProcessId() {
    return GetCurrentProcessId();
}

uint32_t getParentProcessId() {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    
    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);
    uint32_t currentPid = GetCurrentProcessId();
    uint32_t parentPid = 0;
    
    if (Process32First(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == currentPid) {
                parentPid = entry.th32ParentProcessID;
                break;
            }
        } while (Process32Next(snapshot, &entry));
    }
    
    CloseHandle(snapshot);
    return parentPid;
}

std::vector<std::string> getKnownSystemProcesses() {
    return SYSTEM_PROCESS_NAMES;
}

bool isSystemCriticalProcess(const std::string& processName) {
    return std::find(CRITICAL_PROCESS_NAMES.begin(), 
                    CRITICAL_PROCESS_NAMES.end(), 
                    processName) != CRITICAL_PROCESS_NAMES.end();
}

bool isWindowsServiceHost(uint32_t pid) {
    ProcessHandle handle(pid, PROCESS_QUERY_LIMITED_INFORMATION);
    if (!handle.isValid()) {
        return false;
    }
    
    WCHAR path[MAX_PATH];
    DWORD size = MAX_PATH;
    
    if (QueryFullProcessImageNameW(handle.get(), 0, path, &size)) {
        std::wstring wpath(path);
        std::string pathStr(wpath.begin(), wpath.end());
        std::string fileName = extractProcessNameFromPath(pathStr);
        
        return std::find(SERVICE_HOST_NAMES.begin(), SERVICE_HOST_NAMES.end(), 
                        fileName) != SERVICE_HOST_NAMES.end();
    }
    
    return false;
}

bool isProcessResponding(uint32_t pid) {
    // This is a simplified implementation
    // In a full implementation, we would check window message responsiveness
    ProcessHandle handle(pid, PROCESS_QUERY_LIMITED_INFORMATION);
    return handle.isValid();
}

bool isProcessSuspended(uint32_t pid) {
    // Check if all threads are suspended
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }
    
    THREADENTRY32 entry;
    entry.dwSize = sizeof(THREADENTRY32);
    bool hasSuspendedThreads = false;
    bool hasActiveThreads = false;
    
    if (Thread32First(snapshot, &entry)) {
        do {
            if (entry.th32OwnerProcessID == pid) {
                // This is a simplified check - would need more detailed thread state analysis
                hasActiveThreads = true;
            }
        } while (Thread32Next(snapshot, &entry));
    }
    
    CloseHandle(snapshot);
    return hasSuspendedThreads && !hasActiveThreads;
}

bool isProcessDebugged(uint32_t pid) {
    ProcessHandle handle(pid, PROCESS_QUERY_INFORMATION);
    if (!handle.isValid()) {
        return false;
    }
    
    BOOL isDebugged = FALSE;
    CheckRemoteDebuggerPresent(handle.get(), &isDebugged);
    return isDebugged != FALSE;
}

std::string getProcessUserName(uint32_t pid) {
    (void)pid;
    // This requires more complex implementation using process token
    // For now, return empty string
    return "";
}

std::string getProcessIntegrityLevel(uint32_t pid) {
    (void)pid;
    // This requires querying the process token for integrity level
    // For now, return empty string
    return "";
}

bool isProcessElevated(uint32_t pid) {
    ProcessHandle handle(pid, PROCESS_QUERY_INFORMATION);
    if (!handle.isValid()) {
        return false;
    }
    
    HANDLE token;
    if (!OpenProcessToken(handle.get(), TOKEN_QUERY, &token)) {
        return false;
    }
    
    TOKEN_ELEVATION elevation;
    DWORD size = sizeof(TOKEN_ELEVATION);
    bool result = false;
    
    if (GetTokenInformation(token, TokenElevation, &elevation, size, &size)) {
        result = elevation.TokenIsElevated != 0;
    }
    
    CloseHandle(token);
    return result;
}

double calculateCpuPercent(uint64_t cpuTimeDelta, uint64_t timeDelta, uint32_t numCores) {
    if (timeDelta == 0) return 0.0;
    
    double percent = (static_cast<double>(cpuTimeDelta) / static_cast<double>(timeDelta)) * 100.0;
    return std::min(percent, static_cast<double>(numCores * 100));
}

float calculateMemoryPercent(uint64_t processMemory, uint64_t totalSystemMemory) {
    if (totalSystemMemory == 0) return 0.0f;
    return (static_cast<float>(processMemory) / static_cast<float>(totalSystemMemory)) * 100.0f;
}

std::string sanitizeProcessName(const std::string& name) {
    std::string result = name;
    
    // Remove file extension
    auto dotPos = result.find_last_of('.');
    if (dotPos != std::string::npos) {
        result = result.substr(0, dotPos);
    }
    
    // Limit length
    if (result.length() > 32) {
        result = result.substr(0, 29) + "...";
    }
    
    return result;
}

std::string extractProcessNameFromPath(const std::string& fullPath) {
    auto slashPos = fullPath.find_last_of("\\/");
    if (slashPos != std::string::npos) {
        return fullPath.substr(slashPos + 1);
    }
    return fullPath;
}

std::string getShortProcessDescription(const std::string& processName) {
    // This could be enhanced with a lookup table of common process descriptions
    return processName;
}

} // namespace ProcessUtils

// ProcessHandle Implementation
ProcessHandle::ProcessHandle(uint32_t pid, DWORD accessRights) 
    : handle_(nullptr), pid_(pid), accessRights_(accessRights), ownsHandle_(true) {
    handle_ = OpenProcess(accessRights, FALSE, pid);
}

ProcessHandle::ProcessHandle(HANDLE handle, uint32_t pid, bool takeOwnership)
    : handle_(handle), pid_(pid), accessRights_(0), ownsHandle_(takeOwnership) {
}

ProcessHandle::~ProcessHandle() {
    close();
}

ProcessHandle::ProcessHandle(ProcessHandle&& other) noexcept
    : handle_(other.handle_), pid_(other.pid_), accessRights_(other.accessRights_), ownsHandle_(other.ownsHandle_) {
    other.handle_ = nullptr;
    other.ownsHandle_ = false;
}

ProcessHandle& ProcessHandle::operator=(ProcessHandle&& other) noexcept {
    if (this != &other) {
        close();
        handle_ = other.handle_;
        pid_ = other.pid_;
        accessRights_ = other.accessRights_;
        ownsHandle_ = other.ownsHandle_;
        other.handle_ = nullptr;
        other.ownsHandle_ = false;
    }
    return *this;
}

bool ProcessHandle::refresh(DWORD newAccessRights) {
    close();
    accessRights_ = newAccessRights != 0 ? newAccessRights : accessRights_;
    handle_ = OpenProcess(accessRights_, FALSE, pid_);
    ownsHandle_ = true;
    return isValid();
}

void ProcessHandle::close() {
    if (handle_ && handle_ != INVALID_HANDLE_VALUE && ownsHandle_) {
        CloseHandle(handle_);
    }
    handle_ = nullptr;
    ownsHandle_ = false;
}

// ProcessSnapshot Implementation
ProcessSnapshot::ProcessSnapshot() : snapshot_(INVALID_HANDLE_VALUE), isValid_(false) {
    snapshot_ = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS | TH32CS_SNAPTHREAD, 0);
    isValid_ = (snapshot_ != INVALID_HANDLE_VALUE);
}

ProcessSnapshot::~ProcessSnapshot() {
    if (isValid_ && snapshot_ != INVALID_HANDLE_VALUE) {
        CloseHandle(snapshot_);
    }
}

ProcessSnapshot::ProcessSnapshot(ProcessSnapshot&& other) noexcept
    : snapshot_(other.snapshot_), isValid_(other.isValid_) {
    other.snapshot_ = INVALID_HANDLE_VALUE;
    other.isValid_ = false;
}

ProcessSnapshot& ProcessSnapshot::operator=(ProcessSnapshot&& other) noexcept {
    if (this != &other) {
        if (isValid_ && snapshot_ != INVALID_HANDLE_VALUE) {
            CloseHandle(snapshot_);
        }
        snapshot_ = other.snapshot_;
        isValid_ = other.isValid_;
        other.snapshot_ = INVALID_HANDLE_VALUE;
        other.isValid_ = false;
    }
    return *this;
}

bool ProcessSnapshot::getFirstProcess(PROCESSENTRY32& entry) {
    if (!isValid_) return false;
    entry.dwSize = sizeof(PROCESSENTRY32);
    return Process32First(snapshot_, &entry) != FALSE;
}

bool ProcessSnapshot::getNextProcess(PROCESSENTRY32& entry) {
    if (!isValid_) return false;
    return Process32Next(snapshot_, &entry) != FALSE;
}

bool ProcessSnapshot::getFirstThread(THREADENTRY32& entry) {
    if (!isValid_) return false;
    entry.dwSize = sizeof(THREADENTRY32);
    return Thread32First(snapshot_, &entry) != FALSE;
}

bool ProcessSnapshot::getNextThread(THREADENTRY32& entry) {
    if (!isValid_) return false;
    return Thread32Next(snapshot_, &entry) != FALSE;
}

bool ProcessSnapshot::getFirstModule(MODULEENTRY32& entry, uint32_t processId) {
    // For modules, we need a separate snapshot
    HANDLE moduleSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, processId);
    if (moduleSnapshot == INVALID_HANDLE_VALUE) {
        return false;
    }
    
    entry.dwSize = sizeof(MODULEENTRY32);
    bool result = Module32First(moduleSnapshot, &entry) != FALSE;
    CloseHandle(moduleSnapshot);
    return result;
}

bool ProcessSnapshot::getNextModule(MODULEENTRY32& entry) {
    (void)entry;
    // This would require maintaining a separate module snapshot handle
    // For simplicity, return false
    return false;
}

} // namespace SysMon