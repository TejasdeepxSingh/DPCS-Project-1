using Microsoft.UI.Xaml.Controls;
using System.ComponentModel;
using SystemResourceMonitor.Services;

namespace SystemResourceMonitor.Views
{
    public sealed partial class ProcessesPage : Page
    {
        private SystemMonitoringService? _monitoringService;

        public ProcessesPage()
        {
            this.InitializeComponent();
            this.Loaded += ProcessesPage_Loaded;
            this.Unloaded += ProcessesPage_Unloaded;
        }

        private void ProcessesPage_Loaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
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

        private void ProcessesPage_Unloaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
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
