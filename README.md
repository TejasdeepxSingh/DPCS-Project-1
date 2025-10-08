# System Resource Monitor UI Demo

This is a UI-focused project containing a demonstration of system resource monitoring interface components built with ImGui and DirectX 11.

## 🎯 Features

- **Real-time System Metrics Display**: CPU usage, memory consumption, disk I/O, and network statistics
- **Process List Table**: Shows running processes with PID, CPU usage, and memory consumption
- **Interactive ImGui Interface**: Modern, responsive graphical user interface
- **Sample Data Animation**: Demonstrates dynamic updates with simulated system data
- **Built-in ImGui Demo**: Access to full ImGui demo window for reference

## 🚀 Quick Start

### Option 1: Use Build Script (Recommended)
1. Double-click `build_ui_demo.bat` in the project root
2. Wait for the build to complete
3. Navigate to `build\Release\` and run `UIDemo.exe`

### Option 2: Manual Build
```bash
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

Then run: `build\Release\UIDemo.exe`

## 📋 Requirements

- **OS**: Windows 10/11
- **Compiler**: Visual Studio 2019+ or compatible C++ compiler
- **CMake**: Version 3.16 or higher
- **DirectX 11**: Included with Windows SDK

## 🎮 Using the Demo

When you run `UIDemo.exe`, you'll see:

1. **System Resource Monitor Window**: 
   - Real-time CPU and memory usage bars
   - Disk I/O and network statistics
   - Process list with sortable columns
   - Animated data showing system changes

2. **ImGui Demo Window**: 
   - Full ImGui component showcase
   - Can be closed or used for reference

The demo uses simulated data that changes over time to demonstrate how the UI would look with real system monitoring data.

## 📁 Project Structure

```
System Resource Monitor UI/
├── build_ui_demo.bat       # One-click build script
├── CMakeLists.txt          # Build configuration
├── src/
│   ├── ui_demo_main.cpp   # Main demo application
│   ├── ui/                # UI component library
│   ├── gui/               # ImGui interface components  
│   ├── core/              # Minimal data structures
│   └── utils/             # Utility functions (stubs)
└── external/imgui/        # Dear ImGui library
```

## 🔧 Customization

This UI framework can be easily extended to:
- Connect to real system monitoring backends
- Add new metrics and charts
- Implement different themes and layouts
- Add process management features
- Include system alerts and notifications

The code is designed to be modular and easy to integrate with actual system monitoring logic.

## 🎨 UI Components

- **Progress Bars**: For CPU and memory usage visualization
- **Data Tables**: Sortable process information
- **Real-time Updates**: Smooth animation of changing values
- **Responsive Layout**: Adapts to window resizing
- **Dark Theme**: Professional, easy-on-the-eyes interface

## 🔍 Technical Details

- **Framework**: Dear ImGui with DirectX 11 backend
- **Language**: C++17
- **Architecture**: Modular UI components with clean interfaces
- **Performance**: Optimized for real-time updates
- **Cross-platform**: Core UI code portable to other platforms