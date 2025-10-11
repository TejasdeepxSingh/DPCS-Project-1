using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI;
using System;
using System.ComponentModel;
using System.Linq;
using System.Collections.Generic;
using SystemResourceMonitor.Services;
using SystemResourceMonitor.Models;

namespace SystemResourceMonitor.Views
{
    public sealed partial class ProcessesPage : Page
    {
        private SystemMonitoringService? _monitoringService;
        private string _currentSortColumn = "CPU";
        private bool _sortAscending = false;
        private HashSet<int> _expandedProcesses = new HashSet<int>();
        private int _rowCounter = 0;
        private string _currentHealthFilter = "All"; // Track health filter
        private string _currentTemplate = "All Processes"; // Track active template
        private ContentDialog? _currentDialog; // Track open dialog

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
            _rowCounter = 0; // Reset row counter for alternating colors

            // Get all processes and apply filters
            var allProcesses = metrics.Processes.ToList();
            
            // Apply template filter first
            allProcesses = ApplyTemplateFilter(allProcesses);
            
            // Then apply health filter
            if (_currentHealthFilter != "All")
            {
                allProcesses = allProcesses.Where(p => p.Health == _currentHealthFilter).ToList();
            }
            
            // Update process count with filter info
            var filterInfo = "";
            if (_currentTemplate != "All Processes") filterInfo += $" [{_currentTemplate}]";
            if (_currentHealthFilter != "All") filterInfo += $" ({_currentHealthFilter})";
            
            ProcessCountText.Text = $"{allProcesses.Count} of {metrics.Processes.Count} processes{filterInfo}";

            // Find top-level processes (those whose parent is not in the current list or parent is 0)
            var processIds = new HashSet<int>(allProcesses.Select(p => p.ProcessId));
            var topLevelProcesses = allProcesses.Where(p => 
                !p.ParentProcessId.HasValue || p.ParentProcessId == 0 || !processIds.Contains(p.ParentProcessId.Value)
            ).ToList();

            // Sort top-level processes
            var sortedTopLevel = SortProcesses(topLevelProcesses, _currentSortColumn, _sortAscending);

            // Create process rows recursively (showing hierarchy)
            foreach (var process in sortedTopLevel)
            {
                AddProcessRow(process, 0); // 0 = root level indentation
            }
        }

        private List<ProcessInfo> ApplyTemplateFilter(List<ProcessInfo> processes)
        {
            return _currentTemplate switch
            {
                "High CPU Processes" => processes.Where(p => p.CpuPercentage > 50).ToList(),
                "High Memory Processes" => processes.Where(p => p.MemoryPercentage > 30).ToList(),
                "System Processes" => processes.Where(p => string.IsNullOrEmpty(p.UserName) || p.UserName == "System" || p.UserName.StartsWith("NT AUTHORITY", StringComparison.OrdinalIgnoreCase)).ToList(),
                "User Processes" => processes.Where(p => !string.IsNullOrEmpty(p.UserName) && p.UserName != "System" && !p.UserName.StartsWith("NT AUTHORITY", StringComparison.OrdinalIgnoreCase)).ToList(),
                "Processes with Children" => processes.Where(p => p.ChildProcesses != null && p.ChildProcesses.Any()).ToList(),
                "All Processes" => processes,
                _ => processes
            };
        }

        private void AddProcessRow(ProcessInfo process, int indentLevel)
        {
            var hasChildren = process.ChildProcesses != null && process.ChildProcesses.Any();
            var isExpanded = _expandedProcesses.Contains(process.ProcessId);
            
            // Alternating row colors
            var isEvenRow = (_rowCounter % 2 == 0);
            _rowCounter++;
            
            {
                var border = new Border
                {
                    Background = new SolidColorBrush(isEvenRow 
                        ? Colors.White 
                        : Microsoft.UI.ColorHelper.FromArgb(255, 249, 250, 251)),
                    BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 226, 232, 240)),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(8),
                    Padding = new Thickness(16, 12, 16, 12),
                    Margin = new Thickness(0, 0, 0, 4)
                };

                // Add hover effect
                border.PointerEntered += (s, e) =>
                {
                    if (s is Border b)
                    {
                        b.Background = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 240, 249, 255));
                    }
                };
                border.PointerExited += (s, e) =>
                {
                    if (s is Border b)
                    {
                        b.Background = new SolidColorBrush(isEvenRow 
                            ? Colors.White 
                            : Microsoft.UI.ColorHelper.FromArgb(255, 249, 250, 251));
                    }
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
                grid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(100) }); // Priority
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

                // Process Name with expand/collapse and indentation
                var namePanel = new StackPanel
                {
                    Orientation = Orientation.Horizontal,
                    Spacing = 4,
                    VerticalAlignment = VerticalAlignment.Center
                };

                // Add indentation
                if (indentLevel > 0)
                {
                    var indent = new Border
                    {
                        Width = indentLevel * 20
                    };
                    namePanel.Children.Add(indent);
                }

                // Add expand/collapse button if has children
                if (hasChildren)
                {
                    var expandButton = new Button
                    {
                        Content = isExpanded ? "▼" : "▶",
                        Background = new SolidColorBrush(Colors.Transparent),
                        BorderThickness = new Thickness(0),
                        FontSize = 10,
                        Padding = new Thickness(4, 0, 4, 0),
                        Tag = process.ProcessId
                    };
                    expandButton.Click += ExpandCollapseButton_Click;
                    namePanel.Children.Add(expandButton);
                }
                else if (indentLevel > 0)
                {
                    // Add spacing for alignment if no children but is a child process
                    var spacer = new Border { Width = 24 };
                    namePanel.Children.Add(spacer);
                }

                var nameText = new TextBlock
                {
                    Text = process.Name,
                    FontSize = 14,
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 45, 55, 72)),
                    VerticalAlignment = VerticalAlignment.Center,
                    TextTrimming = TextTrimming.CharacterEllipsis
                };
                
                // Add tooltip if process hosts Windows Services
                if (!string.IsNullOrEmpty(process.ServiceNames))
                {
                    ToolTipService.SetToolTip(nameText, $"Windows Services:\n{process.ServiceNames}");
                }
                
                namePanel.Children.Add(nameText);

                Grid.SetColumn(namePanel, 1);
                grid.Children.Add(namePanel);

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

                // Status (with proper colors based on status)
                var statusColor = process.Status == "Running" 
                    ? (Background: Microsoft.UI.ColorHelper.FromArgb(255, 230, 247, 237), Foreground: Microsoft.UI.ColorHelper.FromArgb(255, 16, 185, 129))
                    : (Background: Microsoft.UI.ColorHelper.FromArgb(255, 254, 243, 199), Foreground: Microsoft.UI.ColorHelper.FromArgb(255, 245, 158, 11));
                
                var statusBorder = new Border
                {
                    Background = new SolidColorBrush(statusColor.Background),
                    CornerRadius = new CornerRadius(6),
                    Padding = new Thickness(8, 4, 8, 4),
                    HorizontalAlignment = HorizontalAlignment.Center
                };
                var statusText = new TextBlock
                {
                    Text = process.Status ?? "Unknown",
                    FontSize = 11,
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(statusColor.Foreground)
                };
                statusBorder.Child = statusText;
                Grid.SetColumn(statusBorder, 6);
                grid.Children.Add(statusBorder);

                // Health (based on Health property with proper colors)
                var healthColor = process.Health == "Healthy" 
                    ? Microsoft.UI.ColorHelper.FromArgb(255, 16, 185, 129)
                    : process.Health == "Unhealthy"
                        ? Microsoft.UI.ColorHelper.FromArgb(255, 239, 68, 68)
                        : Microsoft.UI.ColorHelper.FromArgb(255, 156, 163, 175);
                
                var healthEllipse = new Ellipse
                {
                    Width = 10,
                    Height = 10,
                    Fill = new SolidColorBrush(healthColor),
                    HorizontalAlignment = HorizontalAlignment.Center,
                    VerticalAlignment = VerticalAlignment.Center
                };
                
                // Add tooltip explaining health status
                if (!string.IsNullOrEmpty(process.HealthReason))
                {
                    ToolTipService.SetToolTip(healthEllipse, process.HealthReason);
                }
                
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

                // Priority (with color coding)
                var priorityColor = process.Priority switch
                {
                    "Realtime" => Microsoft.UI.ColorHelper.FromArgb(255, 220, 38, 38), // Red
                    "High" => Microsoft.UI.ColorHelper.FromArgb(255, 245, 158, 11),     // Orange
                    "AboveNormal" => Microsoft.UI.ColorHelper.FromArgb(255, 59, 130, 246), // Blue
                    "Normal" => Microsoft.UI.ColorHelper.FromArgb(255, 16, 185, 129),   // Green
                    "BelowNormal" => Microsoft.UI.ColorHelper.FromArgb(255, 113, 128, 150), // Gray
                    "Idle" => Microsoft.UI.ColorHelper.FromArgb(255, 156, 163, 175),    // Light Gray
                    _ => Microsoft.UI.ColorHelper.FromArgb(255, 113, 128, 150)
                };

                var priorityBorder = new Border
                {
                    Background = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(20, 
                        priorityColor.R, priorityColor.G, priorityColor.B)),
                    BorderBrush = new SolidColorBrush(priorityColor),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(6),
                    Padding = new Thickness(8, 4, 8, 4),
                    HorizontalAlignment = HorizontalAlignment.Center
                };

                var priorityText = new TextBlock
                {
                    Text = process.Priority,
                    FontSize = 11,
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(priorityColor)
                };
                priorityBorder.Child = priorityText;
                Grid.SetColumn(priorityBorder, 9);
                grid.Children.Add(priorityBorder);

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
                Grid.SetColumn(actionsButton, 10); // Changed from 9 to 10 to accommodate Priority column
                grid.Children.Add(actionsButton);

                border.Child = grid;
                ProcessRowsContainer.Children.Add(border);
            }

            // Recursively add child processes if expanded
            if (hasChildren && isExpanded && process.ChildProcesses != null)
            {
                var sortedChildren = SortProcesses(process.ChildProcesses, _currentSortColumn, _sortAscending);
                foreach (var child in sortedChildren)
                {
                    AddProcessRow(child, indentLevel + 1);
                }
            }
        }

        private void ExpandCollapseButton_Click(object sender, RoutedEventArgs e)
        {
            if (sender is Button button && button.Tag is int processId)
            {
                if (_expandedProcesses.Contains(processId))
                {
                    _expandedProcesses.Remove(processId);
                }
                else
                {
                    _expandedProcesses.Add(processId);
                }

                // Refresh UI
                UpdateUI();
            }
        }

        private List<ProcessInfo> SortProcesses(List<ProcessInfo> processes, string sortColumn, bool ascending)
        {
            IOrderedEnumerable<ProcessInfo> sorted;

            switch (sortColumn)
            {
                case "PID":
                    sorted = ascending ? processes.OrderBy(p => p.ProcessId) : processes.OrderByDescending(p => p.ProcessId);
                    break;
                case "Name":
                    sorted = ascending ? processes.OrderBy(p => p.Name) : processes.OrderByDescending(p => p.Name);
                    break;
                case "CPU":
                    sorted = ascending ? processes.OrderBy(p => p.CpuPercentage) : processes.OrderByDescending(p => p.CpuPercentage);
                    break;
                case "MemoryPercent":
                    sorted = ascending ? processes.OrderBy(p => p.MemoryPercentage) : processes.OrderByDescending(p => p.MemoryPercentage);
                    break;
                case "Memory":
                    sorted = ascending ? processes.OrderBy(p => p.MemoryBytes) : processes.OrderByDescending(p => p.MemoryBytes);
                    break;
                case "Threads":
                    sorted = ascending ? processes.OrderBy(p => p.ThreadCount) : processes.OrderByDescending(p => p.ThreadCount);
                    break;
                case "User":
                    sorted = ascending ? processes.OrderBy(p => p.UserName) : processes.OrderByDescending(p => p.UserName);
                    break;
                case "Priority":
                    // Define priority order: Realtime > High > AboveNormal > Normal > BelowNormal > Idle
                    var priorityOrder = new Dictionary<string, int>
                    {
                        { "Realtime", 6 },
                        { "High", 5 },
                        { "AboveNormal", 4 },
                        { "Normal", 3 },
                        { "BelowNormal", 2 },
                        { "Idle", 1 },
                        { "Unknown", 0 }
                    };
                    sorted = ascending 
                        ? processes.OrderBy(p => priorityOrder.ContainsKey(p.Priority) ? priorityOrder[p.Priority] : 0)
                        : processes.OrderByDescending(p => priorityOrder.ContainsKey(p.Priority) ? priorityOrder[p.Priority] : 0);
                    break;
                default:
                    sorted = processes.OrderByDescending(p => p.CpuPercentage);
                    break;
            }

            return sorted.ToList();
        }

        private void SortHeader_Click(object sender, RoutedEventArgs e)
        {
            if (sender is Button button && button.Tag is string column)
            {
                // Toggle sort direction if same column, otherwise descending
                if (_currentSortColumn == column)
                {
                    _sortAscending = !_sortAscending;
                }
                else
                {
                    _currentSortColumn = column;
                    _sortAscending = false; // Default to descending for new column
                }

                // Update sort indicators
                UpdateSortIndicators();

                // Refresh UI
                UpdateUI();
            }
        }

        private void UpdateSortIndicators()
        {
            // Clear all indicators
            PIDSortIcon.Text = "";
            NameSortIcon.Text = "";
            CPUSortIcon.Text = "";
            MemoryPercentSortIcon.Text = "";
            MemorySortIcon.Text = "";
            ThreadsSortIcon.Text = "";
            UserSortIcon.Text = "";

            // Set the current sort indicator
            string arrow = _sortAscending ? "▲" : "▼";
            
            switch (_currentSortColumn)
            {
                case "PID":
                    PIDSortIcon.Text = arrow;
                    break;
                case "Name":
                    NameSortIcon.Text = arrow;
                    break;
                case "CPU":
                    CPUSortIcon.Text = arrow;
                    break;
                case "MemoryPercent":
                    MemoryPercentSortIcon.Text = arrow;
                    break;
                case "Memory":
                    MemorySortIcon.Text = arrow;
                    break;
                case "Threads":
                    ThreadsSortIcon.Text = arrow;
                    break;
                case "User":
                    UserSortIcon.Text = arrow;
                    break;
            }
        }

        private async void KillProcessButton_Click(object sender, RoutedEventArgs e)
        {
            if (sender is Button button && button.Tag is int processId)
            {
                try
                {
                    var process = System.Diagnostics.Process.GetProcessById(processId);
                    
                    // Check if process has children
                    var processInfo = _monitoringService?.CurrentMetrics?.Processes.FirstOrDefault(p => p.ProcessId == processId);
                    var hasChildren = processInfo?.ChildProcesses != null && processInfo.ChildProcesses.Any();

                    string contentMessage = hasChildren && processInfo?.ChildProcesses != null
                        ? $"'{process.ProcessName}' (PID: {processId}) has {processInfo.ChildProcesses.Count} child process(es).\n\nDo you want to terminate this process and all its children?"
                        : $"Are you sure you want to terminate '{process.ProcessName}' (PID: {processId})?";

                    // Create confirmation dialog
                    var dialog = new ContentDialog
                    {
                        Title = "Terminate Process",
                        Content = contentMessage,
                        PrimaryButtonText = hasChildren ? "Terminate with Children" : "Terminate",
                        SecondaryButtonText = hasChildren ? "Terminate Only Parent" : null,
                        CloseButtonText = "Cancel",
                        DefaultButton = ContentDialogButton.Close,
                        XamlRoot = this.XamlRoot
                    };

                    var result = await dialog.ShowAsync();

                    if (result == ContentDialogResult.Primary)
                    {
                        // Kill with children
                        if (hasChildren)
                        {
                            KillProcessTree(processId);
                        }
                        else
                        {
                            process.Kill();
                        }

                        // Show success message
                        var successDialog = new ContentDialog
                        {
                            Title = "Process Terminated",
                            Content = hasChildren 
                                ? $"Process '{process.ProcessName}' and its child processes have been terminated."
                                : $"Process '{process.ProcessName}' has been terminated successfully.",
                            CloseButtonText = "OK",
                            XamlRoot = this.XamlRoot
                        };
                        await successDialog.ShowAsync();

                        // Refresh the process list
                        UpdateUI();
                    }
                    else if (result == ContentDialogResult.Secondary && hasChildren)
                    {
                        // Kill only parent
                        process.Kill();

                        var successDialog = new ContentDialog
                        {
                            Title = "Process Terminated",
                            Content = $"Process '{process.ProcessName}' has been terminated (child processes remain running).",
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

        private void KillProcessTree(int processId)
        {
            try
            {
                var processInfo = _monitoringService?.CurrentMetrics?.Processes.FirstOrDefault(p => p.ProcessId == processId);
                
                // Recursively kill all children first
                if (processInfo?.ChildProcesses != null)
                {
                    foreach (var child in processInfo.ChildProcesses)
                    {
                        KillProcessTree(child.ProcessId);
                    }
                }

                // Then kill this process
                try
                {
                    var proc = System.Diagnostics.Process.GetProcessById(processId);
                    proc.Kill();
                }
                catch { }
            }
            catch { }
        }

        private async void AlertsButton_Click(object sender, RoutedEventArgs e)
        {
            if (_monitoringService?.CurrentMetrics == null) return;

            var processes = _monitoringService.CurrentMetrics.Processes;
            
            // Find processes with high CPU or memory usage
            var highCpuProcesses = processes.Where(p => p.CpuPercentage > 80).ToList();
            var highMemoryProcesses = processes.Where(p => p.MemoryPercentage > 50).ToList();
            var unhealthyProcesses = processes.Where(p => p.Health == "Unhealthy").ToList();

            var alertContent = new StackPanel { Spacing = 10 };

            if (highCpuProcesses.Any())
            {
                var cpuSection = new TextBlock
                {
                    Text = $"⚠️ High CPU Usage ({highCpuProcesses.Count} processes):",
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 245, 158, 11))
                };
                alertContent.Children.Add(cpuSection);

                foreach (var p in highCpuProcesses.Take(5))
                {
                    var item = new TextBlock
                    {
                        Text = $"  • {p.Name} (PID {p.ProcessId}): {p.CpuPercentage:F1}% CPU",
                        FontSize = 13
                    };
                    alertContent.Children.Add(item);
                }
            }

            if (highMemoryProcesses.Any())
            {
                var memSection = new TextBlock
                {
                    Text = $"\n⚠️ High Memory Usage ({highMemoryProcesses.Count} processes):",
                    FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 59, 130, 246))
                };
                alertContent.Children.Add(memSection);

                foreach (var p in highMemoryProcesses.Take(5))
                {
                    var item = new TextBlock
                    {
                        Text = $"  • {p.Name} (PID {p.ProcessId}): {p.MemoryPercentage:F1}% ({p.MemoryMB:N0} MB)",
                        FontSize = 13
                    };
                    alertContent.Children.Add(item);
                }
            }

            if (!highCpuProcesses.Any() && !highMemoryProcesses.Any())
            {
                var noAlerts = new TextBlock
                {
                    Text = "✅ All processes are within normal resource usage.",
                    Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 16, 185, 129))
                };
                alertContent.Children.Add(noAlerts);
            }

            var dialog = new ContentDialog
            {
                Title = "Process Alerts",
                Content = new ScrollViewer { Content = alertContent, MaxHeight = 400 },
                CloseButtonText = "Close",
                XamlRoot = this.XamlRoot
            };

            await dialog.ShowAsync();
        }

        private async void TemplatesButton_Click(object sender, RoutedEventArgs e)
        {
            var templateContent = new StackPanel { Spacing = 12 };

            var intro = new TextBlock
            {
                Text = "Select a filter template:",
                FontWeight = Microsoft.UI.Text.FontWeights.SemiBold,
                Margin = new Thickness(0, 0, 0, 8)
            };
            templateContent.Children.Add(intro);

            // Template options
            var templates = new List<(string Name, string Description)>
            {
                ("High CPU Processes", "Show only processes using >50% CPU"),
                ("High Memory Processes", "Show only processes using >30% memory"),
                ("System Processes", "Show only system-level processes"),
                ("User Processes", "Show only user-owned processes"),
                ("Processes with Children", "Show only parent processes"),
                ("All Processes", "Clear filters and show all processes")
            };

            foreach (var template in templates)
            {
                var isActive = template.Name == _currentTemplate;
                
                var button = new Button
                {
                    Content = new StackPanel
                    {
                        Children =
                        {
                            new TextBlock { Text = template.Name, FontWeight = Microsoft.UI.Text.FontWeights.SemiBold },
                            new TextBlock { Text = template.Description, FontSize = 12, Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 113, 128, 150)) }
                        }
                    },
                    HorizontalAlignment = HorizontalAlignment.Stretch,
                    HorizontalContentAlignment = HorizontalAlignment.Left,
                    Padding = new Thickness(12, 8, 12, 8),
                    Background = new SolidColorBrush(isActive 
                        ? Microsoft.UI.ColorHelper.FromArgb(255, 219, 234, 254)
                        : Microsoft.UI.ColorHelper.FromArgb(255, 249, 250, 251)),
                    BorderBrush = new SolidColorBrush(isActive
                        ? Microsoft.UI.ColorHelper.FromArgb(255, 59, 130, 246)
                        : Microsoft.UI.ColorHelper.FromArgb(255, 226, 232, 240)),
                    BorderThickness = new Thickness(isActive ? 2 : 1),
                    Tag = template.Name
                };
                button.Click += TemplateOption_Click;
                templateContent.Children.Add(button);
            }

            _currentDialog = new ContentDialog
            {
                Title = "Process Filter Templates",
                Content = new ScrollViewer { Content = templateContent, MaxHeight = 500 },
                CloseButtonText = "Cancel",
                XamlRoot = this.XamlRoot
            };

            await _currentDialog.ShowAsync();
            _currentDialog = null;
        }

        private void TemplateOption_Click(object sender, RoutedEventArgs e)
        {
            if (sender is Button button && button.Tag is string templateName)
            {
                // Update the current template
                _currentTemplate = templateName;
                
                // Close the dialog
                _currentDialog?.Hide();
                
                // Refresh the UI with the new filter
                UpdateUI();
            }
        }

        private void HealthFilter_Click(object sender, PointerRoutedEventArgs e)
        {
            if (sender is Border border && border.Tag is string filterName)
            {
                _currentHealthFilter = filterName;

                // Update filter button visual states
                var allFilter = this.FindName("FilterAll") as Border;
                var healthyFilter = this.FindName("FilterHealthy") as Border;
                var unhealthyFilter = this.FindName("FilterUnhealthy") as Border;
                var unknownFilter = this.FindName("FilterUnknown") as Border;

                // Reset all to default style
                if (allFilter != null)
                {
                    allFilter.Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent);
                    allFilter.BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 80, 80, 80));
                }
                if (healthyFilter != null)
                {
                    healthyFilter.Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent);
                    healthyFilter.BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 80, 80, 80));
                }
                if (unhealthyFilter != null)
                {
                    unhealthyFilter.Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent);
                    unhealthyFilter.BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 80, 80, 80));
                }
                if (unknownFilter != null)
                {
                    unknownFilter.Background = new SolidColorBrush(Microsoft.UI.Colors.Transparent);
                    unknownFilter.BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 80, 80, 80));
                }

                // Highlight selected filter
                if (border != null)
                {
                    border.Background = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(40, 0, 120, 212));
                    border.BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 0, 120, 212));
                }

                // Refresh the UI
                UpdateUI();
            }
        }

        private async void RefreshButton_Click(object sender, RoutedEventArgs e)
        {
            // Disable button during refresh
            if (RefreshButton != null)
            {
                RefreshButton.IsEnabled = false;
            }

            // Trigger manual refresh of monitoring service
            if (_monitoringService != null)
            {
                await Task.Run(() => System.Threading.Thread.Sleep(500)); // Brief delay for visual feedback
                UpdateUI();
            }

            // Re-enable button
            if (RefreshButton != null)
            {
                RefreshButton.IsEnabled = true;
            }
        }
    }
}
