using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Media;
using Microsoft.UI.Xaml.Shapes;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI;
using System;
using System.Threading.Tasks;
using System.ComponentModel;
using System.Linq;
using System.Collections.Generic;
using SystemResourceMonitor.Services;
using SystemResourceMonitor.Models;
using SystemResourceMonitor.Utils;
using Windows.UI;
using Microsoft.UI.Xaml.Data;
using Microsoft.UI.Xaml.Media.Imaging;
using System.Diagnostics;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace SystemResourceMonitor.Views
{
    public sealed partial class ProcessesPage : Page
    {
        private SystemMonitoringService? _monitoringService;
        private readonly HashSet<int> _expandedProcesses = new();
        private int _rowCounter = 0;
        private string _currentSortColumn = "CPU";
        private bool _sortAscending = false;
        private string _searchText = string.Empty;
        private string _currentTemplate = "All Processes";
        private string _currentHealthFilter = "All";
        private ContentDialog? _currentDialog;
        private GridLength[] _sharedCols = Array.Empty<GridLength>();
        private static readonly string LogFilePath = "app_debug.log";
    private CancellationTokenSource? _uiRefreshCts;
    private DateTime _lastUiUpdate = DateTime.MinValue;
    private static readonly TimeSpan UiDebounceDelay = TimeSpan.FromMilliseconds(300);
    private static readonly TimeSpan UiMinInterval = TimeSpan.FromMilliseconds(600);

        public ProcessesPage()
        {
            this.InitializeComponent();
            this.Loaded += ProcessesPage_Loaded;
            this.Unloaded += ProcessesPage_Unloaded;

            // Mirror header column widths for rows
            _sharedCols = new[]
            {
                new GridLength(70),
                new GridLength(2, GridUnitType.Star),
                new GridLength(90),
                new GridLength(110),
                new GridLength(110),
                new GridLength(100),
                new GridLength(110),
                new GridLength(90),
                new GridLength(120),
                new GridLength(100),
                new GridLength(60)
            };
        }

        private void ProcessesPage_Loaded(object sender, RoutedEventArgs e)
        {
            _monitoringService = App.MonitoringService;
            if (_monitoringService != null)
            {
                _monitoringService.PropertyChanged += MonitoringService_PropertyChanged;
            }
            UpdateUI();
        }

        private void ProcessesPage_Unloaded(object sender, RoutedEventArgs e)
        {
            if (_monitoringService != null)
            {
                _monitoringService.PropertyChanged -= MonitoringService_PropertyChanged;
            }
        }

        private void MonitoringService_PropertyChanged(object? sender, PropertyChangedEventArgs e)
        {
            if (e.PropertyName == nameof(SystemMonitoringService.CurrentMetrics))
            {
                DispatcherQueue.TryEnqueue(() => ScheduleUpdateUI());
            }
        }

        private void ScheduleUpdateUI()
        {
            try
            {
                // Throttle if updates are too frequent
                var now = DateTime.UtcNow;
                if (now - _lastUiUpdate < UiMinInterval)
                {
                    // fall through to debounce below
                }

                _uiRefreshCts?.Cancel();
                _uiRefreshCts = new CancellationTokenSource();
                var token = _uiRefreshCts.Token;

                _ = Task.Run(async () =>
                {
                    try
                    {
                        await Task.Delay(UiDebounceDelay, token);
                        if (token.IsCancellationRequested) return;
                        DispatcherQueue.TryEnqueue(() =>
                        {
                            _lastUiUpdate = DateTime.UtcNow;
                            UpdateUI();
                        });
                    }
                    catch (TaskCanceledException) { }
                    catch { }
                }, token);
            }
            catch { }
        }

        private void UpdateUI()
        {
            try
            {
                if (_monitoringService?.CurrentMetrics == null)
                {
                    return;
                }

                var metrics = _monitoringService.CurrentMetrics;

                // Update services tab
                try
                {
                    if (ServicesList != null)
                    {
                        ServicesList.ItemsSource = metrics.Services ?? new List<ServiceInfo>();
                    }
                    if (ServicesCountText != null)
                    {
                        var svcCount = metrics.Services?.Count ?? 0;
                        ServicesCountText.Text = $"{svcCount} service{(svcCount == 1 ? string.Empty : "s")}";
                    }
                }
                catch { }

                // Prepare process list
                var processes = metrics.Processes ?? new List<ProcessInfo>();
                var totalCount = processes.Count;

                // Apply template filter
                IEnumerable<ProcessInfo> filtered = processes;
                switch (_currentTemplate)
                {
                    case "High CPU Processes":
                        filtered = filtered.Where(p => p.CpuPercentage > 50);
                        break;
                    case "High Memory Processes":
                        filtered = filtered.Where(p => p.MemoryPercentage > 30);
                        break;
                    case "System Processes":
                        filtered = filtered.Where(p => string.IsNullOrEmpty(p.UserName) || p.UserName.Equals("SYSTEM", StringComparison.OrdinalIgnoreCase));
                        break;
                    case "User Processes":
                        filtered = filtered.Where(p => !string.IsNullOrEmpty(p.UserName) && !p.UserName.Equals("SYSTEM", StringComparison.OrdinalIgnoreCase));
                        break;
                    case "Processes with Children":
                        filtered = filtered.Where(p => (p.ChildProcesses?.Any() ?? false));
                        break;
                    case "All Processes":
                    default:
                        break;
                }

                // Health filter
                filtered = _currentHealthFilter switch
                {
                    "Healthy" => filtered.Where(p => p.Health == "Healthy"),
                    "Unhealthy" => filtered.Where(p => p.Health == "Unhealthy"),
                    "Unknown" => filtered.Where(p => string.IsNullOrEmpty(p.Health) || p.Health == "Unknown"),
                    _ => filtered
                };

                // Search filter
                if (!string.IsNullOrWhiteSpace(_searchText))
                {
                    var term = _searchText.Trim();
                    filtered = filtered.Where(p =>
                        (p.Name?.Contains(term, StringComparison.OrdinalIgnoreCase) ?? false) ||
                        p.ProcessId.ToString().Contains(term, StringComparison.OrdinalIgnoreCase) ||
                        (p.Description?.Contains(term, StringComparison.OrdinalIgnoreCase) ?? false));
                }

                // Sort
                var sorted = SortProcesses(filtered, _currentSortColumn, _sortAscending);

                // Render
                _rowCounter = 0;
                ProcessRowsContainer.Children.Clear();
                foreach (var p in sorted)
                {
                    AddProcessRow(p, 0);
                }

                var filteredCount = sorted.Count;
                if (ProcessCountText != null)
                {
                    ProcessCountText.Text = $"{filteredCount} of {totalCount} processes";
                }

                if (EmptyProcessesState != null)
                {
                    EmptyProcessesState.Visibility = filteredCount == 0 ? Visibility.Visible : Visibility.Collapsed;
                }

                UpdateSortIndicators();
            }
            catch { }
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
                foreach (var g in _sharedCols)
                    grid.ColumnDefinitions.Add(new ColumnDefinition { Width = g });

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
                        Width = indentLevel * 16,
                        BorderBrush = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 229, 231, 235)),
                        BorderThickness = new Thickness(0, 0, 1, 0),
                        Margin = new Thickness(0, 0, 6, 0)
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
                        FontSize = 12,
                        Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 71, 85, 105)),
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

                // Small file icon from executable path, fallback to generic
                Image? procIconImg = null;
                try
                {
                    var bmp = IconHelper.GetIconFromExecutable(process.ExecutablePath);
                    if (bmp != null)
                    {
                        procIconImg = new Image { Width = 16, Height = 16, Source = bmp, Margin = new Thickness(4,0,4,0) };
                        namePanel.Children.Add(procIconImg);
                    }
                    else
                    {
                        var icon = new FontIcon
                        {
                            FontFamily = new Microsoft.UI.Xaml.Media.FontFamily("Segoe MDL2 Assets"),
                            Glyph = "\xE7C3",
                            FontSize = 12,
                            Foreground = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 100, 116, 139)),
                            Margin = new Thickness(4,0,4,0),
                            VerticalAlignment = VerticalAlignment.Center
                        };
                        namePanel.Children.Add(icon);
                    }
                }
                catch { }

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
                if (process.HostedServices != null && process.HostedServices.Count > 0)
                {
                    var serviceLines = process.HostedServices
                        .Select(s => $"• {s.DisplayName} ({s.StatusNormalized})")
                        .ToList();
                    var tooltip = string.Join("\n", serviceLines);
                    ToolTipService.SetToolTip(nameText, $"Windows Services:\n{tooltip}");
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
                var actionsBtn = new Button
                {
                    Background = new SolidColorBrush(Microsoft.UI.ColorHelper.FromArgb(255, 239, 68, 68)),
                    Foreground = new SolidColorBrush(Colors.White),
                    BorderThickness = new Thickness(0),
                    HorizontalAlignment = HorizontalAlignment.Center,
                    Padding = new Thickness(8, 4, 8, 4),
                    CornerRadius = new CornerRadius(6),
                    Tag = process.ProcessId
                };
                ToolTipService.SetToolTip(actionsBtn, "Terminate process");
                actionsBtn.Content = new FontIcon { FontFamily = new Microsoft.UI.Xaml.Media.FontFamily("Segoe MDL2 Assets"), Glyph = "\xE74D" }; // terminate icon

                // Build actions menu
                var menu = new MenuFlyout();
                var killItem = new MenuFlyoutItem { Text = "Terminate", Tag = process.ProcessId };
                var killTreeItem = new MenuFlyoutItem { Text = "Terminate with children", Tag = process.ProcessId };
                killItem.Click += KillMenuItem_Click;
                killTreeItem.Click += KillTreeMenuItem_Click;
                menu.Items.Add(killItem);
                menu.Items.Add(killTreeItem);
                actionsBtn.Flyout = menu;
                Grid.SetColumn(actionsBtn, 10);
                grid.Children.Add(actionsBtn);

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

        private void ProcessRowsScroll_ViewChanged(object sender, ScrollViewerViewChangedEventArgs e)
        {
            try
            {
                if (ProcessHeaderScroll != null && ProcessRowsScroll != null)
                {
                    ProcessHeaderScroll.ChangeView(ProcessRowsScroll.HorizontalOffset, null, null, true);
                }
            }
            catch { }
        }

        private List<ProcessInfo> SortProcesses(IEnumerable<ProcessInfo> processes, string sortColumn, bool ascending)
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
            PrioritySortIcon.Text = "";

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
                case "Priority":
                    PrioritySortIcon.Text = arrow;
                    break;
            }
        }

        /* Priority insights methods temporarily disabled while Priority tab is commented out
        private void UpdatePriorityInsights(List<ProcessInfo> processes)
        {
            _priorityGroups.Clear();

            if (processes.Count == 0)
            {
                PriorityBucketsList.ItemsSource = null;
                PrioritySummaryText.Text = "No processes available to analyze.";
                ResetPriorityDetailPanel();
                return;
            }

            var totalCpu = processes.Sum(p => Math.Max(p.CpuPercentage, 0));
            var totalMemory = processes.Sum(p => Math.Max(p.MemoryMB, 0));

            var groupDisplays = processes
                .GroupBy(p => NormalizePriority(p.Priority))
                .Select(group =>
                {
                    var metadata = GetPriorityMetadata(group.Key);
                    return CreatePriorityGroupDisplay(group.ToList(), metadata, totalCpu, totalMemory);
                })
                .OrderBy(g => g.SortOrder)
                .ToList();

            foreach (var display in groupDisplays)
            {
                _priorityGroups.Add(display);
            }

            var distinctPriorities = _priorityGroups.Count;
            var totalProcesses = processes.Count;

            if (_priorityGroups.Count > 0)
            {
                var cpuLeader = totalCpu > 0
                    ? _priorityGroups.OrderByDescending(g => g.TotalCpu).FirstOrDefault()
                    : null;

                var countLeader = _priorityGroups.OrderByDescending(g => g.ProcessCount).First();

                if (cpuLeader != null && totalCpu > 0)
                {
                    PrioritySummaryText.Text = $"{totalProcesses} processes across {distinctPriorities} priority classes. {cpuLeader.PriorityLabel} workloads consume {cpuLeader.CpuUtilizationPercent:0.0}% of tracked CPU.";
                }
                else
                {
                    var share = (double)countLeader.ProcessCount / totalProcesses * 100;
                    PrioritySummaryText.Text = $"{totalProcesses} processes across {distinctPriorities} priority classes. {countLeader.PriorityLabel} hosts {share:0.0}% of them.";
                }
            }
            else
            {
                PrioritySummaryText.Text = "No processes available to analyze.";
            }

            _suppressPrioritySelection = true;
            PriorityBucketsList.ItemsSource = null;
            PriorityBucketsList.ItemsSource = _priorityGroups;

            PriorityGroupDisplay? targetSelection = null;

            if (!string.IsNullOrEmpty(_activePriorityKey))
            {
                targetSelection = _priorityGroups.FirstOrDefault(g => g.PriorityKey == _activePriorityKey);
            }

            targetSelection ??= _priorityGroups.FirstOrDefault();

            PriorityBucketsList.SelectedItem = targetSelection;
            _suppressPrioritySelection = false;

            if (targetSelection != null)
            {
                ApplyPrioritySelection(targetSelection);
            }
            else
            {
                ResetPriorityDetailPanel();
            }
        }

        private void PriorityBucketsList_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (_suppressPrioritySelection)
            {
                return;
            }

            if (PriorityBucketsList.SelectedItem is PriorityGroupDisplay display)
            {
                _activePriorityKey = display.PriorityKey;
                ApplyPrioritySelection(display);
            }
            else
            {
                _activePriorityKey = string.Empty;
                ResetPriorityDetailPanel();
            }
        }

        private void ApplyPrioritySelection(PriorityGroupDisplay display)
        {
            SelectedPriorityAccent.Fill = display.AccentBrush;
            SelectedPriorityTitle.Text = display.PriorityLabel;
            SelectedPriorityDescription.Text = display.Description;

            PriorityCountValue.Text = display.ProcessCount.ToString();
            PriorityCpuValue.Text = $"{display.AverageCpu:0.0}%";
            PriorityMemoryValue.Text = $"{display.AverageMemoryMB:0.0} MB";

            PriorityMetricsGrid.Visibility = Visibility.Visible;
            PriorityProcessesList.Visibility = Visibility.Visible;
            PriorityProcessesList.ItemsSource = display.Processes;
        }

        private void ResetPriorityDetailPanel()
        {
            SelectedPriorityAccent.Fill = new SolidColorBrush(ColorHelper.FromArgb(255, 59, 130, 246));
            SelectedPriorityTitle.Text = "Select a priority to view details";
            SelectedPriorityDescription.Text = string.Empty;
            PriorityCountValue.Text = "—";
            PriorityCpuValue.Text = "—";
            PriorityMemoryValue.Text = "—";
            PriorityMetricsGrid.Visibility = Visibility.Collapsed;
            PriorityProcessesList.Visibility = Visibility.Collapsed;
            PriorityProcessesList.ItemsSource = null;
            _activePriorityKey = string.Empty;
        }

        private static string NormalizePriority(string priority)
        {
            if (string.IsNullOrWhiteSpace(priority))
            {
                return "Unknown";
            }

            var normalized = new string(priority.Where(char.IsLetter).ToArray()).ToLowerInvariant();

            return normalized switch
            {
                "realtime" or "realt" => "Realtime",
                "high" => "High",
                "abovenormal" => "AboveNormal",
                "normal" => "Normal",
                "belownormal" => "BelowNormal",
                "idle" => "Idle",
                "low" => "BelowNormal",
                _ => "Unknown"
            };
        }

        private PriorityGroupDisplay CreatePriorityGroupDisplay(List<ProcessInfo> processes, PriorityMetadata metadata, double totalCpu, double totalMemory)
        {
            var processCount = processes.Count;
            var totalCpuGroup = processes.Sum(p => Math.Max(p.CpuPercentage, 0));
            var averageCpu = processCount > 0 ? totalCpuGroup / processCount : 0;
            var totalMemoryGroup = processes.Sum(p => Math.Max(p.MemoryMB, 0));
            var averageMemory = processCount > 0 ? totalMemoryGroup / processCount : 0;

            var accentBrush = new SolidColorBrush(metadata.AccentColor);
            var backgroundBrush = new SolidColorBrush(ColorHelper.FromArgb(32, metadata.AccentColor.R, metadata.AccentColor.G, metadata.AccentColor.B));

            var orderedProcesses = processes
                .OrderByDescending(p => p.CpuPercentage)
                .ThenByDescending(p => p.MemoryMB)
                .ThenBy(p => p.Name)
                .ToList();

            var processDisplays = orderedProcesses.Select(p =>
            {
                var displayName = string.IsNullOrWhiteSpace(p.Description) ? p.Name : p.Description;
                var serviceSummary = p.ServiceSummary;
                return new PriorityProcessDisplay
                {
                    ProcessId = p.ProcessId,
                    DisplayName = displayName,
                    PidText = $"PID {p.ProcessId}",
                    CpuText = $"{p.CpuPercentage:0.0}%",
                    MemoryText = $"{p.MemoryMB:0.0} MB",
                    ThreadText = p.ThreadCount == 1 ? "1 thread" : $"{p.ThreadCount} threads",
                    ServiceSummary = serviceSummary,
                    HasServices = !string.IsNullOrWhiteSpace(serviceSummary)
                };
            }).ToList();

            var cpuSummary = totalCpu > 0
                ? $"{totalCpuGroup:0.0}% of CPU • avg {averageCpu:0.0}%"
                : $"avg {averageCpu:0.0}% CPU";

            var memorySummary = totalMemory > 0
                ? $"{totalMemoryGroup:0.0} MB memory • avg {averageMemory:0.0} MB"
                : $"avg {averageMemory:0.0} MB memory";

            var cpuUtilizationPercent = totalCpu > 0 ? Math.Clamp((totalCpuGroup / totalCpu) * 100, 0, 100) : 0;

            return new PriorityGroupDisplay
            {
                PriorityKey = metadata.Key,
                PriorityLabel = metadata.Label,
                Description = metadata.Description,
                AccentBrush = accentBrush,
                BackgroundBrush = backgroundBrush,
                SortOrder = metadata.SortOrder,
                ProcessCount = processCount,
                ProcessCountText = processCount == 1 ? "1 process" : $"{processCount} processes",
                TotalCpu = totalCpuGroup,
                AverageCpu = averageCpu,
                TotalMemoryMB = totalMemoryGroup,
                AverageMemoryMB = averageMemory,
                CpuUtilizationPercent = cpuUtilizationPercent,
                CpuSummary = cpuSummary,
                MemorySummary = memorySummary,
                Processes = processDisplays
            };
        }

        private PriorityMetadata GetPriorityMetadata(string key)
        {
            if (PriorityMetadataMap.TryGetValue(key, out var metadata))
            {
                return metadata;
            }

            return PriorityMetadataMap["Unknown"];
        }

        private static readonly IReadOnlyDictionary<string, PriorityMetadata> PriorityMetadataMap = new Dictionary<string, PriorityMetadata>
        {
            ["Realtime"] = new PriorityMetadata(
                "Realtime",
                "Realtime",
                "Reserved for the most critical tasks. Even short spikes can starve other work, so monitor closely.",
                ColorHelper.FromArgb(255, 239, 68, 68),
                0),
            ["High"] = new PriorityMetadata(
                "High",
                "High",
                "High-priority workloads should be compute intensive services that must pre-empt normal tasks.",
                ColorHelper.FromArgb(255, 249, 115, 22),
                1),
            ["AboveNormal"] = new PriorityMetadata(
                "AboveNormal",
                "Above Normal",
                "Slightly elevated priority for interactive or latency-sensitive processes.",
                ColorHelper.FromArgb(255, 245, 158, 11),
                2),
            ["Normal"] = new PriorityMetadata(
                "Normal",
                "Normal",
                "Balanced workload class. Most desktop apps and services should run here.",
                ColorHelper.FromArgb(255, 59, 130, 246),
                3),
            ["BelowNormal"] = new PriorityMetadata(
                "BelowNormal",
                "Below Normal",
                "Background or maintenance work that can yield to interactive tasks.",
                ColorHelper.FromArgb(255, 99, 102, 241),
                4),
            ["Idle"] = new PriorityMetadata(
                "Idle",
                "Idle",
                "Long-running tasks that should only execute when nothing else needs CPU time.",
                ColorHelper.FromArgb(255, 107, 114, 128),
                5),
            ["Unknown"] = new PriorityMetadata(
                "Unknown",
                "Other / Unknown",
                "Processes that do not report a standard priority or are still being classified.",
                ColorHelper.FromArgb(255, 148, 163, 184),
                6)
        };

    private sealed record PriorityMetadata(string Key, string Label, string Description, Color AccentColor, int SortOrder);
    */
    // End of disabled priority insights methods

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

        private void KillMenuItem_Click(object sender, RoutedEventArgs e)
        {
            if (sender is MenuFlyoutItem item && item.Tag is int processId)
            {
                _ = KillViaDialog(processId, killWithChildren: false);
            }
        }

        private void KillTreeMenuItem_Click(object sender, RoutedEventArgs e)
        {
            if (sender is MenuFlyoutItem item && item.Tag is int processId)
            {
                _ = KillViaDialog(processId, killWithChildren: true);
            }
        }

        private async Task KillViaDialog(int processId, bool killWithChildren)
        {
            try
            {
                var process = System.Diagnostics.Process.GetProcessById(processId);
                var processInfo = _monitoringService?.CurrentMetrics?.Processes.FirstOrDefault(p => p.ProcessId == processId);
                var hasChildren = processInfo?.ChildProcesses != null && processInfo.ChildProcesses.Any();

                string contentMessage = killWithChildren
                    ? $"Are you sure you want to terminate '{process.ProcessName}' (PID: {processId}) and all its child processes?"
                    : $"Are you sure you want to terminate '{process.ProcessName}' (PID: {processId})?";

                var dialog = new ContentDialog
                {
                    Title = "Terminate Process",
                    Content = contentMessage,
                    PrimaryButtonText = killWithChildren ? "Terminate with Children" : "Terminate",
                    CloseButtonText = "Cancel",
                    DefaultButton = ContentDialogButton.Close,
                    XamlRoot = this.XamlRoot
                };

                var result = await dialog.ShowAsync();
                if (result == ContentDialogResult.Primary)
                {
                    if (killWithChildren)
                    {
                        // attempt to kill tree regardless; ignore if no children
                        TryKillProcess(processId, entireTree: true);
                    }
                    else
                    {
                        TryKillProcess(processId, entireTree: false);
                    }

                    var successDialog = new ContentDialog
                    {
                        Title = "Process Terminated",
                        Content = killWithChildren && hasChildren
                            ? $"Process '{process.ProcessName}' and its child processes have been terminated."
                            : $"Process '{process.ProcessName}' has been terminated successfully.",
                        CloseButtonText = "OK",
                        XamlRoot = this.XamlRoot
                    };
                    await successDialog.ShowAsync();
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

        private void Search_TextChanged(object sender, TextChangedEventArgs e)
        {
            if (sender is TextBox tb)
            {
                _searchText = tb.Text ?? string.Empty;
                UpdateUI();
            }
        }

        private void KillProcessTree(int processId)
        {
            try
            {
                // Prefer OS-assisted tree kill for robustness
                TryKillProcess(processId, entireTree: true);
            }
            catch { }
        }

        private bool TryKillProcess(int pid, bool entireTree)
        {
            try
            {
                var proc = System.Diagnostics.Process.GetProcessById(pid);
                try
                {
                    // Use built-in tree kill when available
                    proc.Kill(entireProcessTree: entireTree);
                    LogDebug($"Kill success via Process.Kill pid={pid} tree={entireTree}");
                    return true;
                }
                catch
                {
                    // Fall back to taskkill which handles tree with /T and force with /F
                    var args = $"/PID {pid} {(entireTree ? "/T " : string.Empty)}/F";
                    var psi = new ProcessStartInfo
                    {
                        FileName = "taskkill.exe",
                        Arguments = args,
                        UseShellExecute = false,
                        CreateNoWindow = true,
                        RedirectStandardOutput = true,
                        RedirectStandardError = true
                    };
                    using var tk = Process.Start(psi);
                    if (tk == null)
                    {
                        LogDebug($"Kill failed to start taskkill pid={pid} tree={entireTree}");
                        return false;
                    }
                    if (!tk.WaitForExit(5000))
                    {
                        try { tk.Kill(); } catch { }
                        LogDebug($"Kill timed out taskkill pid={pid} tree={entireTree}");
                        return false;
                    }
                    LogDebug($"Kill via taskkill exitCode={tk.ExitCode} pid={pid} tree={entireTree}");
                    return tk.ExitCode == 0;
                }
            }
            catch
            {
                LogDebug($"Kill threw exception pid={pid} tree={entireTree}");
                return false;
            }
        }

        private void LogDebug(string message)
        {
            try
            {
                var line = $"[{DateTime.Now:yyyy-MM-dd HH:mm:ss}] {message}{Environment.NewLine}";
                File.AppendAllText(LogFilePath, line);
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
                if (RefreshSpinner != null) RefreshSpinner.IsActive = true;
                if (RefreshIcon != null) RefreshIcon.Opacity = 0.0;
            }

            // Trigger manual refresh of monitoring service
            if (_monitoringService != null)
            {
                await Task.Run(() => System.Threading.Thread.Sleep(250)); // Brief delay for visual feedback
                ScheduleUpdateUI();
            }

            // Re-enable button
            if (RefreshButton != null)
            {
                RefreshButton.IsEnabled = true;
                if (RefreshSpinner != null) RefreshSpinner.IsActive = false;
                if (RefreshIcon != null) RefreshIcon.Opacity = 1.0;
            }
        }
        /* Priority display classes disabled while Priority tab is commented out
        public sealed class PriorityGroupDisplay
        {
            public string PriorityKey { get; init; } = string.Empty;
            public string PriorityLabel { get; init; } = string.Empty;
            public string Description { get; init; } = string.Empty;
            public SolidColorBrush? AccentBrush { get; init; }
            public SolidColorBrush? BackgroundBrush { get; init; }
            public int SortOrder { get; init; }
            public int ProcessCount { get; init; }
            public string ProcessCountText { get; init; } = string.Empty;
            public double TotalCpu { get; init; }
            public double AverageCpu { get; init; }
            public double TotalMemoryMB { get; init; }
            public double AverageMemoryMB { get; init; }
            public double CpuUtilizationPercent { get; init; }
            public string CpuSummary { get; init; } = string.Empty;
            public string MemorySummary { get; init; } = string.Empty;
            public IReadOnlyList<PriorityProcessDisplay> Processes { get; init; } = Array.Empty<PriorityProcessDisplay>();
        }

        public sealed class PriorityProcessDisplay
        {
            public int ProcessId { get; init; }
            public string DisplayName { get; init; } = string.Empty;
            public string PidText { get; init; } = string.Empty;
            public string CpuText { get; init; } = string.Empty;
            public string MemoryText { get; init; } = string.Empty;
            public string ThreadText { get; init; } = string.Empty;
            public string ServiceSummary { get; init; } = string.Empty;
            public bool HasServices { get; init; }
        }
        */
    }

    public sealed class FileIconConverter : IValueConverter
    {
        public object Convert(object value, Type targetType, object parameter, string language)
        {
            var path = value as string;
            var img = IconHelper.GetIconFromExecutable(path);
            return img ?? new BitmapImage();
        }

        public object ConvertBack(object value, Type targetType, object parameter, string language)
        {
            throw new NotImplementedException();
        }
    }
}
