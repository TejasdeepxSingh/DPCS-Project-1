# System Resource Monitor — Architecture Deep Dive

This document supports the README by providing a deeper explanation of architectural choices, threading, and data flows.

- Core service: `SystemMonitoringService`
- Monitors: `CpuMonitor`, `MemoryMonitor`, `DiskMonitor`, `NetworkMonitor`, `ProcessMonitor`, `SystemInfoGatherer`
- Models: `SystemMetrics` (aggregate), `CpuMetrics`, `MemoryMetrics`, `DiskMetrics`, `NetworkMetrics`, `ProcessInfo`, `ServiceInfo`, `SystemInfo`
- UI: WinUI 3 pages (`OverviewPage`, `ProcessesPage`, `SettingsPage`) with code-behind updating XAML controls

## Update pipeline

1. Periodic timer (default 2s) triggers `UpdateMetricsAsync`
2. Lightweight metrics gathered in parallel (CPU, Memory, Disk, Network)
3. Heavy refresh (process/services) runs in the background every ~10s using a cached snapshot
4. Aggregated `SystemMetrics` is published to the UI thread via `DispatcherQueue`
5. Pages listen to `PropertyChanged` on the service and update the UI

## Concurrency & performance

- Reentrancy guard prevents overlapping updates
- History arrays kept to `MaxHistorySamples = 50`
- Adaptive heavy refresh interval aligns to 4x the current update interval (min 8s)
- UI draws charts only when new data arrives or the tail changes

## Error handling & resilience

- Try/catch around each external call; errors logged to `Debug.WriteLine`
- Alerts raised with 30s cooldown thresholds for CPU and Memory
- Service can be started/stopped safely; Dispose cleans up monitors and timers
