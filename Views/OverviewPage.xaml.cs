using Microsoft.UI;
using Microsoft.UI.Xaml;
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
        private static readonly SolidColorBrush StatusNormalBackground = new(Color.FromArgb(255, 230, 247, 237));
        private static readonly SolidColorBrush StatusNormalForeground = new(Color.FromArgb(255, 16, 185, 129));
        private static readonly SolidColorBrush StatusHighBackground = new(Color.FromArgb(255, 254, 243, 199));
        private static readonly SolidColorBrush StatusHighForeground = new(Color.FromArgb(255, 245, 158, 11));
        private static readonly SolidColorBrush StatusCriticalBackground = new(Color.FromArgb(255, 254, 226, 226));
        private static readonly SolidColorBrush StatusCriticalForeground = new(Color.FromArgb(255, 239, 68, 68));
    private int _lastCpuHistoryCount = -1;
    private double _lastCpuLastValue;
    private int _lastMemoryHistoryCount = -1;
    private double _lastMemoryLastValue;
    private int _lastDiskHistoryCount = -1;
    private double _lastDiskLastValue;
    private int _lastNetworkHistoryCount = -1;
    private double _lastNetworkLastValue;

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

                // Update detailed CPU/Memory charts
                CpuUsageValue.Text = $"{metrics.Cpu.TotalUsage:F1}%";
                CpuSpeed.Text = $"{metrics.Cpu.FrequencyGHz:F2} GHz";
                CpuProcesses.Text = metrics.TotalProcesses.ToString();

                double usedMemoryGB = metrics.Memory.UsedPhysicalGB;
                double totalMemoryGB = metrics.Memory.TotalPhysicalGB;
                MemoryUsageValue.Text = $"{usedMemoryGB:F1} GB / {totalMemoryGB:F1} GB";
                MemoryAvailable.Text = $"{metrics.Memory.AvailablePhysicalGB:F1} GB";
                MemoryCached.Text = $"{metrics.Memory.CachedBytes / (1024.0 * 1024.0 * 1024.0):F1} GB";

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
                        coreUsageTextBlocks[i].Text = "N/A";
                        coreProgressBars[i].Value = 0;
                    }
                }

                double memoryUsagePercent = (metrics.Memory.UsedPhysicalBytes / (double)metrics.Memory.TotalPhysicalBytes) * 100;
                double availablePercent = (metrics.Memory.AvailablePhysicalBytes / (double)metrics.Memory.TotalPhysicalBytes) * 100;
                double cachedPercent = (metrics.Memory.CachedBytes / (double)metrics.Memory.TotalPhysicalBytes) * 100;

                MemoryInUse.Text = $"{usedMemoryGB:F1} GB";
                MemoryInUseProgressBar.Value = memoryUsagePercent;

                MemoryAvailableValue.Text = $"{metrics.Memory.AvailablePhysicalGB:F1} GB";
                MemoryAvailableProgressBar.Value = availablePercent;

                MemoryCachedValue.Text = $"{metrics.Memory.CachedBytes / (1024.0 * 1024.0 * 1024.0):F1} GB";
                MemoryCachedProgressBar.Value = cachedPercent;

                DiskActivityValue.Text = $"{metrics.Disk.ActivityPercentage:F1}%";
                DiskReadSpeedDetail.Text = $"{metrics.Disk.ReadMBPerSecond:F1} MB/s";
                DiskWriteSpeedDetail.Text = $"{metrics.Disk.WriteMBPerSecond:F1} MB/s";

                NetworkActivityValue.Text = $"{metrics.Network.TotalMbps:F1} Mbps";
                NetworkSendRate.Text = $"{metrics.Network.TotalSentMbps:F1} Mbps";
                NetworkReceiveRate.Text = $"{metrics.Network.TotalReceivedMbps:F1} Mbps";

                if (ShouldRedrawChart(metrics.CpuHistory, ref _lastCpuHistoryCount, ref _lastCpuLastValue))
                {
                    DrawSparkline(CpuChart, metrics.CpuHistory, Color.FromArgb(255, 59, 130, 246));
                }

                if (ShouldRedrawChart(metrics.MemoryHistory, ref _lastMemoryHistoryCount, ref _lastMemoryLastValue))
                {
                    DrawSparkline(MemoryChart, metrics.MemoryHistory, Color.FromArgb(255, 16, 185, 129));
                }

                if (ShouldRedrawChart(metrics.DiskHistory, ref _lastDiskHistoryCount, ref _lastDiskLastValue))
                {
                    DrawSparkline(DiskChart, metrics.DiskHistory, Color.FromArgb(255, 245, 158, 11));
                }

                if (ShouldRedrawChart(metrics.NetworkHistory, ref _lastNetworkHistoryCount, ref _lastNetworkLastValue))
                {
                    DrawSparkline(NetworkChart, metrics.NetworkHistory, Color.FromArgb(255, 139, 92, 246));
                }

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
                    border.Background = StatusNormalBackground;
                    textBlock.Foreground = StatusNormalForeground;
                    break;
                case "High":
                    border.Background = StatusHighBackground;
                    textBlock.Foreground = StatusHighForeground;
                    break;
                case "Critical":
                    border.Background = StatusCriticalBackground;
                    textBlock.Foreground = StatusCriticalForeground;
                    break;
            }
        }

        private static bool ShouldRedrawChart(List<double> data, ref int lastCount, ref double lastTail)
        {
            if (data == null)
            {
                lastCount = 0;
                lastTail = 0;
                return false;
            }

            if (data.Count < 2)
            {
                lastCount = data.Count;
                lastTail = data.Count > 0 ? data[^1] : 0;
                return false;
            }

            double latest = data[^1];
            if (data.Count != lastCount || Math.Abs(latest - lastTail) > 0.01)
            {
                lastCount = data.Count;
                lastTail = latest;
                return true;
            }

            return false;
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
            if (range == 0) range = 1; // Avoid division by zero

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
                StrokeThickness = 2,
                StrokeLineJoin = PenLineJoin.Round
            };
            canvas.Children.Add(polyline);
        }
    }
}
