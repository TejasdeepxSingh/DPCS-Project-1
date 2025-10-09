using Microsoft.UI.Xaml.Controls;
using System.ComponentModel;
using SystemResourceMonitor.Services;

namespace SystemResourceMonitor.Views
{
    public sealed partial class DiskNetworkPage : Page
    {
        private SystemMonitoringService? _monitoringService;

        public DiskNetworkPage()
        {
            this.InitializeComponent();
            this.Loaded += DiskNetworkPage_Loaded;
            this.Unloaded += DiskNetworkPage_Unloaded;
        }

        private void DiskNetworkPage_Loaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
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

        private void DiskNetworkPage_Unloaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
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

            // Disk Activity
            DiskActivityValue.Text = $"{metrics.Disk.ActivityPercentage:F1}%";
            DiskReadSpeed.Text = $"{metrics.Disk.ReadMBPerSecond:F1} MB/s";
            DiskWriteSpeed.Text = $"{metrics.Disk.WriteMBPerSecond:F1} MB/s";

            // Network Activity
            double totalNetworkMbps = metrics.Network.TotalMbps;
            NetworkActivityValue.Text = $"{totalNetworkMbps:F1} Mbps";
            NetworkSendRate.Text = $"{metrics.Network.TotalSentMbps:F1} Mbps";
            NetworkReceiveRate.Text = $"{metrics.Network.TotalReceivedMbps:F1} Mbps";
        }
    }
}
