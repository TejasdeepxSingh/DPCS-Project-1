using Microsoft.UI;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using Windows.Foundation;
using Windows.UI;
using System;
using System.Collections.Generic;
using System.Linq;

namespace SystemResourceMonitor.Views
{
    /// <summary>
    /// Overview page displaying system resource metrics with sparkline charts
    /// </summary>
    public partial class MainPage : Page
    {
        private Random _random = new Random();
        private List<double> _cpuData = new List<double>();
        private List<double> _memoryData = new List<double>();
        private List<double> _diskData = new List<double>();
        private List<double> _networkData = new List<double>();

        public MainPage()
        {
            this.InitializeComponent();
            this.Loaded += MainPage_Loaded;
        }

        private void MainPage_Loaded(object sender, Microsoft.UI.Xaml.RoutedEventArgs e)
        {
            // Initialize mock data
            InitializeMockData();
            
            // Draw sparkline charts
            DrawSparkline(CpuSparkline, _cpuData, Color.FromArgb(255, 59, 130, 246)); // Blue
            DrawSparkline(MemorySparkline, _memoryData, Color.FromArgb(255, 16, 185, 129)); // Green
            DrawSparkline(DiskSparkline, _diskData, Color.FromArgb(255, 245, 158, 11)); // Orange
            DrawSparkline(NetworkSparkline, _networkData, Color.FromArgb(255, 139, 92, 246)); // Purple
        }

        private void InitializeMockData()
        {
            // Generate 50 mock data points for each metric
            for (int i = 0; i < 50; i++)
            {
                _cpuData.Add(10 + _random.NextDouble() * 15); // 10-25% range
                _memoryData.Add(35 + _random.NextDouble() * 10); // 35-45% range
                _diskData.Add(15 + _random.NextDouble() * 20); // 15-35% range
                _networkData.Add(2 + _random.NextDouble() * 8); // 2-10% range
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

