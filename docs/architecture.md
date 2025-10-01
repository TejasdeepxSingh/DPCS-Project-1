# System Resource Monitor - Architecture Guide

## Overview

The System Resource Monitor is designed as a multi-threaded, low-overhead application following the specifications outlined in `spec.tex`. This document describes the architectural decisions, component interactions, and design patterns used.

## High-Level Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    System Resource Monitor                  │
├─────────────────────────────────────────────────────────────┤
│  UI Layer (Console Interface)                              │
│  ├── Dashboard Controller                                  │
│  ├── Theme Manager                                         │
│  └── Input Handler                                         │
├─────────────────────────────────────────────────────────────┤
│  Application Core                                          │
│  ├── Metrics Engine                                        │
│  ├── Process Manager                                       │
│  ├── Settings Manager                                      │
│  └── Logger                                                │
├─────────────────────────────────────────────────────────────┤
│  Windows API Layer                                         │
│  ├── Process Enumerator                                    │
│  ├── Performance Counters                                  │
│  ├── System Information                                    │
│  └── Process Control                                       │
├─────────────────────────────────────────────────────────────┤
│  Windows Operating System                                  │
│  ├── Kernel APIs                                           │
│  ├── Performance Counters                                  │
│  └── Process/Thread Management                             │
└─────────────────────────────────────────────────────────────┘
```

## Core Components

### 1. Process Enumerator (`proc_enum.cpp/.h`)

**Purpose:** Enumerate running processes and collect metadata efficiently.

**Key Functions:**
- `enumerate_processes()` - List all running processes with basic metadata
- `get_process_metadata(DWORD pid)` - Get detailed process information
- `is_process_accessible(DWORD pid)` - Check if process can be accessed

**Implementation Details:**
- Uses `CreateToolhelp32Snapshot` for process enumeration
- Handles access denied scenarios gracefully
- Caches process metadata for performance

### 2. Metrics Sampler (`sampler.cpp/.h`)

**Purpose:** Collect system and per-process performance metrics using delta calculations.

**Key Functions:**
- `collect_system_metrics()` - CPU, memory, disk, network totals
- `collect_process_metrics(DWORD pid)` - Per-process resource usage
- `calculate_deltas()` - Convert cumulative counters to rates

**Performance Considerations:**
- Runs on dedicated background thread
- Uses ring buffers for historical data (120 samples default)
- Implements exponential moving average for smoothing

**Delta Calculation Formula:**
```
rate = (counter(t) - counter(t-dt)) / dt
cpu_percent = 100 * (total_time - idle_time) / total_time
```

### 3. Process Actions (`process_actions.cpp/.h`)

**Purpose:** Safe process termination and resource management.

**Key Functions:**
- `polite_close_process(DWORD pid)` - Graceful termination via WM_CLOSE
- `reduce_process_priority(DWORD pid)` - Lower process priority
- `suspend_process_threads(DWORD pid)` - Suspend process execution
- `force_terminate_process(DWORD pid)` - Force termination as last resort

**Safety Strategy:**
1. **Polite Close:** Send WM_CLOSE to main window
2. **Priority Reduction:** Lower to IDLE_PRIORITY_CLASS
3. **Thread Suspension:** Suspend all threads temporarily
4. **Force Termination:** TerminateProcess() as last resort

### 4. Decision Engine (`policy.cpp/.h`)

**Purpose:** Determine which processes are candidates for resource management.

**Key Functions:**
- `select_candidates()` - Identify processes for management
- `compute_candidate_score()` - Score processes based on resource usage
- `evaluate_process_health()` - Assess process resource impact

**Scoring Algorithm:**
```cpp
score = (cpu_percent * 0.4) + (memory_percent * 0.3) + 
        (io_rate * 0.2) + (network_rate * 0.1)
```

### 5. Settings Manager (`settings.cpp/.h`)

**Purpose:** Persistent configuration management with validation.

**Key Functions:**
- `load_settings()` - Load from JSON configuration file
- `save_settings()` - Persist current settings
- `validate_settings()` - Ensure settings are within valid ranges

**Configuration Schema:**
```json
{
  "refreshIntervalMs": 1000,
  "theme": "dark",
  "logEnabled": true,
  "logPath": "%APPDATA%/SystemResourceMonitor/logs",
  "maxProcessCount": 200,
  "enableGraphs": true,
  "lowResourceMode": false
}
```

## Threading Model

### Main Thread
- UI rendering and event handling
- User input processing
- Settings management

### Metrics Collection Thread
- Background metrics sampling
- Performance counter queries
- Data aggregation and storage

### Logging Thread
- Asynchronous log writing
- CSV/JSON metric exports
- File I/O operations

### Thread Synchronization
- Lock-free queues for metric data transfer
- Atomic variables for simple state sharing
- Minimal locking to prevent UI freezing

## Memory Management

### Data Structures

**MetricSample** (32 bytes):
```cpp
struct MetricSample {
    std::chrono::system_clock::time_point timestamp;
    float cpuTotalPercent;
    float cpuPerCorePercent[32];  // Max 32 cores
    uint64_t memUsedBytes;
    uint64_t memTotalBytes;
    uint64_t diskReadBps;
    uint64_t diskWriteBps;
    uint64_t netUpBps;
    uint64_t netDownBps;
};
```

**ProcessRow** (64 bytes):
```cpp
struct ProcessRow {
    DWORD pid;
    char name[32];
    float cpuPercent;
    float memPercent;
    uint64_t memPrivateBytes;
    uint64_t memWorkingSetBytes;
    ProcessStatus status;
    ProcessPriority priority;
};
```

### Memory Optimization Strategies

1. **Ring Buffers:** Fixed-size circular buffers for metric history
2. **Object Pooling:** Reuse ProcessRow objects to reduce allocations
3. **Stack Allocation:** Prefer stack over heap for temporary objects
4. **Efficient Containers:** Use `std::vector` with reserved capacity

## Error Handling Strategy

### Unified Error Feedback Philosophy

The application follows a "graceful degradation" approach:

1. **Continue Operation:** Never halt monitoring due to single failures
2. **Show Placeholders:** Display "N/A" for unavailable metrics
3. **Log Errors:** Record all errors for debugging
4. **User Notification:** Show status indicators for system health

### Error Categories

**Access Denied (ERROR_ACCESS_DENIED):**
- Show process name with "Protected" status
- Continue monitoring other processes
- Log access attempts for debugging

**Performance Counter Failures:**
- Fall back to alternative APIs
- Use cached values for missing samples
- Display warning indicators

**Low Resource Conditions:**
- Reduce sampling frequency automatically
- Disable non-essential features
- Prioritize core monitoring functions

## Performance Optimization

### CPU Overhead Targets
- **Target:** ≤5% CPU usage (typical ≤2%)
- **Measurement:** Using internal profiling counters
- **Optimization:** Selective process monitoring for top-K processes

### Memory Footprint
- **Target:** <50MB total memory usage
- **Strategy:** Fixed-size buffers, minimal dynamic allocation
- **Monitoring:** Track memory usage internally

### Low Resource Mode

Activated automatically when system resources are constrained:

1. **Reduced Sampling Rate:** Increase interval to 2-5 seconds
2. **Limited Process Count:** Monitor only top 50 processes
3. **Simplified UI:** Disable graphs and animations
4. **Minimal Logging:** Reduce log verbosity

## Security Considerations

### Process Access Rights

The application requests minimal privileges:

```cpp
HANDLE hProcess = OpenProcess(
    PROCESS_QUERY_INFORMATION | PROCESS_TERMINATE,
    FALSE, 
    processId
);
```

### Privilege Escalation

For enhanced functionality (optional):
- Request `SE_DEBUG_PRIVILEGE` for protected process access
- Handle privilege failures gracefully
- Warn users about limitations

### Safe Termination Sequence

1. **Identify Process Type:** System, user, service
2. **Check Dependencies:** Avoid terminating critical processes
3. **User Confirmation:** Require explicit confirmation for termination
4. **Graceful Shutdown:** Attempt WM_CLOSE before force termination

## Platform-Specific Implementations

### Windows API Usage

**Process Enumeration:**
```cpp
HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
PROCESSENTRY32 pe32;
Process32First(hSnapshot, &pe32);
```

**Performance Counters:**
```cpp
FILETIME idleTime, kernelTime, userTime;
GetSystemTimes(&idleTime, &kernelTime, &userTime);
```

**Process Control:**
```cpp
SetPriorityClass(hProcess, IDLE_PRIORITY_CLASS);
TerminateProcess(hProcess, 0);
```

## Future Extensibility

### Plugin Architecture
- Modular metric collectors
- Custom process policies
- External UI renderers

### API Extensions
- REST API for remote monitoring
- WebSocket for real-time updates
- Command-line interface

### Platform Portability
- Abstract Windows APIs behind interfaces
- Prepare for Linux/macOS implementations
- Cross-platform UI framework migration

## Configuration Files

### Location Strategy
```
Primary: %APPDATA%/SystemResourceMonitor/
Fallback: %TEMP%/SystemResourceMonitor/
Portable: ./config/ (if writable)
```

### File Structure
```
SystemResourceMonitor/
├── settings.json       # User preferences
├── logs/               # Application logs
│   ├── metrics.csv     # Metric history
│   ├── errors.log      # Error log
│   └── actions.log     # Process action log
└── cache/              # Temporary data
    └── process_cache.bin
```

---

This architecture ensures high performance, reliability, and maintainability while adhering to the specifications in `spec.tex` and supporting the advanced monitoring features outlined in the requirements.