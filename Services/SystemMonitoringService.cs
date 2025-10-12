using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Threading;
using System.Threading.Tasks;
using Microsoft.UI.Dispatching;
using SystemResourceMonitor.Core;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Services
{
    /// <summary>
    /// Main service that aggregates all monitoring data and provides it to the UI
    /// </summary>
    public class SystemMonitoringService : INotifyPropertyChanged, IDisposable
    {
        // Core monitors
        private readonly CpuMonitor _cpuMonitor;
        private readonly MemoryMonitor _memoryMonitor;
        private readonly DiskMonitor _diskMonitor;
        private readonly NetworkMonitor _networkMonitor;
        private readonly ProcessMonitor _processMonitor;
        private readonly SystemInfoGatherer _systemInfoGatherer;

        // Timer for periodic updates
    private Timer? _updateTimer;
    private int _updating = 0; // reentrancy guard
    private DateTime _lastHeavyUpdate = DateTime.MinValue;
        private bool _isRunning = false;
    private TimeSpan _updateInterval = TimeSpan.FromSeconds(2);
        private readonly DispatcherQueue? _dispatcherQueue;

        // Current metrics
        private SystemMetrics _currentMetrics;
        private bool _disposed = false;

    // Simple alert mechanism
    public event EventHandler<string>? AlertRaised;
    private DateTime _lastCpuAlert = DateTime.MinValue;
    private DateTime _lastMemAlert = DateTime.MinValue;

        public event PropertyChangedEventHandler? PropertyChanged;

        /// <summary>
        /// Gets the current system metrics
        /// </summary>
        public SystemMetrics CurrentMetrics
        {
            get => _currentMetrics;
            private set
            {
                _currentMetrics = value;
                OnPropertyChanged();
            }
        }

        /// <summary>
        /// Gets whether the service is currently running
        /// </summary>
        public bool IsRunning
        {
            get => _isRunning;
            private set
            {
                _isRunning = value;
                OnPropertyChanged();
            }
        }

        /// <summary>
        /// Gets or sets the update interval
        /// </summary>
        public TimeSpan UpdateInterval
        {
            get => _updateInterval;
            set
            {
                if (_updateInterval != value)
                {
                    _updateInterval = value;
                    OnPropertyChanged();
                    
                    // Restart timer with new interval if running
                    if (IsRunning)
                    {
                        Stop();
                        Start();
                    }
                }
            }
        }

        public SystemMonitoringService(DispatcherQueue? dispatcherQueue = null)
        {
            _dispatcherQueue = dispatcherQueue;
            _currentMetrics = new SystemMetrics();

            // Initialize monitors
            _cpuMonitor = new CpuMonitor();
            _memoryMonitor = new MemoryMonitor();
            _diskMonitor = new DiskMonitor();
            _networkMonitor = new NetworkMonitor();
            _processMonitor = new ProcessMonitor();
            _systemInfoGatherer = new SystemInfoGatherer();
        }

        /// <summary>
        /// Start monitoring with periodic updates
        /// </summary>
        public async void Start()
        {
            if (IsRunning)
                return;

            IsRunning = true;

            // Get initial system info (doesn't change frequently)
            try
            {
                _currentMetrics.SystemInfo = await _systemInfoGatherer.GetSystemInfoAsync();
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error getting system info: {ex.Message}");
            }

            // Perform initial update
            await UpdateMetricsAsync();

            // Start periodic timer
            _updateTimer = new Timer(async _ => await UpdateMetricsAsync(), null, _updateInterval, _updateInterval);
        }

        /// <summary>
        /// Stop monitoring
        /// </summary>
        public void Stop()
        {
            IsRunning = false;
            _updateTimer?.Dispose();
            _updateTimer = null;
        }

        /// <summary>
        /// Manually update all metrics
        /// </summary>
        public async Task UpdateMetricsAsync()
        {
            try
            {
                if (Interlocked.Exchange(ref _updating, 1) == 1) return; // prevent overlap
                var metrics = new SystemMetrics
                {
                    SystemInfo = _currentMetrics.SystemInfo,
                    Timestamp = DateTime.Now
                };

                // Gather all metrics in parallel for better performance
                var cpuTask = _cpuMonitor.GetMetricsAsync();
                var memoryTask = _memoryMonitor.GetMetricsAsync();
                var diskTask = _diskMonitor.GetMetricsAsync();
                var networkTask = _networkMonitor.GetMetricsAsync();

                // Run heavy process/service enumeration less frequently (e.g., every 3 updates)
                bool doHeavy = (DateTime.Now - _lastHeavyUpdate) >= TimeSpan.FromSeconds(Math.Max(3, _updateInterval.TotalSeconds * 3));
                Task<System.Collections.Generic.List<SystemResourceMonitor.Models.ProcessInfo>>? processesTask = null;
                if (doHeavy)
                {
                    _lastHeavyUpdate = DateTime.Now;
                    processesTask = _processMonitor.GetProcessesAsync();
                }

                await Task.WhenAll(cpuTask, memoryTask, diskTask, networkTask, processesTask ?? Task.CompletedTask);

                metrics.Cpu = cpuTask.Result;
                metrics.Memory = memoryTask.Result;
                metrics.Disk = diskTask.Result;
                metrics.Network = networkTask.Result;
                if (processesTask != null)
                {
                    metrics.Processes = processesTask.Result;
                    metrics.Services = _processMonitor.LastServices.ToList();
                    metrics.TotalThreads = metrics.Processes.Sum(p => p.ThreadCount);
                    metrics.TotalHandles = metrics.Processes.Sum(p => p.HandleCount);
                }
                else
                {
                    // keep previous process/services/aggregates
                    metrics.Processes = _currentMetrics.Processes;
                    metrics.Services = _currentMetrics.Services;
                    metrics.TotalThreads = _currentMetrics.TotalThreads;
                    metrics.TotalHandles = _currentMetrics.TotalHandles;
                }

                // Update history for sparklines
                metrics.CpuHistory = _currentMetrics.CpuHistory;
                metrics.MemoryHistory = _currentMetrics.MemoryHistory;
                metrics.DiskHistory = _currentMetrics.DiskHistory;
                metrics.NetworkHistory = _currentMetrics.NetworkHistory;

                metrics.AddCpuSample(metrics.Cpu.TotalUsage);
                metrics.AddMemorySample(metrics.Memory.UsagePercentage);
                metrics.AddDiskSample(metrics.Disk.ActivityPercentage);
                metrics.AddNetworkSample(metrics.Network.BandwidthUsagePercentage);

                // Check thresholds and raise alerts with 30s cooldown
                TryRaiseAlerts(metrics);

                // Update current metrics on UI thread
                if (_dispatcherQueue != null)
                {
                    _dispatcherQueue.TryEnqueue(() => CurrentMetrics = metrics);
                }
                else
                {
                    CurrentMetrics = metrics;
                }
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error updating metrics: {ex.Message}");
            }
            finally
            {
                Interlocked.Exchange(ref _updating, 0);
            }
        }

        private void TryRaiseAlerts(SystemMetrics metrics)
        {
            try
            {
                var settings = App.Settings; // global
                var now = DateTime.Now;
                if (metrics.Cpu.TotalUsage >= settings.CpuAlertThreshold && (now - _lastCpuAlert).TotalSeconds > 30)
                {
                    _lastCpuAlert = now;
                    AlertRaised?.Invoke(this, $"High CPU usage: {metrics.Cpu.TotalUsage:F0}% (threshold {settings.CpuAlertThreshold}%)");
                }
                if (metrics.Memory.UsagePercentage >= settings.MemoryAlertThreshold && (now - _lastMemAlert).TotalSeconds > 30)
                {
                    _lastMemAlert = now;
                    AlertRaised?.Invoke(this, $"High Memory usage: {metrics.Memory.UsagePercentage:F0}% (threshold {settings.MemoryAlertThreshold}%)");
                }
            }
            catch { }
        }

        /// <summary>
        /// Get top processes by CPU usage
        /// </summary>
        public async Task<System.Collections.Generic.List<ProcessInfo>> GetTopCpuProcessesAsync(int count = 10)
        {
            return await _processMonitor.GetTopProcessesByCpuAsync(count);
        }

        /// <summary>
        /// Get top processes by memory usage
        /// </summary>
        public async Task<System.Collections.Generic.List<ProcessInfo>> GetTopMemoryProcessesAsync(int count = 10)
        {
            return await _processMonitor.GetTopProcessesByMemoryAsync(count);
        }

        /// <summary>
        /// Refresh system information
        /// </summary>
        public async Task RefreshSystemInfoAsync()
        {
            try
            {
                _currentMetrics.SystemInfo = await _systemInfoGatherer.GetSystemInfoAsync();
                OnPropertyChanged(nameof(CurrentMetrics));
            }
            catch (Exception ex)
            {
                Debug.WriteLine($"Error refreshing system info: {ex.Message}");
            }
        }

        protected void OnPropertyChanged([CallerMemberName] string? propertyName = null)
        {
            PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
        }

        public void Dispose()
        {
            if (_disposed)
                return;

            Stop();
            _cpuMonitor?.Dispose();
            _diskMonitor?.Dispose();

            _disposed = true;
            GC.SuppressFinalize(this);
        }
    }
}
