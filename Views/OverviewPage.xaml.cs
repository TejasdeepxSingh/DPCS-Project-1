using Microsoft.UI;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using Windows.Foundation;
using Windows.UI;
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Linq;
using SystemResourceMonitor.Services;

namespace SystemResourceMonitor.Views
{
    public partial class OverviewPage : Page
    {
        private SystemMonitoringService? _monitoringService;

        public OverviewPage()
        {
            this.InitializeComponent();
            this.Loaded += OverviewPage_Loaded;
            this.Unloaded += OverviewPage_Unloaded;
        }

        private void OverviewPage_Loaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
        {
            // Get the monitoring service
            _monitoringService = App.MonitoringService;
            
            if (_monitoringService != null)
            {
                // Subscribe to property changes
                _monitoringService.PropertyChanged += MonitoringService_PropertyChanged;
                
                // Initial update - ensure it runs on UI thread
                DispatcherQueue.TryEnqueue(() => UpdateUI());
            }
        }

        private void OverviewPage_Unloaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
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
            try
            {
                if (_monitoringService?.CurrentMetrics == null)
                {
                    System.Diagnostics.Debug.WriteLine("OverviewPage: CurrentMetrics is null");
                    return;
                }

                var metrics = _monitoringService.CurrentMetrics;
                System.Diagnostics.Debug.WriteLine($"OverviewPage: Updating UI - CPU: {metrics.Cpu.TotalUsage:F1}%");

                // Update CPU card
                CpuValue.Text = $"{metrics.Cpu.TotalUsage:F1}%";
                CpuStatus.Text = metrics.Cpu.Status;
                UpdateStatusBadge(CpuStatusBorder, CpuStatus, metrics.Cpu.Status);
                CpuProgressBar.Value = metrics.Cpu.TotalUsage;
                CpuProcessCount.Text = $"{metrics.TotalProcesses} processes";
                CpuThreadCount.Text = $"{metrics.TotalThreads} threads";
                
                // Update Memory card
                MemoryValue.Text = $"{metrics.Memory.UsedPhysicalGB:F1} GB";
                MemoryStatus.Text = metrics.Memory.Status;
                UpdateStatusBadge(MemoryStatusBorder, MemoryStatus, metrics.Memory.Status);
                MemoryProgressBar.Value = metrics.Memory.UsagePercentage;
                MemoryFree.Text = $"{metrics.Memory.AvailablePhysicalGB:F1} GB free";
                MemoryTotal.Text = $"{metrics.Memory.TotalPhysicalGB:F1} GB total";
                
                // Update Disk card
                DiskValue.Text = $"{metrics.Disk.ActivityPercentage:F1}%";
                DiskStatus.Text = metrics.Disk.Status;
                UpdateStatusBadge(DiskStatusBorder, DiskStatus, metrics.Disk.Status);
                DiskProgressBar.Value = metrics.Disk.ActivityPercentage;
                DiskReadSpeed.Text = $"R: {metrics.Disk.ReadMBPerSecond:F1} MB/s";
                DiskWriteSpeed.Text = $"W: {metrics.Disk.WriteMBPerSecond:F1} MB/s";
                
                // Update Network card
                NetworkValue.Text = $"{metrics.Network.TotalMbps:F1} Mbps";
                NetworkStatus.Text = metrics.Network.Status;
                UpdateStatusBadge(NetworkStatusBorder, NetworkStatus, metrics.Network.Status);
                NetworkProgressBar.Value = metrics.Network.BandwidthUsagePercentage;
                NetworkDownload.Text = $"↓ {metrics.Network.TotalReceivedMbps:F1} Mbps";
                NetworkUpload.Text = $"↑ {metrics.Network.TotalSentMbps:F1} Mbps";

                // Update sparklines with real data
                DrawSparkline(CpuSparkline, metrics.CpuHistory, Color.FromArgb(255, 59, 130, 246)); // Blue
                DrawSparkline(MemorySparkline, metrics.MemoryHistory, Color.FromArgb(255, 16, 185, 129)); // Green
                DrawSparkline(DiskSparkline, metrics.DiskHistory, Color.FromArgb(255, 245, 158, 11)); // Orange
                DrawSparkline(NetworkSparkline, metrics.NetworkHistory, Color.FromArgb(255, 139, 92, 246)); // Purple

                // Update system info panel
                ComputerName.Text = metrics.SystemInfo.ComputerName;
                OsVersion.Text = metrics.SystemInfo.OperatingSystem;
                ProcessorInfo.Text = metrics.SystemInfo.ProcessorName;
                TotalMemoryInfo.Text = $"{metrics.SystemInfo.TotalMemoryGB:F1} GB";
                UptimeInfo.Text = metrics.SystemInfo.UptimeFormatted;

                // Update resource summary
                ProcessesCount.Text = metrics.TotalProcesses.ToString();
                ThreadsCount.Text = metrics.TotalThreads.ToString();
                HandlesCount.Text = metrics.TotalHandles.ToString("N0");
                CachedMemory.Text = $"{metrics.Memory.CachedBytes / (1024.0 * 1024.0 * 1024.0):F1} GB";
                DiskQueue.Text = metrics.Disk.QueueLength.ToString("F2");

                // Update performance stats
                CpuFrequency.Text = $"{metrics.Cpu.FrequencyGHz * 1000:F0} MHz";
                CommitCharge.Text = $"{metrics.Memory.CommittedBytes / (1024.0 * 1024.0 * 1024.0):F1} GB ";
                CommitLimit.Text = $"of {metrics.Memory.CommitLimitBytes / (1024.0 * 1024.0 * 1024.0):F1} GB";
                DiskActiveTime.Text = $"{metrics.Disk.ActivityPercentage:F1}%";
                NetworkBandwidth.Text = $"{metrics.Network.TotalMbps:F1} Mbps";
                ActiveConnections.Text = metrics.Network.ActiveConnections.ToString();
            }
            catch (Exception ex)
            {
                System.Diagnostics.Debug.WriteLine($"OverviewPage: Error updating UI - {ex.Message}");
            }
        }

        private void UpdateStatusBadge(Border border, TextBlock textBlock, string status)
        {
            switch (status)
            {
                case "Normal":
                    border.Background = new SolidColorBrush(Color.FromArgb(255, 230, 247, 237)); // #E6F7ED
                    textBlock.Foreground = new SolidColorBrush(Color.FromArgb(255, 16, 185, 129)); // #10B981
                    break;
                case "High":
                    border.Background = new SolidColorBrush(Color.FromArgb(255, 254, 243, 199)); // #FEF3C7
                    textBlock.Foreground = new SolidColorBrush(Color.FromArgb(255, 245, 158, 11)); // #F59E0B
                    break;
                case "Critical":
                    border.Background = new SolidColorBrush(Color.FromArgb(255, 254, 226, 226)); // #FEE2E2
                    textBlock.Foreground = new SolidColorBrush(Color.FromArgb(255, 239, 68, 68)); // #EF4444
                    break;
            }
        }

        private void DrawSparkline(Canvas canvas, List<double> data, Color lineColor)
        {
            if (canvas == null || !data.Any()) return;

            canvas.Children.Clear();

            double width = canvas.ActualWidth;
            double height = canvas.ActualHeight;

            // Use fallback dimensions if ActualWidth/Height is 0 (not yet rendered)
            if (width == 0) width = 250;
            if (height == 0) height = 60;

            double maxValue = data.Max();
            double minValue = data.Min();
            double range = maxValue - minValue;
            if (range == 0) range = 1; // Avoid division by zero

            double xStep = width / (data.Count - 1);

            // Create gradient fill
            var gradientStops = new GradientStopCollection
            {
                new GradientStop { Color = Color.FromArgb(60, lineColor.R, lineColor.G, lineColor.B), Offset = 0 },
                new GradientStop { Color = Color.FromArgb(0, lineColor.R, lineColor.G, lineColor.B), Offset = 1 }
            };

            var gradientBrush = new LinearGradientBrush
            {
                GradientStops = gradientStops,
                StartPoint = new Point(0, 0),
                EndPoint = new Point(0, 1)
            };

            // Create points for the line and polygon (for fill)
            var linePoints = new PointCollection();
            var fillPoints = new PointCollection();

            for (int i = 0; i < data.Count; i++)
            {
                double x = i * xStep;
                double normalizedValue = (data[i] - minValue) / range;
                double y = height - (normalizedValue * height);

                linePoints.Add(new Point(x, y));
                fillPoints.Add(new Point(x, y));
            }

            // Add bottom corners to complete the fill polygon
            fillPoints.Add(new Point(width, height));
            fillPoints.Add(new Point(0, height));

            // Draw fill
            var fillPolygon = new Polygon
            {
                Points = fillPoints,
                Fill = gradientBrush
            };
            canvas.Children.Add(fillPolygon);

            // Draw line
            var polyline = new Polyline
            {
                Points = linePoints,
                Stroke = new SolidColorBrush(lineColor),
                StrokeThickness = 2,
                StrokeLineJoin = PenLineJoin.Round
            };
            canvas.Children.Add(polyline);
        }
    }
}
