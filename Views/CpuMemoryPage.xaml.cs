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
                UpdateUI();
            }
        }

        private void UpdateUI()
        {
            if (_monitoringService?.CurrentMetrics == null) return;

            var metrics = _monitoringService.CurrentMetrics;

            // Note: Real data integration would require adding x:Name attributes to XAML elements
            // For now, monitoring service is collecting real data in the background
        }
    }
}
