# System Resource Monitor

A modern, performant Windows 11 desktop application for real-time system performance monitoring, built with WinUI 3 and C# (.NET 9).

![License](https://img.shields.io/badge/license-MIT-blue.svg) ![Platform](https://img.shields.io/badge/platform-Windows%2011-blue.svg) ![.NET](https://img.shields.io/badge/.NET-9.0-purple.svg)

- Unified Overview dashboard with detailed CPU/Memory/Disk/Network charts
- Optimized Processes view with pagination and fast filtering/sorting
- Adaptive monitoring pipeline with background heavy-refresh and UI throttling
- Clean Fluent UI, responsive layout, and polished visuals

## Quick start

Prerequisites
- Windows 10/11 (build 19041+)
- .NET 9.0 SDK

Build and run
```powershell
# Clone
git clone https://github.com/DPCS3810/project-1-404-brain-not-found.git
cd project-1-404-brain-not-found

# Build
dotnet build SystemResourceMonitor.csproj

# Run helper script (auto-detects architecture and launches latest exe)
./run.ps1
```

## Project layout

```
project-1-404-brain-not-found/
├─ Views/
│  ├─ MainPage.xaml(.cs)       # Shell & navigation
│  ├─ OverviewPage.xaml(.cs)   # Consolidated dashboard + charts + per-core view
│  ├─ ProcessesPage.xaml(.cs)  # Process table with pagination, filters, actions
│  └─ SettingsPage.xaml(.cs)   # Preferences (refresh interval, etc.)
├─ Services/
│  └─ SystemMonitoringService.cs   # Aggregator, scheduling, alerts, UI dispatch
├─ Models/
│  ├─ CpuMetrics.cs
│  ├─ MemoryMetrics.cs
│  ├─ DiskMetrics.cs
│  ├─ NetworkMetrics.cs
│  ├─ ProcessInfo.cs
│  ├─ ServiceInfo.cs
│  └─ SystemMetrics.cs
├─ docs/
│  └─ architecture.md
├─ run.ps1
└─ README.md
```

## Architecture overview

At the center is the SystemMonitoringService, which orchestrates collection, aggregation, and publication of metrics to the UI. Lightweight metrics (CPU/Memory/Disk/Network) are polled frequently in parallel; heavyweight process/service enumeration is refreshed on a slower cadence and cached, preventing UI stalls.

Key responsibilities
- Fan-out collection across dedicated monitors (CPU, Memory, Disk, Network, Process, SystemInfo)
- Maintain immutable snapshots (SystemMetrics) with time-stamped data and short history buffers
- Publish updates via INotifyPropertyChanged on the UI thread (DispatcherQueue)
- Schedule background heavy refresh; reuse cached results between light updates
- Raise simple alerts with cool-down when thresholds are exceeded

### Component diagram (Mermaid)

```mermaid
flowchart LR
  UI[WinUI 3 Pages] -->|binds to| Service(SystemMonitoringService)
  subgraph Models
    Sys(SystemMetrics)
    Cpu(CpuMetrics)
    Mem(MemoryMetrics)
    Dsk(DiskMetrics)
    Net(NetworkMetrics)
    Proc(ProcessInfo)
    Svc(ServiceInfo)
  end
  Service -->|updates| Sys
  Sys --> Cpu
  Sys --> Mem
  Sys --> Dsk
  Sys --> Net
  Sys --> Proc
  Sys --> Svc
  Service -->|alerts| UI
```

### Runtime update pipeline

- Timer tick (default 2s) invokes UpdateMetricsAsync (reentrancy guarded)
- CPU/Memory/Disk/Network metrics collected in parallel (Task.WhenAll)
- Latest cached processes/services snapshot copied into SystemMetrics
- If heavy refresh interval elapsed (~8–10s), a background task updates the cache
- History arrays (last 50 values) are appended for sparkline/trend charts
- CurrentMetrics is updated on UI thread, notifying bound pages

### Threading and performance

- Reentrancy guard prevents overlapping updates
- Heavy refresh runs off-UI and is rate limited
- History capped to 50 samples to bound UI work
- Charts redraw only when history length or tail value changes

## Data model

SystemMetrics aggregates all runtime data:
- SystemInfo: machine, OS build, CPU topology, uptime (formatted)
- CpuMetrics: TotalUsage, CoreUsages[], FrequencyGHz, Status
- MemoryMetrics: Total/Available/Committed/Cached, UsagePercentage, Status, GB helpers
- DiskMetrics: ActivityPercentage, Read/Write speeds (bytes + MB/s), QueueLength
- NetworkMetrics: per-interface stats + TotalSent/Received Mbps, ActiveConnections, Status
- Processes: List<ProcessInfo> with CPU/memory/IO/network, threads/handles, health/priority, tree relations
- Services: List<ServiceInfo> with normalized status and ownership (via ProcessMonitor)
- Histories: CpuHistory, MemoryHistory, DiskHistory, NetworkHistory (MaxHistorySamples = 50)

### Class diagram (Mermaid)

```mermaid
classDiagram
  class SystemMetrics {
    +SystemInfo SystemInfo
    +CpuMetrics Cpu
    +MemoryMetrics Memory
    +DiskMetrics Disk
    +NetworkMetrics Network
    +List~ProcessInfo~ Processes
    +List~ServiceInfo~ Services
    +int TotalThreads
    +int TotalHandles
    +DateTime Timestamp
    +List~double~ CpuHistory
    +List~double~ MemoryHistory
    +List~double~ DiskHistory
    +List~double~ NetworkHistory
    +const int MaxHistorySamples
    +AddCpuSample(double)
    +AddMemorySample(double)
    +AddDiskSample(double)
    +AddNetworkSample(double)
  }
  class CpuMetrics {
    +double TotalUsage
    +List~double~ CoreUsages
    +double FrequencyGHz
    +int CoreCount
    +int LogicalProcessorCount
    +double? Temperature
    +DateTime Timestamp
    +string Status
  }
  class MemoryMetrics {
    +ulong TotalPhysicalBytes
    +ulong AvailablePhysicalBytes
    +ulong UsedPhysicalBytes
    +double UsagePercentage
    +ulong TotalVirtualBytes
    +ulong AvailableVirtualBytes
    +ulong CachedBytes
    +ulong CommittedBytes
    +ulong CommitLimitBytes
    +ulong PagedPoolBytes
    +ulong NonPagedPoolBytes
    +DateTime Timestamp
    +string Status
    +double TotalPhysicalGB
    +double UsedPhysicalGB
    +double AvailablePhysicalGB
  }
  class DiskMetrics {
    +double ActivityPercentage
    +long ReadBytesPerSecond
    +long WriteBytesPerSecond
    +double ReadMBPerSecond
    +double WriteMBPerSecond
    +double QueueLength
    +double ResponseTimeMs
    +DateTime Timestamp
    +string Status
  }
  class NetworkMetrics {
    +List~NetworkInterfaceInfo~ Interfaces
    +long TotalBytesSentPerSecond
    +long TotalBytesReceivedPerSecond
    +double BandwidthUsagePercentage
    +double TotalSentMbps
    +double TotalReceivedMbps
    +double TotalMbps
    +int ActiveConnections
    +DateTime Timestamp
    +string Status
  }
  class ProcessInfo {
    +int ProcessId
    +string Name
    +string ExecutablePath
    +double CpuPercentage
    +long MemoryBytes
    +double MemoryMB
    +double MemoryPercentage
    +int ThreadCount
    +int HandleCount
    +string Priority
    +string Status
    +string UserName
    +DateTime StartTime
    +TimeSpan TotalProcessorTime
    +string Health
    +string HealthReason
    +bool IsSystemProcess
    +List~ServiceInfo~ HostedServices
    +string ServiceSummary
    +List~ProcessInfo~ ChildProcesses
    +int? ParentProcessId
    +string Description
    +double DiskReadBytesPerSecond
    +double DiskWriteBytesPerSecond
    +double NetworkBytesPerSecond
    +DateTime Timestamp
    +string HealthColor
    +string PriorityColor
  }
  class ServiceInfo {
    +string Name
    +string DisplayName
    +string Status
    +string StartType
    +int ProcessId
    +DateTime? InstallDate
    +string ExecutablePath
    +string StatusNormalized
  }
  SystemMetrics --> CpuMetrics
  SystemMetrics --> MemoryMetrics
  SystemMetrics --> DiskMetrics
  SystemMetrics --> NetworkMetrics
  SystemMetrics --> ProcessInfo
  SystemMetrics --> ServiceInfo
```

## UI architecture

Pages bind to SystemMonitoringService.CurrentMetrics and update visual elements:
- OverviewPage: metric cards, combined charts (CPU/Memory/Disk/Network), per-core panel, memory breakdown
- ProcessesPage: table with search, multi-column sort, pagination controls (50/100/200), action buttons
- SettingsPage: refresh interval selector (styled ComboBox), thresholds

UI update strategy
- Code-behind checks ShouldRedrawChart before painting canvases
- Cached SolidColorBrush instances avoid allocations in hot paths
- DispatcherQueue marshals property changes to the UI thread

## Operations

Build
```powershell
dotnet build SystemResourceMonitor.csproj
```

Run
```powershell
./run.ps1
```

Package (example)
```powershell
./create_package.bat
```


---


