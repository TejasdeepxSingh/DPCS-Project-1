#pragma once

#include "common.h"
#include "core/metrics.h"
#include <vector>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <condition_variable>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>

namespace SysMon {

/**
 * @brief Process management and safe termination system
 * 
 * Implements the Process Actions component from the specification,
 * providing safe methods for process termination, priority management,
 * and resource throttling with graceful degradation.
 */
class ProcessManager {
public:
    /**
     * @brief Action types that can be performed on processes
     */
    enum class ProcessAction : uint8_t {
        None = 0,
        PoliteClose = 1,        // Send WM_CLOSE messages
        ReducePriority = 2,     // Lower process priority
        SuspendThreads = 3,     // Suspend process threads
        ForceTerminate = 4,     // Forceful termination
        RestartProcess = 5      // Restart a terminated process
    };
    
    /**
     * @brief Result of a process action
     */
    struct ActionResult {
        ProcessAction action;
        uint32_t pid;
        ErrorCode result;
        std::string message;
        std::chrono::system_clock::time_point timestamp;
        uint32_t duration_ms;
        
        ActionResult(ProcessAction a, uint32_t p, ErrorCode r, const std::string& msg = "")
            : action(a), pid(p), result(r), message(msg)
            , timestamp(std::chrono::system_clock::now()), duration_ms(0) {}
        
        bool isSuccess() const { return result == ErrorCode::Success; }
        std::string toString() const;
    };
    
    /**
     * @brief Process action history for rollback and monitoring
     */
    struct ActionHistory {
        std::vector<ActionResult> actions;
        std::chrono::system_clock::time_point sessionStart;
        uint32_t successCount;
        uint32_t failureCount;
        
        ActionHistory() : sessionStart(std::chrono::system_clock::now())
                        , successCount(0), failureCount(0) {}
    };
    
private:
    ActionHistory actionHistory_;
    std::mutex actionMutex_;
    
    // Process termination settings
    uint32_t politeCloseTimeout_;
    uint32_t priorityReductionTimeout_;
    uint32_t suspensionTimeout_;
    bool requireConfirmation_;
    
    // Safety settings
    std::vector<std::string> protectedProcessNames_;
    std::vector<uint32_t> protectedProcessIds_;
    bool allowSystemProcessTermination_;
    bool allowCurrentProcessTermination_;
    
    // Performance tracking
    mutable std::atomic<uint64_t> totalActions_;
    mutable std::atomic<uint64_t> successfulActions_;
    mutable std::atomic<uint64_t> failedActions_;

public:
    ProcessManager();
    ~ProcessManager();
    
    // Main process action methods
    Result<ActionResult> politeCloseProcess(uint32_t pid);
    Result<ActionResult> reduceProcessPriority(uint32_t pid, ProcessPriority newPriority = ProcessPriority::Idle);
    Result<ActionResult> suspendProcessThreads(uint32_t pid);
    Result<ActionResult> resumeProcessThreads(uint32_t pid);
    Result<ActionResult> forceTerminateProcess(uint32_t pid);
    
    // Safe termination sequence (follows specification strategy)
    Result<ActionResult> terminateProcessSafely(uint32_t pid, bool skipConfirmation = false);
    
    // Batch operations
    Result<std::vector<ActionResult>> terminateMultipleProcesses(const std::vector<uint32_t>& pids);
    Result<std::vector<ActionResult>> reduceMultipleProcessPriorities(const std::vector<uint32_t>& pids);
    
    // Process management utilities
    bool isProcessProtected(uint32_t pid) const;
    bool isProcessCritical(uint32_t pid) const;
    bool canTerminateProcess(uint32_t pid) const;
    std::string getProcessTerminationRisk(uint32_t pid) const;
    
    // Priority management
    Result<ProcessPriority> getProcessPriority(uint32_t pid) const;
    Result<ActionResult> setProcessPriority(uint32_t pid, ProcessPriority priority);
    
    // Job objects for resource management
    Result<HANDLE> createJobObject(const std::string& name = "");
    Result<ActionResult> assignProcessToJob(uint32_t pid, HANDLE jobHandle);
    Result<ActionResult> limitJobCpuRate(HANDLE jobHandle, uint32_t cpuRatePercent);
    Result<ActionResult> limitJobMemory(HANDLE jobHandle, uint64_t memoryLimitBytes);
    
    // Configuration
    void setPoliteCloseTimeout(uint32_t timeoutMs) { politeCloseTimeout_ = timeoutMs; }
    void setPriorityReductionTimeout(uint32_t timeoutMs) { priorityReductionTimeout_ = timeoutMs; }
    void setSuspensionTimeout(uint32_t timeoutMs) { suspensionTimeout_ = timeoutMs; }
    void setRequireConfirmation(bool require) { requireConfirmation_ = require; }
    void setAllowSystemProcessTermination(bool allow) { allowSystemProcessTermination_ = allow; }
    
    // Protection management
    void addProtectedProcess(const std::string& processName);
    void addProtectedProcess(uint32_t pid);
    void removeProtectedProcess(const std::string& processName);
    void removeProtectedProcess(uint32_t pid);
    std::vector<std::string> getProtectedProcessNames() const;
    std::vector<uint32_t> getProtectedProcessIds() const;
    
    // Action history and rollback
    ActionHistory getActionHistory() const;
    void clearActionHistory();
    bool canRollbackAction(const ActionResult& action) const;
    Result<ActionResult> rollbackAction(const ActionResult& action);
    
    // Statistics
    struct ProcessManagerStatistics {
        uint64_t totalActions;
        uint64_t successfulActions;
        uint64_t failedActions;
        double successRate;
        std::chrono::system_clock::time_point sessionStart;
        std::chrono::milliseconds sessionDuration;
        uint32_t protectedProcessCount;
    };
    
    ProcessManagerStatistics getStatistics() const;
    void resetStatistics();

private:
    // Internal action implementation
    Result<ActionResult> executeAction(ProcessAction action, uint32_t pid, 
                                     std::function<ErrorCode()> actionFunction);
    
    // Process termination implementation
    ErrorCode sendCloseMessage(uint32_t pid);
    ErrorCode reduceProcessPriorityInternal(uint32_t pid, ProcessPriority priority);
    ErrorCode suspendAllThreads(uint32_t pid);
    ErrorCode resumeAllThreads(uint32_t pid);
    ErrorCode terminateProcessInternal(uint32_t pid);
    
    // Safety checks
    bool performSafetyChecks(uint32_t pid, ProcessAction action) const;
    bool isSystemCriticalProcess(uint32_t pid) const;
    bool isCurrentProcess(uint32_t pid) const;
    bool hasUserConfirmation(uint32_t pid, ProcessAction action) const;
    
    // Windows-specific helpers
    std::vector<DWORD> getProcessThreadIds(uint32_t pid) const;
    std::vector<HWND> getProcessWindows(uint32_t pid) const;
    bool waitForProcessExit(uint32_t pid, uint32_t timeoutMs) const;
    
    // Action logging
    void logAction(const ActionResult& result);
    void recordAction(const ActionResult& result);
    
    // Error handling
    std::string getActionErrorMessage(ProcessAction action, ErrorCode error) const;
    ErrorCode handleActionError(ProcessAction action, uint32_t pid, DWORD windowsError);
};

/**
 * @brief Process dependency analyzer for safe termination
 */
class ProcessDependencyAnalyzer {
public:
    enum class RiskLevel {
        Low,
        Medium,
        High,
        Critical,
        Unknown
    };

    enum class RecommendedAction {
        SafeToTerminate,
        ReducePriorityFirst,
        UseGracefulShutdown,
        DoNotTerminate,
        RequireUserConfirmation
    };

    struct DependencyAnalysisResult {
        uint32_t targetPid = 0;
        std::vector<uint32_t> dependentProcesses;
        bool wouldCauseInstability = false;
        RiskLevel riskLevel = RiskLevel::Unknown;
        RecommendedAction recommendedAction = RecommendedAction::RequireUserConfirmation;
        std::vector<std::string> warnings;
    };

    ProcessDependencyAnalyzer();

    std::vector<uint32_t> getOptimalTerminationOrder(const std::vector<uint32_t>& pids);
    std::vector<uint32_t> getDependentProcesses(uint32_t pid);
    bool hasDependencies(uint32_t pid);
    bool wouldCauseSystemInstability(uint32_t pid);

    DependencyAnalysisResult analyzeTerminationImpact(uint32_t pid);

    static std::string riskLevelToString(RiskLevel level);
    static std::string recommendedActionToString(RecommendedAction action);

private:
    using DependencyGraph = std::unordered_map<uint32_t, std::vector<uint32_t>>;

    DependencyGraph dependencyGraph_;

    void buildDependencyGraph(const std::vector<uint32_t>& pids);
    void topologicalSort(uint32_t pid,
                         std::unordered_set<uint32_t>& visited,
                         std::unordered_set<uint32_t>& inProgress,
                         std::vector<uint32_t>& result);

    bool isProcessDependent(uint32_t dependent, uint32_t dependency);
    bool isChildProcess(uint32_t childPid, uint32_t parentPid);
    bool shareResources(uint32_t pid1, uint32_t pid2);
    bool loadsDependencyLibraries(uint32_t dependent, uint32_t dependency);
    std::string getProcessBaseName(const std::string& processName);
    std::string getProcessDirectory(const std::string& executablePath);
    RiskLevel calculateRiskLevel(uint32_t pid);
    RecommendedAction getRecommendedAction(uint32_t pid);
};

/**
 * @brief User confirmation dialog for process termination
 */
class ProcessTerminationDialog {
public:
    using ActionType = ProcessManager::ProcessAction;

    enum class ConfirmationResult {
        Allow,
        Deny,
        AlwaysAllow,
        AlwaysDeny,
        Cancel
    };
    
    struct TerminationRequest {
        uint32_t pid;
        std::string processName;
        std::string executablePath;
        ActionType requestedAction;
        std::string riskAssessment;
        std::vector<uint32_t> dependentProcesses;
    };

public:
    static ConfirmationResult showConfirmationDialog(const TerminationRequest& request);
    static bool shouldShowConfirmation(uint32_t pid, ActionType action);
    static void rememberUserChoice(uint32_t pid, bool allow);

private:
    static std::unordered_map<uint32_t, bool> userChoices_;
    static std::mutex choicesMutex_;
    
    static std::string formatConfirmationMessage(const TerminationRequest& request);
    static std::string getActionDescription(ActionType action);
    static std::string getRiskLevel(const std::string& riskAssessment);
};

/**
 * @brief Process watchdog for monitoring terminated processes
 */
class ProcessWatchdog {
public:
    using ActionType = ProcessManager::ProcessAction;

    struct WatchedProcess {
        uint32_t pid;
        std::string name;
        std::string executablePath;
        std::string commandLineArgs;
        std::string workingDirectory;
        std::chrono::steady_clock::time_point addedTime;
        std::chrono::steady_clock::time_point lastSeenTime;
        std::chrono::steady_clock::time_point lastRestartTime;
        std::chrono::steady_clock::time_point terminationTime;
        ActionType terminationMethod;
        bool shouldRestart;
        uint32_t restartCount;
        bool lastRestartSuccessful;
    };

    struct WatchdogStatistics {
        uint32_t totalProcessesWatched;
        uint32_t totalRestartAttempts;
        uint32_t successfulRestarts;
        uint32_t failedRestarts;
        uint64_t uptimeSeconds;
    };

private:
    std::vector<WatchedProcess> watchedProcesses_;
    std::thread watchThread_;
    std::atomic<bool> isRunning_;
    mutable std::mutex watchMutex_;
    std::condition_variable watchCondition_;
    std::chrono::steady_clock::time_point startTime_;
    uint32_t watchInterval_;
    uint32_t maxRestartAttempts_;
    uint32_t restartCooldownPeriod_;

public:
    ProcessWatchdog();
    ~ProcessWatchdog();
    
    void start();
    void stop();
    bool isRunning() const;

    void addWatchedProcess(const WatchedProcess& process);
    void removeWatchedProcess(uint32_t pid);
    void removeWatchedProcess(const std::string& executablePath);
    bool isProcessWatched(uint32_t pid) const;
    
    void setWatchInterval(uint32_t intervalMs);
    void setMaxRestartAttempts(uint32_t maxAttempts);
    void setRestartCooldownPeriod(uint32_t cooldownMs);
    
    std::vector<WatchedProcess> getWatchedProcesses() const;
    WatchdogStatistics getStatistics() const;
    void clearStatistics();

private:
    void watchLoop();
    void checkWatchedProcesses();
    bool isProcessRunning(uint32_t pid) const;
    void handleProcessTermination(WatchedProcess& process);
    void attemptProcessRestart(WatchedProcess& process);
    WatchedProcess createWatchedProcess(uint32_t pid,
                                        const std::string& name,
                                        const std::string& executablePath,
                                        bool shouldRestart,
                                        const std::string& commandLineArgs,
                                        const std::string& workingDirectory);
};

} // namespace SysMon