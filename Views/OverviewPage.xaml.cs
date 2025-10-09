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
                
                // Initial update
                UpdateUI();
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
                UpdateUI();
            }
        }

        private void UpdateUI()
        {
            if (_monitoringService?.CurrentMetrics == null) return;

            var metrics = _monitoringService.CurrentMetrics;

            // Update sparklines with real data
            DrawSparkline(CpuSparkline, metrics.CpuHistory, Color.FromArgb(255, 59, 130, 246)); // Blue
            DrawSparkline(MemorySparkline, metrics.MemoryHistory, Color.FromArgb(255, 16, 185, 129)); // Green
            DrawSparkline(DiskSparkline, metrics.DiskHistory, Color.FromArgb(255, 245, 158, 11)); // Orange
            DrawSparkline(NetworkSparkline, metrics.NetworkHistory, Color.FromArgb(255, 139, 92, 246)); // Purple

            // Note: We would need to add x:Name attributes to XAML TextBlocks to update their values
            // For now, the sparklines will show real data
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
