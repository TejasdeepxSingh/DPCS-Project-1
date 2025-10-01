#include "core/process_actions.h"
#include "core/proc_enum.h"
#include "utils/logger.h"
#include <algorithm>
#include <queue>
#include <unordered_set>

namespace SysMon {

ProcessDependencyAnalyzer::ProcessDependencyAnalyzer() {
    LOG_DEBUG("ProcessDependencyAnalyzer initialized");
}

std::vector<uint32_t> ProcessDependencyAnalyzer::getOptimalTerminationOrder(
    const std::vector<uint32_t>& pids) {
    
    LOG_INFO("Analyzing termination order for " + std::to_string(pids.size()) + " processes");
    
    // Build dependency graph
    buildDependencyGraph(pids);
    
    // Perform topological sort to get optimal termination order
    std::vector<uint32_t> terminationOrder;
    std::unordered_set<uint32_t> visited;
    std::unordered_set<uint32_t> inProgress;
    
    for (uint32_t pid : pids) {
        if (visited.find(pid) == visited.end()) {
            topologicalSort(pid, visited, inProgress, terminationOrder);
        }
    }
    
    // Reverse the order so dependencies are terminated first
    std::reverse(terminationOrder.begin(), terminationOrder.end());
    
    LOG_INFO("Generated termination order with " + std::to_string(terminationOrder.size()) + " processes");
    
    return terminationOrder;
}

std::vector<uint32_t> ProcessDependencyAnalyzer::getDependentProcesses(uint32_t pid) {
    std::vector<uint32_t> dependents;
    
    ProcessEnumerator enumerator;
    auto allProcesses = enumerator.enumerateProcesses();
    
    if (!allProcesses.isOk()) {
        LOG_ERROR("Failed to get process list for dependency analysis");
        return dependents;
    }
    
    // Look for processes that might depend on this one
    for (const auto& process : allProcesses.value()) {
        if (process.pid != pid && isProcessDependent(process.pid, pid)) {
            dependents.push_back(process.pid);
        }
    }
    
    return dependents;
}

bool ProcessDependencyAnalyzer::hasDependencies(uint32_t pid) {
    auto dependents = getDependentProcesses(pid);
    return !dependents.empty();
}

bool ProcessDependencyAnalyzer::wouldCauseSystemInstability(uint32_t pid) {
    // Check if process is critical system process
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    
    if (!processResult.isOk()) {
        return false;
    }
    
    const ProcessRow& process = processResult.value();
    
    // Critical system processes
    static const std::vector<std::string> criticalProcesses = {
        "System", "Registry", "smss.exe", "csrss.exe", "wininit.exe",
        "services.exe", "lsass.exe", "winlogon.exe", "dwm.exe"
    };
    
    auto it = std::find(criticalProcesses.begin(), criticalProcesses.end(), process.name);
    if (it != criticalProcesses.end()) {
        return true;
    }
    
    // Check if process has many dependents
    auto dependents = getDependentProcesses(pid);
    if (dependents.size() > 5) {
        return true;
    }
    
    // Check if process is running as system
    if (process.isSystem) {
        return true;
    }
    
    return false;
}

ProcessDependencyAnalyzer::DependencyAnalysisResult ProcessDependencyAnalyzer::analyzeTerminationImpact(
    uint32_t pid) {
    
    DependencyAnalysisResult result;
    result.targetPid = pid;
    result.dependentProcesses = getDependentProcesses(pid);
    result.wouldCauseInstability = wouldCauseSystemInstability(pid);
    result.riskLevel = calculateRiskLevel(pid);
    result.recommendedAction = getRecommendedAction(pid);
    
    // Generate warning messages
    if (result.wouldCauseInstability) {
        result.warnings.push_back("Terminating this process may cause system instability");
    }
    
    if (result.dependentProcesses.size() > 0) {
        result.warnings.push_back("Process has " + std::to_string(result.dependentProcesses.size()) + 
                                 " dependent processes");
    }
    
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    if (processResult.isOk()) {
        const ProcessRow& process = processResult.value();
        if (process.isSystem) {
            result.warnings.push_back("Process is running with system privileges");
        }
        
        if (process.threadCount > 20) {
            result.warnings.push_back("Process has high thread count (" + 
                                     std::to_string(process.threadCount) + " threads)");
        }
    }
    
    return result;
}

// Private methods implementation

void ProcessDependencyAnalyzer::buildDependencyGraph(const std::vector<uint32_t>& pids) {
    dependencyGraph_.clear();
    
    // Initialize graph with all PIDs
    for (uint32_t pid : pids) {
        dependencyGraph_[pid] = std::vector<uint32_t>();
    }
    
    // Analyze each process for dependencies
    for (uint32_t pid : pids) {
        auto dependents = getDependentProcesses(pid);
        
        // Add dependencies to graph
        for (uint32_t dependent : dependents) {
            // Only include if dependent is also in our termination list
            if (std::find(pids.begin(), pids.end(), dependent) != pids.end()) {
                dependencyGraph_[pid].push_back(dependent);
            }
        }
    }
    
    LOG_DEBUG("Built dependency graph with " + std::to_string(dependencyGraph_.size()) + " nodes");
}

void ProcessDependencyAnalyzer::topologicalSort(uint32_t pid, 
                                               std::unordered_set<uint32_t>& visited,
                                               std::unordered_set<uint32_t>& inProgress,
                                               std::vector<uint32_t>& result) {
    
    // Check for circular dependency
    if (inProgress.find(pid) != inProgress.end()) {
        LOG_WARNING("Circular dependency detected involving PID " + std::to_string(pid));
        return;
    }
    
    if (visited.find(pid) != visited.end()) {
        return;
    }
    
    visited.insert(pid);
    inProgress.insert(pid);
    
    // Visit all dependent processes first
    auto it = dependencyGraph_.find(pid);
    if (it != dependencyGraph_.end()) {
        for (uint32_t dependent : it->second) {
            topologicalSort(dependent, visited, inProgress, result);
        }
    }
    
    inProgress.erase(pid);
    result.push_back(pid);
}

bool ProcessDependencyAnalyzer::isProcessDependent(uint32_t dependent, uint32_t dependency) {
    // Check parent-child relationship
    if (isChildProcess(dependent, dependency)) {
        return true;
    }
    
    // Check if processes share resources (handles, files, etc.)
    if (shareResources(dependent, dependency)) {
        return true;
    }
    
    // Check if dependent process loads DLLs from dependency process
    if (loadsDependencyLibraries(dependent, dependency)) {
        return true;
    }
    
    return false;
}

bool ProcessDependencyAnalyzer::isChildProcess(uint32_t childPid, uint32_t parentPid) {
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(childPid);
    
    if (processResult.isOk()) {
        return processResult.value().parentPid == parentPid;
    }
    
    return false;
}

bool ProcessDependencyAnalyzer::shareResources(uint32_t pid1, uint32_t pid2) {
    // This is a simplified check - in a real implementation, you would
    // enumerate handles and check for shared resources
    
    // For now, we'll use heuristics based on process names and paths
    ProcessEnumerator enumerator;
    auto process1Result = enumerator.getProcessRow(pid1);
    auto process2Result = enumerator.getProcessRow(pid2);
    
    if (!process1Result.isOk() || !process2Result.isOk()) {
        return false;
    }
    
    const ProcessRow& proc1 = process1Result.value();
    const ProcessRow& proc2 = process2Result.value();
    
    // Check if they're from the same application suite
    std::string baseName1 = getProcessBaseName(proc1.name);
    std::string baseName2 = getProcessBaseName(proc2.name);
    
    if (baseName1 == baseName2 && !baseName1.empty()) {
        return true;
    }
    
    // Check if they're in the same directory
    std::string dir1 = getProcessDirectory(proc1.executablePath);
    std::string dir2 = getProcessDirectory(proc2.executablePath);
    
    if (!dir1.empty() && dir1 == dir2) {
        return true;
    }
    
    return false;
}

bool ProcessDependencyAnalyzer::loadsDependencyLibraries(uint32_t dependent, uint32_t dependency) {
    (void)dependent;
    (void)dependency;
    // This would require enumerating loaded modules for each process
    // For simplicity, we'll return false here
    // In a full implementation, you would use:
    // - EnumProcessModules to get loaded DLLs
    // - Check if any DLLs are from the dependency process path
    
    return false;
}

std::string ProcessDependencyAnalyzer::getProcessBaseName(const std::string& processName) {
    // Extract base name without version numbers or suffixes
    // e.g., "chrome.exe" -> "chrome", "notepad++.exe" -> "notepad"
    
    std::string baseName = processName;
    
    // Remove .exe extension
    if (baseName.size() > 4 && baseName.substr(baseName.size() - 4) == ".exe") {
        baseName = baseName.substr(0, baseName.size() - 4);
    }
    
    // Remove version numbers and common suffixes
    std::vector<std::string> suffixesToRemove = {
        "64", "32", "_x64", "_x86", "_64bit", "_32bit", "++", " ", "-", "_"
    };
    
    for (const std::string& suffix : suffixesToRemove) {
        size_t pos = baseName.find(suffix);
        if (pos != std::string::npos) {
            baseName = baseName.substr(0, pos);
        }
    }
    
    return baseName;
}

std::string ProcessDependencyAnalyzer::getProcessDirectory(const std::string& executablePath) {
    size_t lastSlash = executablePath.find_last_of("\\/");
    if (lastSlash != std::string::npos) {
        return executablePath.substr(0, lastSlash);
    }
    return "";
}

ProcessDependencyAnalyzer::RiskLevel ProcessDependencyAnalyzer::calculateRiskLevel(uint32_t pid) {
    ProcessEnumerator enumerator;
    auto processResult = enumerator.getProcessRow(pid);
    
    if (!processResult.isOk()) {
        return RiskLevel::Unknown;
    }
    
    const ProcessRow& process = processResult.value();
    
    // Critical system processes
    if (wouldCauseSystemInstability(pid)) {
        return RiskLevel::Critical;
    }
    
    // System processes or those with many dependencies
    if (process.isSystem || getDependentProcesses(pid).size() > 3) {
        return RiskLevel::High;
    }
    
    // Multi-threaded applications or high memory usage
    if (process.threadCount > 10 || process.memWorkingSetBytes > 100 * 1024 * 1024) {
        return RiskLevel::Medium;
    }
    
    return RiskLevel::Low;
}

ProcessDependencyAnalyzer::RecommendedAction ProcessDependencyAnalyzer::getRecommendedAction(uint32_t pid) {
    RiskLevel risk = calculateRiskLevel(pid);
    
    switch (risk) {
        case RiskLevel::Critical:
            return RecommendedAction::DoNotTerminate;
        
        case RiskLevel::High:
            return RecommendedAction::UseGracefulShutdown;
        
        case RiskLevel::Medium:
            return RecommendedAction::ReducePriorityFirst;
        
        case RiskLevel::Low:
            return RecommendedAction::SafeToTerminate;
        
        default:
            return RecommendedAction::RequireUserConfirmation;
    }
}

std::string ProcessDependencyAnalyzer::riskLevelToString(RiskLevel level) {
    switch (level) {
        case RiskLevel::Low: return "Low";
        case RiskLevel::Medium: return "Medium";
        case RiskLevel::High: return "High";
        case RiskLevel::Critical: return "Critical";
        case RiskLevel::Unknown: return "Unknown";
        default: return "Unknown";
    }
}

std::string ProcessDependencyAnalyzer::recommendedActionToString(RecommendedAction action) {
    switch (action) {
        case RecommendedAction::SafeToTerminate: return "Safe to terminate";
        case RecommendedAction::ReducePriorityFirst: return "Reduce priority first";
        case RecommendedAction::UseGracefulShutdown: return "Use graceful shutdown";
        case RecommendedAction::DoNotTerminate: return "Do not terminate";
        case RecommendedAction::RequireUserConfirmation: return "Require user confirmation";
        default: return "Unknown";
    }
}

} // namespace SysMon