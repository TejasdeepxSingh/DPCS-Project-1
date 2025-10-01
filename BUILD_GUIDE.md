# Build and Deployment Guide
## Windows System Resource Monitor

This guide provides comprehensive instructions for building and deploying the Windows System Resource Monitor application.

## 🛠️ Build Requirements

### Minimum System Requirements
- Windows 10 (64-bit) or later
- 2GB RAM minimum (4GB recommended)
- 100MB free disk space
- Administrator privileges (for process management features)

### Compiler Options (Choose One)

#### Option 1: Visual Studio 2019/2022 (Recommended)
- **Download**: [Visual Studio Community](https://visualstudio.microsoft.com/downloads/)
- **Required Workloads**: "Desktop development with C++"
- **Components Needed**:
  - MSVC v143 compiler toolset
  - Windows 10/11 SDK
  - CMake tools for Visual Studio

#### Option 2: Visual Studio Build Tools
- **Download**: [Build Tools for Visual Studio](https://visualstudio.microsoft.com/downloads/#build-tools-for-visual-studio-2022)
- **Components**: C++ build tools, Windows SDK

#### Option 3: MinGW-w64 (Alternative)
- **Download**: [MSYS2](https://www.msys2.org/) or [MinGW-w64](https://www.mingw-w64.org/)
- **Note**: Ensure full installation with C++ standard library

#### Option 4: Clang/LLVM
- **Download**: [LLVM](https://llvm.org/builds/)
- **Additional**: Windows SDK required

## 🚀 Build Instructions

### Method 1: Visual Studio IDE
1. Open `project-1-404-brain-not-found.sln` (or create from CMake)
2. Select "Release" configuration and "x64" platform
3. Build → Build Solution (Ctrl+Shift+B)
4. Executable will be in `x64/Release/SystemResourceMonitor.exe`

### Method 2: Command Line with CMake
```cmd
# Open Developer Command Prompt for VS
mkdir build
cd build
cmake .. -G "Visual Studio 16 2019" -A x64
cmake --build . --config Release
```

### Method 3: Direct Compilation with MSVC
```cmd
# Setup environment
"C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"

# Create directories
mkdir build\obj\core
mkdir build\obj\utils

# Compile core sources
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\core\metrics.cpp /Fo:build\obj\core\metrics.obj
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\core\proc_enum.cpp /Fo:build\obj\core\proc_enum.obj
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\core\process_actions.cpp /Fo:build\obj\core\process_actions.obj
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\core\process_dependency_analyzer.cpp /Fo:build\obj\core\process_dependency_analyzer.obj
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\core\process_watchdog.cpp /Fo:build\obj\core\process_watchdog.obj

# Compile utils
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\utils\logger.cpp /Fo:build\obj\utils\logger.obj
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\utils\windows_helper.cpp /Fo:build\obj\utils\windows_helper.obj

# Compile application
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\main.cpp /Fo:build\obj\main.obj
cl /std:c++17 /EHsc /O2 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0A00 /Isrc /Isrc\core /Isrc\utils /c src\application.cpp /Fo:build\obj\application.obj

# Link executable
link /OUT:SystemResourceMonitor.exe build\obj\core\*.obj build\obj\utils\*.obj build\obj\*.obj kernel32.lib user32.lib psapi.lib pdh.lib ws2_32.lib iphlpapi.lib advapi32.lib
```

### Method 4: MinGW-w64 (If properly installed)
```bash
# Ensure proper MinGW-w64 installation with all components
mkdir -p build/obj/core build/obj/utils

# Compile with g++
g++ -std=c++17 -Wall -Wextra -O2 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -Isrc -Isrc/core -Isrc/utils -c src/core/metrics.cpp -o build/obj/core/metrics.o
g++ -std=c++17 -Wall -Wextra -O2 -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 -Isrc -Isrc/core -Isrc/utils -c src/core/proc_enum.cpp -o build/obj/core/proc_enum.o
# ... (continue for all source files)

# Link
g++ build/obj/core/*.o build/obj/utils/*.o build/obj/*.o -o SystemResourceMonitor.exe -lkernel32 -luser32 -lpsapi -lpdh -lws2_32 -liphlpapi -ladvapi32
```

## 🔧 Troubleshooting Common Build Issues

### Issue: "CreateProcess: No such file or directory"
**Cause**: Missing MinGW components or incomplete installation
**Solution**: 
1. Reinstall MinGW-w64 through MSYS2: https://www.msys2.org/
2. Use Visual Studio Build Tools instead
3. Verify all components installed: `pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-gdb`

### Issue: "Cannot find windows.h"
**Cause**: Missing Windows SDK
**Solution**: Install Windows 10/11 SDK from Visual Studio Installer

### Issue: "Unresolved external symbol"
**Cause**: Missing library links
**Solution**: Ensure all required libraries are linked:
- kernel32.lib, user32.lib, psapi.lib, pdh.lib, ws2_32.lib, iphlpapi.lib, advapi32.lib

### Issue: "std::thread not found"
**Cause**: Compiler not in C++11+ mode or missing pthread
**Solution**: 
- Add `-std=c++17` flag
- For MinGW: Add `-pthread` flag
- Ensure complete C++ standard library installation

## 📦 Deployment Package Creation

### Required Files
```
SystemResourceMonitor/
├── SystemResourceMonitor.exe          # Main executable
├── config/
│   └── default_settings.json         # Configuration file
├── docs/
│   ├── README.md                      # User documentation
│   ├── BUILD_GUIDE.md                 # This file
│   └── IMPLEMENTATION_SUMMARY.md      # Technical documentation
├── LICENSE                            # License file
└── install.bat                        # Installation script
```

### Installation Script (install.bat)
```batch
@echo off
echo Installing Windows System Resource Monitor...

REM Check Windows version
for /f "tokens=4-5 delims=. " %%i in ('ver') do set VERSION=%%i.%%j
if "%version%" lss "10.0" (
    echo Error: Windows 10 or later required
    pause
    exit /b 1
)

REM Create application directory
set INSTALL_DIR=%ProgramFiles%\SystemResourceMonitor
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"

REM Copy files
copy /Y SystemResourceMonitor.exe "%INSTALL_DIR%\"
if not exist "%INSTALL_DIR%\config" mkdir "%INSTALL_DIR%\config"
copy /Y config\default_settings.json "%INSTALL_DIR%\config\"

REM Create Start Menu shortcut
echo Creating shortcuts...
powershell "$WshShell = New-Object -comObject WScript.Shell; $Shortcut = $WshShell.CreateShortcut(\"$env:ProgramData\Microsoft\Windows\Start Menu\Programs\System Resource Monitor.lnk\"); $Shortcut.TargetPath = \"%INSTALL_DIR%\SystemResourceMonitor.exe\"; $Shortcut.Save()"

echo Installation complete!
echo Run from Start Menu or: "%INSTALL_DIR%\SystemResourceMonitor.exe"
pause
```

## 🚀 Alternative Deployment: Portable Version

Create a portable version that doesn't require installation:

### Portable Package Structure
```
SystemResourceMonitor-Portable/
├── SystemResourceMonitor.exe
├── config/
│   └── settings.json
├── logs/                              # Auto-created
├── README.txt
└── run.bat
```

### Portable Runner Script (run.bat)
```batch
@echo off
echo Starting System Resource Monitor...
echo.
echo Main Focus: Process Management and Termination
echo - Safe process termination with 4-step sequence
echo - User confirmation with risk assessment  
echo - Protected process management
echo - Real-time system monitoring
echo.

REM Check for admin rights
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Warning: Administrator privileges recommended for full functionality
    echo Some process management features may be limited
    echo.
)

REM Start application
SystemResourceMonitor.exe %*

if %errorlevel% neq 0 (
    echo.
    echo Application exited with error code: %errorlevel%
    pause
)
```

## ⚡ Quick Start for End Users

### For Users with Visual Studio
1. Clone repository: `git clone https://github.com/DPCS3810/project-1-404-brain-not-found.git`
2. Open in Visual Studio
3. Build in Release mode
4. Run executable

### For Users without Development Tools
1. Download portable package
2. Extract to desired location
3. Run `run.bat` as Administrator
4. Use application for process management

## 🎯 Key Features Available After Build

### Process Management (Main Focus)
- **Safe Termination**: 4-step process termination sequence
- **Risk Assessment**: Automatic risk level calculation
- **User Confirmation**: Interactive confirmation dialogs
- **Batch Operations**: Multi-process termination with dependency analysis
- **Protected Processes**: Configurable system process protection

### System Monitoring
- **Real-time Metrics**: CPU, Memory, Disk, Network per process
- **Process Details**: Complete process information with resource usage
- **Thread Monitoring**: Thread-level control and monitoring
- **System Overview**: Overall system resource utilization

### Safety Features
- **Dependency Analysis**: Prevents cascading system failures
- **Audit Logging**: Complete action logging for security
- **Error Recovery**: Comprehensive error handling and recovery
- **Low Resource Mode**: Optimized for low-resource systems

## 📞 Support and Issues

If you encounter build issues:
1. Check Windows version compatibility (Windows 10+ required)
2. Verify compiler installation and environment setup
3. Ensure all required Windows SDKs are installed
4. Check antivirus software isn't blocking compilation
5. Try alternative compiler (Visual Studio vs MinGW)

The application source code is complete and functional - build issues are typically environment-related and can be resolved with proper compiler setup.