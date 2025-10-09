using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml;
using System;
using System.ComponentModel;
using SystemResourceMonitor.Services;

namespace SystemResourceMonitor.Views
{
    public sealed partial class CpuMemoryPage : Page
    {
        private SystemMonitoringService? _monitoringService;

        public CpuMemoryPage()
        {
            this.InitializeComponent();
            this.Loaded += CpuMemoryPage_Loaded;
            this.Unloaded += CpuMemoryPage_Unloaded;
        }

        private void CpuMemoryPage_Loaded(object sender, RoutedEventArgs e)
        {
            // Get the monitoring service
            _monitoringService = App.MonitoringService;
            
            if (_monitoringService != null)
            {
                // Subscribe to property changes
                _monitoringService.PropertyChanged += MonitoringService_PropertyChanged;
                
                // Initial update
                UpdateUI();
            }
        }

        private void CpuMemoryPage_Unloaded(object sender, RoutedEventArgs e)
        {
            // Unsubscribe when page is unloaded
            if (_monitoringService != null)
            {
                _monitoringService.PropertyChanged -= MonitoringService_PropertyChanged;
            }
        }

        private void MonitoringService_PropertyChanged(object? sender, PropertyChangedEventArgs e)
        {
            if (e.PropertyName == nameof(SystemMonitoringService.CurrentMetrics))
            {
                DispatcherQueue.TryEnqueue(() => UpdateUI());
            }
        }

        private void UpdateUI()
        {
            if (_monitoringService?.CurrentMetrics == null) return;

            var metrics = _monitoringService.CurrentMetrics;

            // CPU Usage Chart
            CpuUsageValue.Text = $"{metrics.Cpu.TotalUsage:F1}%";
            CpuSpeed.Text = $"{metrics.Cpu.FrequencyGHz:F2} GHz";
            CpuProcesses.Text = metrics.TotalProcesses.ToString();

            // Memory Usage Chart
            double usedMemoryGB = metrics.Memory.UsedPhysicalGB;
            double totalMemoryGB = metrics.Memory.TotalPhysicalGB;
            MemoryUsageValue.Text = $"{usedMemoryGB:F1} GB / {totalMemoryGB:F1} GB";
            MemoryAvailable.Text = $"{metrics.Memory.AvailablePhysicalGB:F1} GB";
            MemoryCached.Text = $"{metrics.Memory.CachedBytes / (1024.0 * 1024.0 * 1024.0):F1} GB";

            // Per-Core CPU Usage (handle variable number of cores)
            var coreUsageTextBlocks = new[] { Core0Usage, Core1Usage, Core2Usage, Core3Usage, 
                                               Core4Usage, Core5Usage, Core6Usage, Core7Usage };
            var coreProgressBars = new[] { Core0ProgressBar, Core1ProgressBar, Core2ProgressBar, Core3ProgressBar,
                                           Core4ProgressBar, Core5ProgressBar, Core6ProgressBar, Core7ProgressBar };

            for (int i = 0; i < coreUsageTextBlocks.Length; i++)
            {
                if (i < metrics.Cpu.CoreUsages.Count)
                {
                    double coreUsage = metrics.Cpu.CoreUsages[i];
                    coreUsageTextBlocks[i].Text = $"{coreUsage:F0}%";
                    coreProgressBars[i].Value = coreUsage;
                }
                else
                {
                    // Hide cores that don't exist on this system
                    coreUsageTextBlocks[i].Text = "N/A";
                    coreProgressBars[i].Value = 0;
                }
            }

            // Memory Breakdown
            double memoryUsagePercent = (metrics.Memory.UsedPhysicalBytes / (double)metrics.Memory.TotalPhysicalBytes) * 100;
            double availablePercent = (metrics.Memory.AvailablePhysicalBytes / (double)metrics.Memory.TotalPhysicalBytes) * 100;
            double cachedPercent = (metrics.Memory.CachedBytes / (double)metrics.Memory.TotalPhysicalBytes) * 100;

            MemoryInUse.Text = $"{usedMemoryGB:F1} GB";
            MemoryInUseProgressBar.Value = memoryUsagePercent;

            MemoryAvailableValue.Text = $"{metrics.Memory.AvailablePhysicalGB:F1} GB";
            MemoryAvailableProgressBar.Value = availablePercent;

            MemoryCachedValue.Text = $"{metrics.Memory.CachedBytes / (1024.0 * 1024.0 * 1024.0):F1} GB";
            MemoryCachedProgressBar.Value = cachedPercent;
        }
    }
}
