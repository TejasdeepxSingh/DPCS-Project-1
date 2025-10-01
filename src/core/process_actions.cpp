#include "core/process_actions.h"
#include "core/proc_enum.h"
#include "utils/logger.h"
#include <algorithm>
#include <sstream>
#include <iostream>
#include <thread>
#include <chrono>
#include <functional>
#include <cctype>

namespace SysMon {

using ProcessAction = ProcessManager::ProcessAction;

// Static member initialization
std::unordered_map<uint32_t, bool> ProcessTerminationDialog::userChoices_;
std::mutex ProcessTerminationDialog::choicesMutex_;

ProcessManager::ProcessManager()
    : politeCloseTimeout_(5000)
    , priorityReductionTimeout_(2000)
    , suspensionTimeout_(1000)
    , requireConfirmation_(true)
    , allowSystemProcessTermination_(false)
    , allowCurrentProcessTermination_(false)
    , totalActions_(0)
    , successfulActions_(0)
    , failedActions_(0) {
    
    // Initialize protected processes list with critical system processes
    protectedProcessNames_ = {
        "System", "Registry", "smss.exe", "csrss.exe", "wininit.exe",
        "winlogon.exe", "services.exe", "lsass.exe", "dwm.exe"
    };
    
    LOG_INFO("ProcessManager initialized");
}

ProcessManager::~ProcessManager() {
    LOG_INFO("ProcessManager destroyed");
}

std::string ProcessManager::ActionResult::toString() const {
    std::ostringstream oss;
    oss << "Action: ";
    
    switch (action) {
    case ProcessAction::PoliteClose: oss << "PoliteClose"; break;
    case ProcessAction::ReducePriority: oss << "ReducePriority"; break;
    case ProcessAction::SuspendThreads: oss << "SuspendThreads"; break;
    case ProcessAction::ForceTerminate: oss << "ForceTerminate"; break;
    case ProcessAction::RestartProcess: oss << "RestartProcess"; break;
        default: oss << "Unknown"; break;
    }
    
    oss << " PID=" << pid << " Result=" << static_cast<int>(result);
    if (!message.empty()) {
        oss << " Message: " << message;
    }
    oss << " Duration: " << duration_ms << "ms";
    
    return oss.str();
}

Result<ProcessManager::ActionResult> ProcessManager::politeCloseProcess(uint32_t pid) {
    LOG_INFO("Attempting polite close of process " + std::to_string(pid));
    
    return executeAction(ProcessAction::PoliteClose, pid, [this, pid]() -> ErrorCode {
        return sendCloseMessage(pid);
    });
}

Result<ProcessManager::ActionResult> ProcessManager::reduceProcessPriority(uint32_t pid, ProcessPriority newPriority) {
    LOG_INFO("Reducing priority of process " + std::to_string(pid) + 
             " to " + std::to_string(static_cast<int>(newPriority)));
    
    return executeAction(ProcessAction::ReducePriority, pid, [this, pid, newPriority]() -> ErrorCode {
        return reduceProcessPriorityInternal(pid, newPriority);
    });
}

Result<ProcessManager::ActionResult> ProcessManager::suspendProcessThreads(uint32_t pid) {
    LOG_INFO("Suspending threads of process " + std::to_string(pid));
    
    return executeAction(ProcessAction::SuspendThreads, pid, [this, pid]() -> ErrorCode {
        return suspendAllThreads(pid);
    });
}

Result<ProcessManager::ActionResult> ProcessManager::resumeProcessThreads(uint32_t pid) {
    LOG_INFO("Resuming threads of process " + std::to_string(pid));
    
    return executeAction(ProcessAction::SuspendThreads, pid, [this, pid]() -> ErrorCode {
        return resumeAllThreads(pid);
    });
}

Result<ProcessManager::ActionResult> ProcessManager::forceTerminateProcess(uint32_t pid) {
    LOG_WARNING("Force terminating process " + std::to_string(pid));
    
    return executeAction(ProcessAction::ForceTerminate, pid, [this, pid]() -> ErrorCode {
        return terminateProcessInternal(pid);
    });
}

Result<ProcessManager::ActionResult> ProcessManager::terminateProcessSafely(uint32_t pid, bool skipConfirmation) {
    LOG_INFO("Starting safe termination sequence for process " + std::to_string(pid));
    
    // Safety checks
    if (!performSafetyChecks(pid, ProcessAction::ForceTerminate)) {
        return Result<ActionResult>(ErrorCode::PermissionDenied, 
                                   "Process is protected or critical");
    }
    
    // User confirmation if required
    if (requireConfirmation_ && !skipConfirmation) {
        if (!hasUserConfirmation(pid, ProcessAction::ForceTerminate)) {
            return Result<ActionResult>(ErrorCode::PermissionDenied, 
                                       "User denied termination request");
        }
    }
    
    // Step 1: Polite close (send WM_CLOSE messages)
    LOG_INFO("Step 1: Attempting polite close for PID " + std::to_string(pid));
    auto politeResult = politeCloseProcess(pid);
    if (politeResult.isOk() && politeResult.value().isSuccess()) {
        // Wait to see if process exits
        if (waitForProcessExit(pid, politeCloseTimeout_)) {
            LOG_INFO("Process " + std::to_string(pid) + " terminated gracefully");
            return politeResult;
        }
    }
    
    // Step 2: Reduce priority to free up resources
    LOG_INFO("Step 2: Reducing priority for PID " + std::to_string(pid));
    auto priorityResult = reduceProcessPriority(pid, ProcessPriority::Idle);
    if (priorityResult.isOk()) {
        // Give it a moment at lower priority
        std::this_thread::sleep_for(std::chrono::milliseconds(priorityReductionTimeout_));
        
        if (waitForProcessExit(pid, 1000)) {
            LOG_INFO("Process " + std::to_string(pid) + " terminated after priority reduction");
            return priorityResult;
        }
    }
    
    // Step 3: Suspend threads temporarily
    LOG_INFO("Step 3: Suspending threads for PID " + std::to_string(pid));
    auto suspendResult = suspendProcessThreads(pid);
    if (suspendResult.isOk()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(suspensionTimeout_));
        
        // Resume threads before force termination
        resumeProcessThreads(pid);
    }
    
    // Step 4: Force termination as last resort
    LOG_WARNING("Step 4: Force terminating PID " + std::to_string(pid));
    auto terminateResult = forceTerminateProcess(pid);
    
    if (terminateResult.isOk() && terminateResult.value().isSuccess()) {
        LOG_INFO("Process " + std::to_string(pid) + " force terminated successfully");
        return terminateResult;
    }
    
    LOG_ERROR("Failed to terminate process " + std::to_string(pid));
    return Result<ActionResult>(ErrorCode::SystemError, 
                               "All termination methods failed");
}

Result<std::vector<ProcessManager::ActionResult>> ProcessManager::terminateMultipleProcesses(
    const std::vector<uint32_t>& pids) {
    
    LOG_INFO("Terminating multiple processes: " + std::to_string(pids.size()) + " processes");
    
    // Analyze dependencies to determine optimal termination order
    ProcessDependencyAnalyzer analyzer;
    auto terminationOrder = analyzer.getOptimalTerminationOrder(pids);
    
    std::vector<ActionResult> results;
    results.reserve(terminationOrder.size());
    
    for (uint32_t pid : terminationOrder) {
        auto result = terminateProcessSafely(pid, false);
        if (result.isOk()) {
            results.push_back(result.value());
        } else {
            // Create failure result
            ActionResult failResult(ProcessAction::ForceTerminate, pid, result.error(), result.errorMessage());
            results.push_back(failResult);
        }
    }
    
    return Result<std::vector<ActionResult>>(std::move(results));
}

bool ProcessManager::isProcessProtected(uint32_t pid) const {
    // Check if PID is in protected list
    auto it = std::find(protectedProcessIds_.begin(), protectedProcessIds_.end(), pid);
    if (it != protectedProcessIds_.end()) {
        return true;
    }
    
    // Check if process name is protected
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    if (processResult.isOk()) {
        const ProcessRow& process = processResult.value();
        std::string processName = process.name;
        
        auto nameIt = std::find(protectedProcessNames_.begin(), protectedProcessNames_.end(), processName);
        return nameIt != protectedProcessNames_.end();
    }
    
    return false;
}

bool ProcessManager::isProcessCritical(uint32_t pid) const {
    // Check against critical system processes
    static const std::vector<std::string> criticalProcesses = {
        "System", "Registry", "smss.exe", "csrss.exe", "wininit.exe",
        "services.exe", "lsass.exe"
    };
    
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    if (processResult.isOk()) {
        const ProcessRow& process = processResult.value();
        std::string processName = process.name;
        
        auto it = std::find(criticalProcesses.begin(), criticalProcesses.end(), processName);
        return it != criticalProcesses.end();
    }
    
    return false;
}

bool ProcessManager::canTerminateProcess(uint32_t pid) const {
    // Check if it's the current process
    if (isCurrentProcess(pid) && !allowCurrentProcessTermination_) {
        return false;
    }
    
    // Check if it's protected
    if (isProcessProtected(pid)) {
        return false;
    }
    
    // Check if it's critical and we don't allow system process termination
    if (isProcessCritical(pid) && !allowSystemProcessTermination_) {
        return false;
    }
    
    return true;
}

std::string ProcessManager::getProcessTerminationRisk(uint32_t pid) const {
    if (isProcessCritical(pid)) {
        return "CRITICAL - May cause system instability";
    }
    
    if (isProcessProtected(pid)) {
        return "PROTECTED - Termination not allowed";
    }
    
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    if (processResult.isOk()) {
        const ProcessRow& process = processResult.value();
        
        if (process.isSystem) {
            return "HIGH - System process";
        }
        
        if (process.threadCount > 10) {
            return "MEDIUM - Multi-threaded application";
        }
        
        if (process.memWorkingSetBytes > 100 * 1024 * 1024) { // > 100MB
            return "MEDIUM - Large memory footprint";
        }
    }
    
    return "LOW - Standard user process";
}

Result<ProcessPriority> ProcessManager::getProcessPriority(uint32_t pid) const {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (hProcess == nullptr) {
        return Result<ProcessPriority>(ErrorCode::AccessDenied, 
                                      "Cannot open process " + std::to_string(pid));
    }
    
    DWORD priorityClass = GetPriorityClass(hProcess);
    CloseHandle(hProcess);
    
    if (priorityClass == 0) {
        return Result<ProcessPriority>(ErrorCode::SystemError, 
                                      "Failed to get priority class: " + getLastErrorString());
    }
    
    ProcessPriority priority;
    switch (priorityClass) {
        case IDLE_PRIORITY_CLASS: priority = ProcessPriority::Idle; break;
        case BELOW_NORMAL_PRIORITY_CLASS: priority = ProcessPriority::BelowNormal; break;
        case NORMAL_PRIORITY_CLASS: priority = ProcessPriority::Normal; break;
        case ABOVE_NORMAL_PRIORITY_CLASS: priority = ProcessPriority::AboveNormal; break;
        case HIGH_PRIORITY_CLASS: priority = ProcessPriority::High; break;
        case REALTIME_PRIORITY_CLASS: priority = ProcessPriority::Realtime; break;
        default: priority = ProcessPriority::Unknown; break;
    }
    
    return Result<ProcessPriority>(priority);
}

Result<ProcessManager::ActionResult> ProcessManager::setProcessPriority(uint32_t pid, ProcessPriority priority) {
    return executeAction(ProcessAction::ReducePriority, pid, [this, pid, priority]() -> ErrorCode {
        return reduceProcessPriorityInternal(pid, priority);
    });
}

void ProcessManager::addProtectedProcess(const std::string& processName) {
    auto it = std::find(protectedProcessNames_.begin(), protectedProcessNames_.end(), processName);
    if (it == protectedProcessNames_.end()) {
        protectedProcessNames_.push_back(processName);
        LOG_INFO("Added protected process: " + processName);
    }
}

void ProcessManager::addProtectedProcess(uint32_t pid) {
    auto it = std::find(protectedProcessIds_.begin(), protectedProcessIds_.end(), pid);
    if (it == protectedProcessIds_.end()) {
        protectedProcessIds_.push_back(pid);
        LOG_INFO("Added protected process PID: " + std::to_string(pid));
    }
}

ProcessManager::ProcessManagerStatistics ProcessManager::getStatistics() const {
    ProcessManagerStatistics stats;
    stats.totalActions = totalActions_.load();
    stats.successfulActions = successfulActions_.load();
    stats.failedActions = failedActions_.load();
    
    if (stats.totalActions > 0) {
        stats.successRate = static_cast<double>(stats.successfulActions) / stats.totalActions;
    } else {
        stats.successRate = 0.0;
    }
    
    stats.sessionStart = actionHistory_.sessionStart;
    stats.sessionDuration = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now() - stats.sessionStart);
    stats.protectedProcessCount = static_cast<uint32_t>(
        protectedProcessNames_.size() + protectedProcessIds_.size());
    
    return stats;
}

// Private implementation methods

Result<ProcessManager::ActionResult> ProcessManager::executeAction(
    ProcessAction action, uint32_t pid, std::function<ErrorCode()> actionFunction) {
    
    totalActions_++;
    
    if (!performSafetyChecks(pid, action)) {
        failedActions_++;
        return Result<ActionResult>(ErrorCode::PermissionDenied, "Safety checks failed");
    }
    
    auto startTime = std::chrono::high_resolution_clock::now();
    ErrorCode result = actionFunction();
    auto endTime = std::chrono::high_resolution_clock::now();
    
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    ActionResult actionResult(action, pid, result);
    actionResult.duration_ms = static_cast<uint32_t>(duration.count());
    
    if (result == ErrorCode::Success) {
        successfulActions_++;
        actionResult.message = "Action completed successfully";
    } else {
        failedActions_++;
        actionResult.message = getActionErrorMessage(action, result);
    }
    
    recordAction(actionResult);
    logAction(actionResult);
    
    return Result<ActionResult>(std::move(actionResult));
}

ErrorCode ProcessManager::sendCloseMessage(uint32_t pid) {
    // Get all windows for this process
    auto windows = getProcessWindows(pid);
    
    if (windows.empty()) {
        LOG_DEBUG("No windows found for process " + std::to_string(pid));
        return ErrorCode::ProcessNotFound;
    }
    
    // Send WM_CLOSE to all windows
    bool sentAny = false;
    for (HWND hwnd : windows) {
        if (PostMessage(hwnd, WM_CLOSE, 0, 0)) {
            sentAny = true;
            LOG_DEBUG("Sent WM_CLOSE to window of process " + std::to_string(pid));
        } else {
            LOG_DEBUG("Failed to send WM_CLOSE to window: " + getLastErrorString());
        }
    }
    
    return sentAny ? ErrorCode::Success : ErrorCode::SystemError;
}

ErrorCode ProcessManager::reduceProcessPriorityInternal(uint32_t pid, ProcessPriority priority) {
    HANDLE hProcess = OpenProcess(PROCESS_SET_INFORMATION, FALSE, pid);
    if (hProcess == nullptr) {
        return ErrorCode::AccessDenied;
    }
    
    DWORD priorityClass;
    switch (priority) {
        case ProcessPriority::Idle: priorityClass = IDLE_PRIORITY_CLASS; break;
        case ProcessPriority::BelowNormal: priorityClass = BELOW_NORMAL_PRIORITY_CLASS; break;
        case ProcessPriority::Normal: priorityClass = NORMAL_PRIORITY_CLASS; break;
        case ProcessPriority::AboveNormal: priorityClass = ABOVE_NORMAL_PRIORITY_CLASS; break;
        case ProcessPriority::High: priorityClass = HIGH_PRIORITY_CLASS; break;
        case ProcessPriority::Realtime: priorityClass = REALTIME_PRIORITY_CLASS; break;
        default:
            CloseHandle(hProcess);
            return ErrorCode::InvalidArgument;
    }
    
    BOOL success = SetPriorityClass(hProcess, priorityClass);
    CloseHandle(hProcess);
    
    return success ? ErrorCode::Success : ErrorCode::SystemError;
}

ErrorCode ProcessManager::suspendAllThreads(uint32_t pid) {
    auto threadIds = getProcessThreadIds(pid);
    
    if (threadIds.empty()) {
        return ErrorCode::ProcessNotFound;
    }
    
    bool suspendedAny = false;
    for (DWORD threadId : threadIds) {
        HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, threadId);
        if (hThread != nullptr) {
            if (SuspendThread(hThread) != static_cast<DWORD>(-1)) {
                suspendedAny = true;
            }
            CloseHandle(hThread);
        }
    }
    
    return suspendedAny ? ErrorCode::Success : ErrorCode::SystemError;
}

ErrorCode ProcessManager::resumeAllThreads(uint32_t pid) {
    auto threadIds = getProcessThreadIds(pid);
    
    if (threadIds.empty()) {
        return ErrorCode::ProcessNotFound;
    }
    
    bool resumedAny = false;
    for (DWORD threadId : threadIds) {
        HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, threadId);
        if (hThread != nullptr) {
            if (ResumeThread(hThread) != static_cast<DWORD>(-1)) {
                resumedAny = true;
            }
            CloseHandle(hThread);
        }
    }
    
    return resumedAny ? ErrorCode::Success : ErrorCode::SystemError;
}

ErrorCode ProcessManager::terminateProcessInternal(uint32_t pid) {
    HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
    if (hProcess == nullptr) {
        return ErrorCode::AccessDenied;
    }
    
    BOOL success = TerminateProcess(hProcess, 1);
    CloseHandle(hProcess);
    
    return success ? ErrorCode::Success : ErrorCode::SystemError;
}

bool ProcessManager::performSafetyChecks(uint32_t pid, ProcessAction action) const {
    // Check if we can terminate this process
    if (action == ProcessAction::ForceTerminate) {
        if (!canTerminateProcess(pid)) {
            return false;
        }
    }
    
    // Check if it's the current process
    if (isCurrentProcess(pid) && !allowCurrentProcessTermination_) {
        LOG_WARNING("Attempted action on current process denied");
        return false;
    }
    
    // Check if it's a system critical process
    if (isSystemCriticalProcess(pid) && !allowSystemProcessTermination_) {
        LOG_WARNING("Attempted action on critical system process denied");
        return false;
    }
    
    return true;
}

bool ProcessManager::isSystemCriticalProcess(uint32_t pid) const {
    return isProcessCritical(pid);
}

bool ProcessManager::isCurrentProcess(uint32_t pid) const {
    return pid == GetCurrentProcessId();
}

bool ProcessManager::hasUserConfirmation(uint32_t pid, ProcessAction action) const {
    if (!requireConfirmation_) {
        return true;
    }
    
    // Create termination request
    ProcessTerminationDialog::TerminationRequest request;
    request.pid = pid;
    request.requestedAction = action;
    request.riskAssessment = getProcessTerminationRisk(pid);
    
    // Get process information
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    if (processResult.isOk()) {
        const ProcessRow& process = processResult.value();
        request.processName = process.name;
        request.executablePath = process.executablePath;
    }
    
    auto confirmResult = ProcessTerminationDialog::showConfirmationDialog(request);
    return confirmResult == ProcessTerminationDialog::ConfirmationResult::Allow ||
           confirmResult == ProcessTerminationDialog::ConfirmationResult::AlwaysAllow;
}

std::vector<DWORD> ProcessManager::getProcessThreadIds(uint32_t pid) const {
    std::vector<DWORD> threadIds;
    
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return threadIds;
    }
    
    THREADENTRY32 entry;
    entry.dwSize = sizeof(THREADENTRY32);
    
    if (Thread32First(snapshot, &entry)) {
        do {
            if (entry.th32OwnerProcessID == pid) {
                threadIds.push_back(entry.th32ThreadID);
            }
        } while (Thread32Next(snapshot, &entry));
    }
    
    CloseHandle(snapshot);
    return threadIds;
}

std::vector<HWND> ProcessManager::getProcessWindows(uint32_t pid) const {
    std::vector<HWND> windows;
    
    struct EnumData {
        uint32_t targetPid;
        std::vector<HWND>* result;
    } data{pid, &windows};
    
    // Use EnumWindows with a callback to find windows belonging to this process
    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* data = reinterpret_cast<EnumData*>(lParam);
        
        DWORD windowPid;
        GetWindowThreadProcessId(hwnd, &windowPid);
        
        if (windowPid == data->targetPid && IsWindowVisible(hwnd)) {
            data->result->push_back(hwnd);
        }
        
        return TRUE;
    }, reinterpret_cast<LPARAM>(&data));
    
    return windows;
}

bool ProcessManager::waitForProcessExit(uint32_t pid, uint32_t timeoutMs) const {
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (hProcess == nullptr) {
        return true; // Process doesn't exist or can't be opened
    }
    
    DWORD result = WaitForSingleObject(hProcess, timeoutMs);
    CloseHandle(hProcess);
    
    return result == WAIT_OBJECT_0;
}

void ProcessManager::logAction(const ActionResult& result) {
    Logger::getInstance().logProcessAction(
        "ProcessAction", 
        result.pid, 
        result.toString()
    );
}

void ProcessManager::recordAction(const ActionResult& result) {
    std::lock_guard<std::mutex> lock(actionMutex_);
    actionHistory_.actions.push_back(result);
    
    if (result.isSuccess()) {
        actionHistory_.successCount++;
    } else {
        actionHistory_.failureCount++;
    }
}

std::string ProcessManager::getActionErrorMessage(ProcessAction action, ErrorCode error) const {
    std::ostringstream oss;
    oss << "Action ";
    
    switch (action) {
        case ProcessAction::PoliteClose: oss << "PoliteClose"; break;
        case ProcessAction::ReducePriority: oss << "ReducePriority"; break;
        case ProcessAction::SuspendThreads: oss << "SuspendThreads"; break;
        case ProcessAction::ForceTerminate: oss << "ForceTerminate"; break;
        default: oss << "Unknown"; break;
    }
    
    oss << " failed with error " << static_cast<int>(error);
    
    switch (error) {
        case ErrorCode::AccessDenied: oss << " (Access Denied)"; break;
        case ErrorCode::ProcessNotFound: oss << " (Process Not Found)"; break;
        case ErrorCode::PermissionDenied: oss << " (Permission Denied)"; break;
        case ErrorCode::SystemError: oss << " (System Error)"; break;
        default: break;
    }
    
    return oss.str();
}

// ProcessTerminationDialog Implementation
ProcessTerminationDialog::ConfirmationResult ProcessTerminationDialog::showConfirmationDialog(
    const TerminationRequest& request) {
    
    // For console application, use text-based confirmation
    std::cout << "\n" << std::string(60, '=') << "\n";
    std::cout << "PROCESS TERMINATION REQUEST\n";
    std::cout << std::string(60, '=') << "\n";
    std::cout << "Process Name: " << request.processName << "\n";
    std::cout << "Process ID: " << request.pid << "\n";
    std::cout << "Executable: " << request.executablePath << "\n";
    std::cout << "Action: " << getActionDescription(request.requestedAction) << "\n";
    std::cout << "Risk Level: " << getRiskLevel(request.riskAssessment) << "\n";
    
    if (!request.dependentProcesses.empty()) {
        std::cout << "Dependent Processes: ";
        for (size_t i = 0; i < request.dependentProcesses.size(); ++i) {
            std::cout << request.dependentProcesses[i];
            if (i < request.dependentProcesses.size() - 1) std::cout << ", ";
        }
        std::cout << "\n";
    }
    
    std::cout << "\nWarning: " << request.riskAssessment << "\n";
    std::cout << std::string(60, '-') << "\n";
    std::cout << "Options:\n";
    std::cout << "  Y - Allow this action\n";
    std::cout << "  N - Deny this action\n";
    std::cout << "  A - Always allow for this process\n";
    std::cout << "  D - Always deny for this process\n";
    std::cout << "  C - Cancel\n";
    std::cout << "\nChoose [Y/N/A/D/C]: ";
    
    char choice;
    std::cin >> choice;
    choice = std::toupper(choice);
    
    switch (choice) {
        case 'Y': return ConfirmationResult::Allow;
        case 'N': return ConfirmationResult::Deny;
        case 'A': 
            rememberUserChoice(request.pid, true);
            return ConfirmationResult::AlwaysAllow;
        case 'D':
            rememberUserChoice(request.pid, false);
            return ConfirmationResult::AlwaysDeny;
        case 'C':
        default:
            return ConfirmationResult::Cancel;
    }
}

bool ProcessTerminationDialog::shouldShowConfirmation(uint32_t pid, ActionType action) {
    (void)action;
    std::lock_guard<std::mutex> lock(choicesMutex_);
    auto it = userChoices_.find(pid);
    return it == userChoices_.end();
}

void ProcessTerminationDialog::rememberUserChoice(uint32_t pid, bool allow) {
    std::lock_guard<std::mutex> lock(choicesMutex_);
    userChoices_[pid] = allow;
}

std::string ProcessTerminationDialog::getActionDescription(ActionType action) {
    switch (action) {
        case ProcessAction::PoliteClose: return "Graceful termination (WM_CLOSE)";
        case ProcessAction::ReducePriority: return "Reduce process priority";
        case ProcessAction::SuspendThreads: return "Suspend process threads";
        case ProcessAction::ForceTerminate: return "Force termination";
        case ProcessAction::RestartProcess: return "Restart process";
        default: return "Unknown action";
    }
}

std::string ProcessTerminationDialog::getRiskLevel(const std::string& riskAssessment) {
    if (riskAssessment.find("CRITICAL") != std::string::npos) {
        return "🔴 CRITICAL";
    } else if (riskAssessment.find("HIGH") != std::string::npos) {
        return "🟠 HIGH";
    } else if (riskAssessment.find("MEDIUM") != std::string::npos) {
        return "🟡 MEDIUM";
    } else {
        return "🟢 LOW";
    }
}

} // namespace SysMon