# Windows System Resource Monitor

**Team:** 404-Brain not found  
**Contributors:** Saransh, Tejasdeep  
**Target Platform:** Windows 10+ (64-bit)  
**Language:** C++ (Native implementation for minimal resource usage)

## 🎯 Main Focus: Process Killing/Stopping

This application is specifically designed with the primary focus on **safe and comprehensive process termination** while providing detailed system monitoring capabilities as specified in the project requirements.

## ✨ Key Features

### 🔄 Process Management (Core Focus)
- **Safe 4-Step Termination**: Polite close → Priority reduction → Thread suspension → Force termination
- **User Confirmation**: Interactive risk assessment dialogs
- **Dependency Analysis**: Intelligent termination ordering to prevent system instability
- **Protected Processes**: Configurable protection for critical system processes
- **Batch Termination**: Multi-process termination with optimal ordering

### 📊 System Monitoring
- **Real-time Metrics**: CPU, Memory, Disk, Network per process
- **Process Enumeration**: Complete process listing with detailed information
- **Sub-task Monitoring**: Thread-level monitoring and control
- **Resource Tracking**: Per-process resource utilization tracking

### 🛡️ Safety & Security
- **Risk Assessment**: Automatic risk level calculation for process termination
- **System Protection**: Prevents termination of critical system processes
- **Audit Logging**: Complete action logging for security review
- **Error Handling**: Comprehensive error management and recovery

### ⚡ Performance Optimization
- **Low Resource Usage**: Optimized for very low-resource machines
- **Lock-free Data Structures**: High-performance concurrent programming
- **Efficient Memory Layout**: Fixed-size structures for minimal overhead
- **Configurable Sampling**: Adjustable monitoring intervals

### Advanced Process Control
- **Safe Process Termination:** Graceful close → Priority reduction → Force termination
- **Resource Throttling:** CPU priority management and job object controls
- **Process Filtering:** Sort and search by name, CPU%, memory%, status
- **Real-time Updates:** Configurable refresh intervals (default 1s)

### Dashboard Features
- **Interactive Console UI:** CPU & memory charts with process table
- **Light/Dark Themes:** Configurable appearance
- **Persistent Settings:** User preferences saved across sessions
- **CSV/JSON Logging:** Metric history for analysis

### Low Resource Optimization
- **Minimal Footprint:** ≤5% CPU overhead (typical ≤2%)
- **Memory Efficient:** <50MB memory usage
- **Graceful Degradation:** Continues monitoring even with partial failures
- **No Admin Required:** Runs with standard user privileges

## 📁 Project Structure

```
project-1-404-brain-not-found/
├── src/
│   ├── core/                 # Core monitoring engine
│   │   ├── proc_enum.cpp     # Process enumeration
│   │   ├── sampler.cpp       # Metrics collection
│   │   ├── policy.cpp        # Decision engine
│   │   └── process_actions.cpp # Process management
│   ├── ui/                   # User interface
│   │   ├── dashboard.cpp     # Main dashboard
│   │   ├── console_ui.cpp    # Console interface
│   │   └── themes.cpp        # Theme management
│   └── utils/                # Utilities
│       ├── logger.cpp        # Logging system
│       ├── settings.cpp      # Configuration
│       └── json_helper.cpp   # JSON serialization
├── docs/                     # Documentation
├── tests/                    # Unit tests
├── build/                    # Build artifacts
└── Features/                 # Feature specifications
```

## 🛠️ Build Requirements

- **Compiler:** Visual Studio 2019+ or GCC 9+
- **Windows SDK:** Windows 10 SDK (10.0.19041.0+)
- **Dependencies:** 
  - Windows API (built-in)
  - nlohmann/json (header-only, included)
  - Console manipulation libraries

## 🏃 Quick Start

### Building the Application

```powershell
# Clone the repository
git clone https://github.com/DPCS3810/project-1-404-brain-not-found.git
cd project-1-404-brain-not-found

# Build using CMake
mkdir build && cd build
cmake ..
cmake --build . --config Release

# Or use Visual Studio
# Open SystemResourceMonitor.sln in Visual Studio
```

### Running the Monitor

```powershell
# Run the main executable
.\build\Release\SystemResourceMonitor.exe

# With custom refresh interval (milliseconds)
.\build\Release\SystemResourceMonitor.exe --refresh-interval 2000

# Enable verbose logging
.\build\Release\SystemResourceMonitor.exe --log-level debug
```

## 📊 Usage Examples

### Basic Monitoring
- Launch the application to see real-time system metrics
- Use arrow keys to navigate the process list
- Press 'S' to sort by different columns (CPU%, Memory%, Name, PID)
- Press 'F' to filter processes by name

### Process Management
- Select a process and press 'K' to terminate safely
- Press 'P' to change process priority
- Press 'D' to view detailed process information

### Configuration
- Press 'C' to access settings
- Adjust refresh interval, theme, logging options
- Settings are automatically saved to `%APPDATA%\SystemResourceMonitor\`

## 📋 Technical Specifications

### Performance Targets
- **CPU Overhead:** ≤5% (typical ≤2% at 1s interval)
- **Memory Usage:** <50MB baseline
- **UI Responsiveness:** No freeze >100ms per refresh
- **Startup Time:** <3 seconds on standard hardware

### Data Collection Method
- Uses Windows Performance Counters and APIs
- Delta calculations for rate computations
- Thread-safe metric collection with lock-free queues
- Graceful handling of access-denied scenarios

## 🔧 Configuration Options

### Settings File Location
`%APPDATA%\SystemResourceMonitor\settings.json`

### Available Settings
```json
{
  "refreshIntervalMs": 1000,
  "theme": "dark",
  "logEnabled": true,
  "logPath": "C:/Users/Name/AppData/Local/SysMon/logs",
  "maxProcessCount": 200,
  "enableGraphs": true
}
```

## 📈 Monitoring Capabilities

### CPU Monitoring
- Total CPU usage percentage
- Per-core usage breakdown
- Top CPU-consuming processes
- Historical usage graphs

### Memory Analysis
- Working set memory
- Private memory usage
- Page file utilization
- Memory leaks detection

### Disk Activity
- Read/Write bytes per second
- Active file operations
- Top disk-intensive processes

### Network Tracking
- Upload/Download rates
- Active connections
- Network-intensive applications

## 🛡️ Error Handling

The application implements comprehensive error handling:

- **Graceful Degradation:** Continues monitoring even if some metrics fail
- **Access Denied:** Shows placeholders for protected processes
- **Resource Exhaustion:** Automatically adjusts monitoring frequency
- **Unified Feedback:** Clear error messages with suggested actions

## 📚 Documentation

- [Architecture Guide](docs/architecture.md)
- [API Reference](docs/api-reference.md) 
- [Feature Specifications](Features/)
- [Deployment Guide](docs/deployment.md)
- [Troubleshooting](docs/troubleshooting.md)

## 🤝 Contributing

1. Fork the repository
2. Create a feature branch
3. Implement changes with proper documentation
4. Add unit tests for new functionality
5. Submit a pull request

## 📄 License

This project is part of the DPCS coursework at Ashoka University.

## 🏆 Features Implemented

- ✅ Real-time system metrics collection
- ✅ Process enumeration and management
- ✅ Safe process termination
- ✅ Console-based dashboard
- ✅ Configurable refresh intervals
- ✅ Settings persistence
- ✅ CSV/JSON logging
- ✅ Error handling and recovery
- ✅ Low resource optimization
- ✅ Theme support

## 🎮 Keyboard Shortcuts

| Key | Action |
|-----|--------|
| `↑/↓` | Navigate process list |
| `S` | Sort by column |
| `F` | Filter processes |
| `K` | Kill selected process |
| `P` | Change process priority |
| `D` | Process details |
| `C` | Settings |
| `T` | Toggle theme |
| `L` | Toggle logging |
| `Q` | Quit application |

---

**Note:** This application is designed for educational purposes and system administration. Use process termination features responsibly.