using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using Microsoft.UI;
using System;
using System.ComponentModel;
using System.Linq;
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
                DispatcherQueue.TryEnqueue(() => UpdateUI());
            }
        }

        private void UpdateUI()
        {
            if (_monitoringService?.CurrentMetrics == null) return;

            var metrics = _monitoringService.CurrentMetrics;

            // Clear existing process rows
            ProcessRowsContainer.Children.Clear();

            // Get top 20 processes by CPU usage
            var topProcesses = metrics.Processes
                .OrderByDescending(p => p.CpuPercentage)
                .Take(20)
                .ToList();

            // Create process rows dynamically
            foreach (var process in topProcesses)
            {
                var border = new Border
                {
                    Background = new SolidColorBrush(Colors.White),
                    BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 226, 232, 240)),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(8),
                    Padding = new Thickness(16, 12, 16, 12)
                };

                var grid = new Grid();
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(70) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(2, GridUnitType.Star) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(90) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(110) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(110) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(100) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(110) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(90) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(120) });
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(60) });

                // PID
                var pidText = new TextBlock
                {
                    Text = process.ProcessId.ToString(),
                    FontSize = 14,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 245, 158, 11)),
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(pidText, 0);
                grid.Children.Add(pidText);

                // Process Name
                var nameText = new TextBlock
                {
                    Text = process.Name,
                    FontSize = 14,
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 45, 55, 72)),
                    VerticalAlignment = VerticalAlignment.Center,
                    TextTrimming = TextTrimming.CharacterEllipsis
                };
                Grid.SetColumn(nameText, 1);
                grid.Children.Add(nameText);

                // CPU %
                var cpuText = new TextBlock
                {
                    Text = $"{process.CpuPercentage:F1}%",
                    FontSize = 14,
                    Foreground = process.CpuPercentage > 50 ? new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 245, 158, 11)) : new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 59, 130, 246)),
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    HorizontalAlignment = HorizontalAlignment.Right,
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(cpuText, 2);
                grid.Children.Add(cpuText);

                // Memory % (use the built-in property)
                var memPercentText = new TextBlock
                {
                    Text = $"{process.MemoryPercentage:F1}%",
                    FontSize = 14,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 59, 130, 246)),
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    HorizontalAlignment = HorizontalAlignment.Right,
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(memPercentText, 3);
                grid.Children.Add(memPercentText);

                // Memory (MB)
                var memText = new TextBlock
                {
                    Text = $"{process.MemoryMB:N0} MB",
                    FontSize = 14,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 45, 55, 72)),
                    HorizontalAlignment = HorizontalAlignment.Right,
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(memText, 4);
                grid.Children.Add(memText);

                // Threads
                var threadsText = new TextBlock
                {
                    Text = process.ThreadCount.ToString(),
                    FontSize = 14,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 45, 55, 72)),
                    HorizontalAlignment = HorizontalAlignment.Center,
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(threadsText, 5);
                grid.Children.Add(threadsText);

                // Status
                var statusBorder = new Border
                {
                    Background = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 230, 247, 237)),
                    CornerRadius = new CornerRadius(6),
                    Padding = new Thickness(8, 4, 8, 4),
                    HorizontalAlignment = HorizontalAlignment.Center
                };
                var statusText = new TextBlock
                {
                    Text = "Running",
                    FontSize = 12,
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 16, 185, 129))
                };
                statusBorder.Child = statusText;
                Grid.SetColumn(statusBorder, 6);
                grid.Children.Add(statusBorder);

                // Health (based on CPU usage)
                var healthEllipse = new Ellipse
                {
                    Width = 10,
                    Height = 10,
                    Fill = process.CpuPercentage > 80 ? new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 239, 68, 68)) : new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 16, 185, 129)),
                    HorizontalAlignment = HorizontalAlignment.Center,
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(healthEllipse, 7);
                grid.Children.Add(healthEllipse);

                // User (using username or "System")
                var userText = new TextBlock
                {
                    Text = string.IsNullOrEmpty(process.UserName) ? "System" : process.UserName,
                    FontSize = 14,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 113, 128, 150)),
                    HorizontalAlignment = HorizontalAlignment.Center,
                    VerticalAlignment = VerticalAlignment.Center,
                    TextTrimming = TextTrimming.CharacterEllipsis
                };
                Grid.SetColumn(userText, 8);
                grid.Children.Add(userText);

                // Actions (kill button)
                var actionsButton = new Button
                {
                    Content = "×",
                    Background = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 239, 68, 68)),
                    Foreground = new SolidColorBrush(Colors.White),
                    BorderThickness = new Thickness(0),
                    FontSize = 20,
                    FontWeight = Microsoft.UI.Text.FontWeights.Bold,
                    HorizontalAlignment = HorizontalAlignment.Center,
                    Padding = new Thickness(10, 2, 10, 2),
                    CornerRadius = new CornerRadius(4),
                    Tag = process.ProcessId // Store PID in Tag
                };
                actionsButton.Click += KillProcessButton_Click;
                Grid.SetColumn(actionsButton, 9);
                grid.Children.Add(actionsButton);

                border.Child = grid;
                ProcessRowsContainer.Children.Add(border);
            }
        }

        private async void KillProcessButton_Click(object sender, RoutedEventArgs e)
        {
            if (sender is Button button && button.Tag is int processId)
            {
                try
                {
                    var process = System.Diagnostics.Process.GetProcessById(processId);
                    
                    // Create confirmation dialog
                    var dialog = new ContentDialog
                    {
                        Title = "Terminate Process",
                        Content = $"Are you sure you want to terminate '{process.ProcessName}' (PID: {processId})?",
                        PrimaryButtonText = "Terminate",
                        CloseButtonText = "Cancel",
                        DefaultButton = ContentDialogButton.Close,
                        XamlRoot = this.XamlRoot
                    };

                    var result = await dialog.ShowAsync();

                    if (result == ContentDialogResult.Primary)
                    {
                        process.Kill();
                        
                        // Show success message
                        var successDialog = new ContentDialog
                        {
                            Title = "Process Terminated",
                            Content = $"Process '{process.ProcessName}' has been terminated successfully.",
                            CloseButtonText = "OK",
                            XamlRoot = this.XamlRoot
                        };
                        await successDialog.ShowAsync();

                        // Refresh the process list
                        UpdateUI();
                    }
                }
                catch (Exception ex)
                {
                    var errorDialog = new ContentDialog
                    {
                        Title = "Error",
                        Content = $"Failed to terminate process: {ex.Message}",
                        CloseButtonText = "OK",
                        XamlRoot = this.XamlRoot
                    };
                    await errorDialog.ShowAsync();
                }
            }
        }
    }
}
