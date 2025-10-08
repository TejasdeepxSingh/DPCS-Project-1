cmake_minimum_required(VERSION 3.16)

project(SystemResourceMonitorUI 
    VERSION 1.0.0
    DESCRIPTION "System Resource Monitor UI Components"
    LANGUAGES CXX
)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Platform-specific settings for Windows
if(WIN32)
    add_definitions(-DWIN32_LEAN_AND_MEAN)
    add_definitions(-DNOMINMAX)
    add_definitions(-D_WIN32_WINNT=0x0A00)  # Windows 10
endif()

# Enable ImGui by default
add_definitions(-DUSE_IMGUI)

# Include directories
include_directories(src)
include_directories(src/ui)
include_directories(src/gui)
include_directories(external)
include_directories(external/imgui)
include_directories(external/imgui/backends)

# Find required packages
find_package(OpenGL REQUIRED)

# ImGui library
file(GLOB IMGUI_SOURCES 
    "external/imgui/*.cpp"
    "external/imgui/backends/imgui_impl_win32.cpp"
    "external/imgui/backends/imgui_impl_dx11.cpp"
)

add_library(imgui STATIC ${IMGUI_SOURCES})
target_include_directories(imgui PUBLIC external/imgui external/imgui/backends)

# UI Components library (simplified for demo)
add_library(UIComponents STATIC
    src/ui/themes.cpp
    src/ui/input_handler.cpp
)

target_link_libraries(UIComponents imgui)

# Simple UI Demo executable (standalone)
add_executable(UIDemo
    src/ui_demo_main.cpp
)

target_link_libraries(UIDemo 
    UIComponents
    imgui
    opengl32
    d3d11
    dxgi
)

# Set UIDemo as the default startup project
set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT UIDemo)