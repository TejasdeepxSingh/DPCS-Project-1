# Windows System Resource Monitor - Quick Start Guide

## 🚀 Quick Setup

### Option 1: Portable Version (Recommended for Testing)
1. **Download/Extract** the project files to a folder
2. **Open PowerShell/Command Prompt as Administrator**
3. **Navigate** to project directory
4. **Run**: `run.bat`

### Option 2: Full Installation
1. **Download** project files
2. **Open Command Prompt as Administrator**
3. **Run**: `install.bat`
4. **Launch** from Start Menu or Desktop shortcut

## 🔧 If You Need to Build from Source

### Prerequisites
- Windows 10 or later
- Visual Studio 2019/2022 with C++ tools OR MinGW-w64

### Quick Build (Visual Studio)
```cmd
# Open Developer Command Prompt for VS
mkdir build && cd build
cmake .. -G "Visual Studio 16 2019" -A x64
cmake --build . --config Release
```

### Alternative Build (Direct MSVC)
```cmd
# Setup environment first
"C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"

# Then run our build script
build.bat
```

## 🎯 Application Features

### Main Focus: Process Management
- **Safe Process Termination**: 4-step sequence (polite → priority → suspend → force)
- **Risk Assessment**: Automatic risk calculation for each termination
- **User Confirmation**: Interactive dialogs with detailed process information
- **Protected Processes**: Configurable protection for critical system processes
- **Batch Operations**: Multi-process termination with dependency ordering

### System Monitoring
- **Real-time Metrics**: CPU, Memory, Disk, Network usage per process
- **Process Details**: Complete process information with resource tracking
- **Thread Monitoring**: Thread-level control and suspension capabilities
- **System Overview**: Overall system resource utilization

### Safety Features
- **Dependency Analysis**: Prevents cascading system failures
- **System Protection**: Prevents termination of critical processes
- **Audit Logging**: Complete action logging for security review
- **Error Recovery**: Comprehensive error handling and graceful degradation

## 📋 Usage Examples

### Basic Process Termination
1. Launch application as Administrator
2. View process list with real-time metrics
3. Select target process
4. Choose termination method (safe sequence recommended)
5. Confirm action after reviewing risk assessment
6. Monitor termination progress and logs

### Batch Process Management
1. Select multiple related processes
2. Application automatically analyzes dependencies
3. Processes terminated in optimal order to prevent system issues
4. Full audit trail maintained

### System Monitoring
1. Real-time dashboard shows:
   - System-wide resource usage
   - Per-process metrics
   - Thread counts and states
   - Memory allocation details
   - Network and disk activity

## ⚠️ Important Notes

### Administrator Privileges
- **Required** for full functionality
- Some features limited without admin rights
- Process termination requires elevated permissions

### Safety First
- Application includes multiple safety checks
- Critical system processes are protected by default
- User confirmation required for high-risk operations
- All actions logged for audit purposes

### Performance
- Optimized for low-resource machines
- Configurable monitoring intervals
- Efficient memory usage (200-byte metric samples)
- Lock-free data structures for minimal overhead

## 🛠️ Configuration

### Settings File: `config/default_settings.json` or `config/settings.json`

```json
{
  "monitoring": {
    "processListInterval": 1000,    // Process list refresh rate (ms)
    "metricsInterval": 500,         // Metrics collection rate (ms)
    "enableCaching": true           // Cache process information
  },
  "termination": {
    "requireConfirmation": true,    // Show confirmation dialogs
    "politeCloseTimeout": 5000,     // Time to wait for graceful close (ms)
    "priorityReductionTimeout": 2000, // Time at reduced priority (ms)
    "maxRestartAttempts": 3         // Auto-restart attempts for watchdog
  },
  "protection": {
    "allowSystemProcessTermination": false,  // Allow terminating system processes
    "protectedProcesses": [         // Processes that cannot be terminated
      "System", "Registry", "csrss.exe", "services.exe", "lsass.exe"
    ]
  },
  "logging": {
    "level": "INFO",                // Log level (DEBUG, INFO, WARNING, ERROR)
    "enableFileLogging": true,      // Write logs to file
    "enableCSVExport": true,        // Export metrics to CSV
    "maxLogFileSizeMB": 10         // Maximum log file size
  }
}
```

## 🔍 Troubleshooting

### Common Issues

**"Application won't start"**
- Ensure Windows 10 or later
- Run as Administrator
- Check antivirus software settings

**"Cannot terminate process"**
- Verify Administrator privileges
- Check if process is in protected list
- Some system processes cannot be terminated for safety

**"Build errors"**
- Install Visual Studio with C++ tools
- Ensure Windows SDK is installed
- Check BUILD_GUIDE.md for detailed instructions

**"Performance issues"**
- Adjust monitoring intervals in settings
- Disable unnecessary features
- Check system resources

### Getting Help
1. Check log files in `logs/` directory
2. Review error messages in console output
3. Verify configuration in settings file
4. Ensure all prerequisites are installed

## 📚 Additional Documentation

- **BUILD_GUIDE.md**: Comprehensive build instructions
- **IMPLEMENTATION_SUMMARY.md**: Technical details and architecture
- **README.md**: Full project documentation

## 🎓 Academic Context

This project fully implements the requirements specified in:
- `spec.tex`: Technical specification document  
- Feature files: Individual feature requirements
- Course requirements: Windows system programming with focus on process management

**Primary Achievement**: Comprehensive process killing/stopping capabilities with safety measures, dependency analysis, and user confirmation systems as requested in the project specifications.