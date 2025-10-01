#pragma once

#include "common.h"
#include "core/metrics.h"
#include <vector>
#include <unordered_map>
#include <memory>

namespace SysMon {

/**
 * @brief Process enumeration and metadata collection
 * 
 * This module handles Windows API calls for process discovery and information gathering.
 * Implements the Process Enumerator component from the specification.
 */
class ProcessEnumerator {
public:
    /**
     * @brief Information about a process that can be collected without opening it
     */
    struct ProcessInfo {
        uint32_t pid;
        uint32_t parentPid;
        std::string name;
        std::string executablePath;
        ProcessPriority priority;
        uint32_t threadCount;
        std::chrono::system_clock::time_point startTime;
        bool isAccessible;
        bool isSystem;
        bool isProtected;
        
        ProcessInfo() : pid(0), parentPid(0), priority(ProcessPriority::Unknown), 
                       threadCount(0), isAccessible(false), isSystem(false), isProtected(false) {}
    };
    
    /**
     * @brief Extended process information requiring process handle
     */
    struct ProcessDetails {
        uint64_t memPrivateBytes;
        uint64_t memWorkingSetBytes;
        uint64_t memVirtualBytes;
        uint64_t cpuTimeMs;
        uint32_t handleCount;
        ProcessStatus status;
        
        ProcessDetails() : memPrivateBytes(0), memWorkingSetBytes(0), memVirtualBytes(0),
                          cpuTimeMs(0), handleCount(0), status(ProcessStatus::Unknown) {}
    };
    
private:
    // Cache to improve performance and reduce API calls
    std::unordered_map<uint32_t, ProcessInfo> processCache_;
    std::unordered_map<uint32_t, ProcessDetails> detailsCache_;
    std::chrono::steady_clock::time_point lastCacheUpdate_;
    std::chrono::milliseconds cacheTimeout_;
    
    // Performance counters
    mutable uint64_t enumerationCount_;
    mutable uint64_t cacheHits_;
    mutable uint64_t cacheMisses_;
    
    // System information
    uint32_t systemProcessCount_;
    bool isElevated_;
    
public:
    ProcessEnumerator();
    ~ProcessEnumerator();
    
    // Main enumeration functions
    Result<std::vector<ProcessInfo>> enumerateProcesses();
    Result<ProcessDetails> getProcessDetails(uint32_t pid);
    Result<ProcessRow> getProcessRow(uint32_t pid);
    
    // Process metadata functions
    bool isProcessAccessible(uint32_t pid) const;
    bool isSystemProcess(uint32_t pid) const;
    bool isProtectedProcess(uint32_t pid) const;
    std::string getProcessImageName(uint32_t pid) const;
    std::string getProcessCommandLine(uint32_t pid) const;
    
    // Process hierarchy functions
    std::vector<uint32_t> getChildProcesses(uint32_t parentPid) const;
    Result<uint32_t> getParentProcess(uint32_t pid) const;
    std::vector<uint32_t> getProcessTree(uint32_t rootPid) const;
    
    // Cache management
    void invalidateCache();
    void setCacheTimeout(std::chrono::milliseconds timeout);
    bool isCacheValid() const;
    
    // Performance and diagnostics
    struct Statistics {
        uint64_t enumerationCount;
        uint64_t cacheHits;
        uint64_t cacheMisses;
        uint32_t cachedProcessCount;
        std::chrono::milliseconds lastEnumerationTime;
        double cacheHitRatio;
    };
    
    Statistics getStatistics() const;
    void resetStatistics();
    
    // Privilege management
    bool enableDebugPrivilege();
    bool isRunningElevated() const;
    
private:
    // Internal Windows API wrappers
    Result<std::vector<PROCESSENTRY32>> enumerateProcessEntries();
    Result<ProcessInfo> getProcessInfoFromEntry(const PROCESSENTRY32& entry);
    Result<ProcessDetails> queryProcessDetails(uint32_t pid);
    
    // Memory information
    Result<PROCESS_MEMORY_COUNTERS_EX> getProcessMemoryInfo(HANDLE hProcess);
    Result<uint64_t> getProcessCpuTime(HANDLE hProcess);
    Result<uint32_t> getProcessHandleCount(HANDLE hProcess);
    
    // Process access and security
    HANDLE openProcessSafe(uint32_t pid, DWORD desiredAccess) const;
    bool checkProcessAccess(uint32_t pid) const;
    ProcessPriority getProcessPriorityClass(HANDLE hProcess) const;
    ProcessStatus determineProcessStatus(uint32_t pid, HANDLE hProcess) const;
    
    // Path resolution
    std::string getProcessExecutablePath(HANDLE hProcess) const;
    std::string getProcessExecutablePathFromPid(uint32_t pid) const;
    
    // System process detection
    bool isKnownSystemProcess(const std::string& processName) const;
    bool isWindowsServiceProcess(uint32_t pid) const;
    
    // Utility functions
    void updateProcessCache(const std::vector<ProcessInfo>& processes);
    void cleanupCache();
    std::string formatProcessName(const std::string& fullPath) const;
    
    // Error handling
    std::string getProcessErrorDescription(uint32_t pid, DWORD errorCode) const;
};

/**
 * @brief Windows-specific process utilities
 */
namespace ProcessUtils {
    // Process identification
    bool isCurrentProcess(uint32_t pid);
    uint32_t getCurrentProcessId();
    uint32_t getParentProcessId();
    
    // System processes
    std::vector<std::string> getKnownSystemProcesses();
    bool isSystemCriticalProcess(const std::string& processName);
    bool isWindowsServiceHost(uint32_t pid);
    
    // Process state
    bool isProcessResponding(uint32_t pid);
    bool isProcessSuspended(uint32_t pid);
    bool isProcessDebugged(uint32_t pid);
    
    // Security context
    std::string getProcessUserName(uint32_t pid);
    std::string getProcessIntegrityLevel(uint32_t pid);
    bool isProcessElevated(uint32_t pid);
    
    // Performance helpers
    double calculateCpuPercent(uint64_t cpuTimeDelta, uint64_t timeDelta, uint32_t numCores);
    float calculateMemoryPercent(uint64_t processMemory, uint64_t totalSystemMemory);
    
    // Name formatting
    std::string sanitizeProcessName(const std::string& name);
    std::string extractProcessNameFromPath(const std::string& fullPath);
    std::string getShortProcessDescription(const std::string& processName);
    
    // Constants for system processes
    extern const std::vector<std::string> SYSTEM_PROCESS_NAMES;
    extern const std::vector<std::string> CRITICAL_PROCESS_NAMES;
    extern const std::vector<std::string> SERVICE_HOST_NAMES;
}

/**
 * @brief Handle management for process resources
 */
class ProcessHandle {
private:
    HANDLE handle_;
    uint32_t pid_;
    DWORD accessRights_;
    bool ownsHandle_;
    
public:
    ProcessHandle(uint32_t pid, DWORD accessRights);
    ProcessHandle(HANDLE handle, uint32_t pid, bool takeOwnership = true);
    ~ProcessHandle();
    
    // Move semantics
    ProcessHandle(ProcessHandle&& other) noexcept;
    ProcessHandle& operator=(ProcessHandle&& other) noexcept;
    
    // Delete copy semantics
    ProcessHandle(const ProcessHandle&) = delete;
    ProcessHandle& operator=(const ProcessHandle&) = delete;
    
    // Access
    HANDLE get() const { return handle_; }
    uint32_t getPid() const { return pid_; }
    bool isValid() const { return handle_ != nullptr && handle_ != INVALID_HANDLE_VALUE; }
    
    // Operations
    bool refresh(DWORD newAccessRights = 0);
    void close();
    
    // Implicit conversion for Windows API calls
    operator HANDLE() const { return handle_; }
};

/**
 * @brief RAII wrapper for Windows snapshots
 */
class ProcessSnapshot {
private:
    HANDLE snapshot_;
    bool isValid_;
    
public:
    ProcessSnapshot();
    ~ProcessSnapshot();
    
    // Move semantics
    ProcessSnapshot(ProcessSnapshot&& other) noexcept;
    ProcessSnapshot& operator=(ProcessSnapshot&& other) noexcept;
    
    // Delete copy semantics
    ProcessSnapshot(const ProcessSnapshot&) = delete;
    ProcessSnapshot& operator=(const ProcessSnapshot&) = delete;
    
    bool isValid() const { return isValid_; }
    HANDLE get() const { return snapshot_; }
    
    // Process enumeration
    bool getFirstProcess(PROCESSENTRY32& entry);
    bool getNextProcess(PROCESSENTRY32& entry);
    
    // Thread enumeration
    bool getFirstThread(THREADENTRY32& entry);
    bool getNextThread(THREADENTRY32& entry);
    
    // Module enumeration  
    bool getFirstModule(MODULEENTRY32& entry, uint32_t processId);
    bool getNextModule(MODULEENTRY32& entry);
};

} // namespace SysMon