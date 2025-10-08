# System Resource Monitor

A modern Windows 11 application for real-time system performance monitoring, built with **WinUI 3** and **C#**.

![License](https://img.shields.io/badge/license-MIT-blue.svg)
![Platform](https://img.shields.io/badge/platform-Windows%2011-blue.svg)
![.NET](https://img.shields.io/badge/.NET-9.0-purple.svg)

## 🎨 Design

Pixel-perfect implementation of the mockup from [https://hyper-real-build.lovable.app/](https://hyper-real-build.lovable.app/)

**Features:**
- ✅ Native Windows 11 Fluent Design
- ✅ 4 real-time metric cards (CPU, Memory, Disk, Network)
- ✅ Animated sparkline charts with gradient fills
- ✅ 3 information panels (System Info, Resources, Performance)
- ✅ Clean, responsive layout

## 🚀 Quick Start

### Prerequisites
- **Windows 10/11** (version 1809+)
- **.NET 9.0 SDK** (install from [dotnet.microsoft.com](https://dotnet.microsoft.com/download))

### Build & Run

```powershell
# Clone the repository
git clone https://github.com/DPCS3810/project-1-404-brain-not-found.git
cd project-1-404-brain-not-found

# Build the application
dotnet build

# Run the application
dotnet run
```

**Or use the PowerShell script:**
```powershell
.\run.ps1
```

## 📁 Project Structure

```
SystemResourceMonitor/
├── Views/
│   ├── MainPage.xaml           # Overview page UI (XAML)
│   └── MainPage.xaml.cs         # Logic + sparkline charts
├── Assets/                      # App icons and images
├── Properties/                  # Build properties
├── App.xaml                     # Application resources
├── App.xaml.cs                  # Application entry point
├── Package.appxmanifest         # Windows app manifest
├── SystemResourceMonitor.csproj # Project configuration
├── run.ps1                      # Build and run script
└── README.md                    # This file
```

## 🎯 Current Implementation

### Overview Page
The main page displays:

1. **Header** - Logo, title, Live indicator, Settings button
2. **Navigation** - Overview (active), CPU & Memory, Disk & Network, Processes tabs
3. **Metric Cards** (4 cards in grid layout):
   - **CPU Usage** - 14.0%, Normal status, blue sparkline
   - **Memory** - 6.2 GB used, green sparkline
   - **Disk Activity** - 23.5%, High status, orange sparkline
   - **Network** - 4.7%, purple sparkline
4. **Information Panels** (3 panels):
   - **System Information** - Computer name, OS, processor, memory, uptime
   - **Resource Summary** - Processes, threads, handles, cached memory
   - **Performance Stats** - CPU frequency, commit charge, disk time, bandwidth

### Mock Data
Currently uses randomly generated mock data:
- **CPU**: 10-25% range
- **Memory**: 35-45% range
- **Disk**: 15-35% range
- **Network**: 2-10% range

### Sparkline Charts
Each metric card includes an animated sparkline chart:
- **50 data points** with smooth curve rendering
- **Gradient fill** from color to transparent
- **Auto-scaling** based on data range
- **Color-coded**: Blue (CPU), Green (Memory), Orange (Disk), Purple (Network)

## 🎨 Design System

### Colors
```
Background:     #F5F6F9  (Light gray)
Cards:          #FFFFFF  (White)
Text Primary:   #2D3748  (Dark gray)
Text Secondary: #718096  (Medium gray)
Borders:        #E2E8F0  (Light gray)

Status - Normal: #10B981 (Green)
Status - High:   #EF4444 (Red)
Live Indicator:  #10B981 (Green)

Charts:
  CPU:     #3B82F6 (Blue)
  Memory:  #10B981 (Green)
  Disk:    #F59E0B (Orange)
  Network: #8B5CF6 (Purple)
```

### Typography
- **App Title**: 20px, Bold
- **Metric Values**: 32px, Bold
- **Labels**: 12-14px, Regular/Medium
- **Tabs**: 14px, SemiBold (active)

### Spacing
- **Card Padding**: 20px
- **Card Border Radius**: 12px
- **Grid Gap**: 8px between cards
- **Section Margin**: 20px between sections

## 🔧 Next Steps: Real Monitoring

To add real Windows system monitoring, integrate these APIs:

### 1. CPU Usage
```csharp
using System.Diagnostics;

var cpuCounter = new PerformanceCounter("Processor", "% Processor Time", "_Total");
double cpuUsage = cpuCounter.NextValue();
```

### 2. Memory Info
```csharp
var memCounter = new PerformanceCounter("Memory", "Available MBytes");
double availableMemory = memCounter.NextValue();

// Or use Windows API
MEMORYSTATUSEX memStatus = new MEMORYSTATUSEX();
GlobalMemoryStatusEx(ref memStatus);
double usedMemory = (memStatus.ullTotalPhys - memStatus.ullAvailPhys) / (1024.0 * 1024.0 * 1024.0);
```

### 3. Real-Time Updates
```csharp
private DispatcherTimer _updateTimer;

private void StartMonitoring()
{
    _updateTimer = new DispatcherTimer();
    _updateTimer.Interval = TimeSpan.FromSeconds(1);
    _updateTimer.Tick += UpdateMetrics;
    _updateTimer.Start();
}

private void UpdateMetrics(object sender, object e)
{
    // Update CPU, Memory, Disk, Network data
    // Add new data point to sparkline lists
    // Redraw charts
}
```

### 4. System Information
```csharp
using System.Management;

// Computer Name
string computerName = Environment.MachineName;

// OS Version
string osVersion = Environment.OSVersion.ToString();

// Processor
ManagementObjectSearcher searcher = new ManagementObjectSearcher("SELECT * FROM Win32_Processor");
foreach (ManagementObject obj in searcher.Get())
{
    string processorName = obj["Name"].ToString();
}
```

## 📚 Technologies

- **WinUI 3** - Modern Windows UI framework
- **C# 12** - Latest language features
- **.NET 9.0** - Latest runtime
- **XAML** - Declarative UI markup
- **Windows App SDK** - Native Windows APIs

## 🎓 Learning Resources

- [WinUI 3 Documentation](https://learn.microsoft.com/en-us/windows/apps/winui/winui3/)
- [XAML Controls](https://learn.microsoft.com/en-us/windows/apps/design/controls/)
- [Performance Counters](https://learn.microsoft.com/en-us/dotnet/api/system.diagnostics.performancecounter)
- [System.Management](https://learn.microsoft.com/en-us/dotnet/api/system.management)

## 📝 Code Highlights

### MainPage.xaml.cs Key Methods

**`InitializeMockData()`**
- Generates 50 mock data points for each metric
- Uses `Random` to create realistic fluctuations

**`DrawSparkline(Canvas canvas, List<double> data, Color lineColor)`**
- Renders sparkline chart on a Canvas
- Creates gradient fill using `LinearGradientBrush`
- Draws smooth curve using `Polyline`
- Auto-scales to fit data range

**`MainPage_Loaded()`**
- Initializes mock data
- Draws all 4 sparkline charts with proper colors

## 🤝 Contributing

This is an academic project for DPCS course. Contributions and improvements are welcome!

## 📄 License

MIT License - See LICENSE file for details

---

**Built with ❤️ using WinUI 3 and C#**

