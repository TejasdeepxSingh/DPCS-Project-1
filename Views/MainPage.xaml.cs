using Microsoft.UI;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Media;

namespace SystemResourceMonitor.Views
{
    public sealed partial class MainPage : Page
    {
        private readonly SolidColorBrush _activeColor = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 59, 130, 246)); // #3B82F6
        private readonly SolidColorBrush _inactiveColor = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 113, 128, 150)); // #718096
        private readonly SolidColorBrush _transparentBrush = new SolidColorBrush(Colors.Transparent);
    private System.Threading.Timer? _alertHideTimer;

        public MainPage()
        {
            this.InitializeComponent();
            this.Loaded += MainPage_Loaded;
            this.Unloaded += MainPage_Unloaded;
        }

        private void MainPage_Loaded(object sender, RoutedEventArgs e)
        {
            // Navigate to Overview page by default
            ContentFrame.Navigate(typeof(OverviewPage));

            // Subscribe to alerts if service is ready
            var svc = App.MonitoringService;
            if (svc != null)
            {
                svc.AlertRaised += MonitoringService_AlertRaised;
            }
        }

        private void MainPage_Unloaded(object sender, RoutedEventArgs e)
        {
            var svc = App.MonitoringService;
            if (svc != null)
            {
                svc.AlertRaised -= MonitoringService_AlertRaised;
            }
            _alertHideTimer?.Dispose();
            _alertHideTimer = null;
        }

        private void MonitoringService_AlertRaised(object? sender, string e)
        {
            // Ensure UI thread
            DispatcherQueue.TryEnqueue(() =>
            {
                AlertBar.Message = e;
                AlertBar.Severity = InfoBarSeverity.Warning;
                AlertBar.IsOpen = true;

                _alertHideTimer?.Dispose();
                _alertHideTimer = new System.Threading.Timer(_ =>
                {
                    DispatcherQueue.TryEnqueue(() => AlertBar.IsOpen = false);
                }, null, TimeSpan.FromSeconds(5), System.Threading.Timeout.InfiniteTimeSpan);
            });
        }

        private void OverviewTab_Click(object sender, PointerRoutedEventArgs e)
        {
            ContentFrame.Navigate(typeof(OverviewPage));
            SetActiveTab(OverviewTabBorder, OverviewTabIcon, OverviewTabText);
        }

        private void CpuMemoryTab_Click(object sender, PointerRoutedEventArgs e)
        {
            ContentFrame.Navigate(typeof(CpuMemoryPage));
            SetActiveTab(CpuMemoryTabBorder, CpuMemoryTabIcon, CpuMemoryTabText);
        }

        private void ProcessesTab_Click(object sender, PointerRoutedEventArgs e)
        {
            ContentFrame.Navigate(typeof(ProcessesPage));
            SetActiveTab(ProcessesTabBorder, ProcessesTabIcon, ProcessesTabText);
        }

        private void SettingsButton_Click(object sender, RoutedEventArgs e)
        {
            ContentFrame.Navigate(typeof(SettingsPage));
            ResetAllTabs();
        }

        private void SetActiveTab(Border activeBorder, FontIcon activeIcon, TextBlock activeText)
        {
            // Reset all tabs first
            ResetAllTabs();

            // Set active tab styling
            activeBorder.BorderBrush = _activeColor;
            activeIcon.Foreground = _activeColor;
            activeText.Foreground = _activeColor;
            activeText.FontWeight = Microsoft.UI.Text.FontWeights.SemiBold;
        }

        private void ResetAllTabs()
        {
            // Overview Tab
            OverviewTabBorder.BorderBrush = _transparentBrush;
            OverviewTabIcon.Foreground = _inactiveColor;
            OverviewTabText.Foreground = _inactiveColor;
            OverviewTabText.FontWeight = Microsoft.UI.Text.FontWeights.Normal;

            // CPU & Memory Tab
            CpuMemoryTabBorder.BorderBrush = _transparentBrush;
            CpuMemoryTabIcon.Foreground = _inactiveColor;
            CpuMemoryTabText.Foreground = _inactiveColor;
            CpuMemoryTabText.FontWeight = Microsoft.UI.Text.FontWeights.Normal;

            // Processes Tab
            ProcessesTabBorder.BorderBrush = _transparentBrush;
            ProcessesTabIcon.Foreground = _inactiveColor;
            ProcessesTabText.Foreground = _inactiveColor;
            ProcessesTabText.FontWeight = Microsoft.UI.Text.FontWeights.Normal;
        }
    }
}
