using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using Microsoft.UI;
using Windows.UI;
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Linq;
using Windows.Foundation;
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

            // Disk Activity
            DiskActivityValue.Text = $"{metrics.Disk.ActivityPercentage:F1}%";
            DiskReadSpeed.Text = $"{metrics.Disk.ReadMBPerSecond:F1} MB/s";
            DiskWriteSpeed.Text = $"{metrics.Disk.WriteMBPerSecond:F1} MB/s";

            // Network Activity
            double totalNetworkMbps = metrics.Network.TotalMbps;
            NetworkActivityValue.Text = $"{totalNetworkMbps:F1} Mbps";
            NetworkSendRate.Text = $"{metrics.Network.TotalSentMbps:F1} Mbps";
            NetworkReceiveRate.Text = $"{metrics.Network.TotalReceivedMbps:F1} Mbps";

            // Draw charts
            DrawSparkline(CpuChart, metrics.CpuHistory, Color.FromArgb(255, 59, 130, 246));
            DrawSparkline(MemoryChart, metrics.MemoryHistory, Color.FromArgb(255, 16, 185, 129));
            DrawSparkline(DiskChart, metrics.DiskHistory, Color.FromArgb(255, 245, 158, 11));
            DrawSparkline(NetworkChart, metrics.NetworkHistory, Color.FromArgb(255, 139, 92, 246));
        }

        private void DrawSparkline(Canvas canvas, List<double> data, Color lineColor)
        {
            if (data == null || data.Count < 2) return;

            canvas.Children.Clear();

            double width = canvas.ActualWidth;
            double height = canvas.ActualHeight;

            if (width == 0) width = 250;
            if (height == 0) height = 200;

            double maxValue = data.Max();
            double minValue = data.Min();
            double range = maxValue - minValue;
            if (range == 0) range = 1;

            double xStep = width / (data.Count - 1);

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

            fillPoints.Add(new Point(width, height));
            fillPoints.Add(new Point(0, height));

            var fillPolygon = new Polygon
            {
                Points = fillPoints,
                Fill = gradientBrush
            };
            canvas.Children.Add(fillPolygon);

            var polyline = new Polyline
            {
                Points = linePoints,
                Stroke = new SolidColorBrush(lineColor),
                StrokeThickness = 2
            };
            canvas.Children.Add(polyline);
        }
    }
}
