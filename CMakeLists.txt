cmake_minimum_required(VERSION 3.16)

project(SystemResourceMonitor 
    VERSION 1.0.0
    DESCRIPTION "Lightweight Windows System Resource Monitor"
    LANGUAGES CXX
)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Enable warnings and optimization for different build types
if(MSVC)
    set(CMAKE_CXX_FLAGS "/W4")
    set(CMAKE_CXX_FLAGS_DEBUG "/Od /Zi /MTd")
    set(CMAKE_CXX_FLAGS_RELEASE "/O2 /MT /DNDEBUG")
else()
    set(CMAKE_CXX_FLAGS "-Wall -Wextra -Wpedantic")
    set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")
endif()

# Platform-specific settings for Windows
if(WIN32)
    add_definitions(-DWIN32_LEAN_AND_MEAN)
    add_definitions(-DNOMINMAX)
    add_definitions(-D_WIN32_WINNT=0x0A00)  # Windows 10
endif()

# Include directories
include_directories(src)
include_directories(src/core)
include_directories(src/ui)
include_directories(src/utils)
include_directories(external)

# Create external directory for headers
file(MAKE_DIRECTORY ${CMAKE_SOURCE_DIR}/external)

# Core library - contains the monitoring engine
add_library(SysMonCore STATIC
    src/core/proc_enum.cpp
    src/core/process_actions.cpp
    src/core/process_dependency_analyzer.cpp
    src/core/process_watchdog.cpp
    src/core/metrics.cpp
)

# Utils library - contains utilities and helpers
add_library(SysMonUtils STATIC
    src/utils/settings.cpp
    src/utils/logger.cpp
    src/utils/json_helper.cpp
    src/utils/windows_helper.cpp
    src/utils/performance_counter.cpp
)

# UI library - contains the console interface
add_library(SysMonUI STATIC
    src/ui/dashboard.cpp
    src/ui/console_ui.cpp
    src/ui/themes.cpp
    src/ui/input_handler.cpp
    src/ui/chart_renderer.cpp
)

# Main executable
add_executable(SystemResourceMonitor
    src/main.cpp
    src/application.cpp
)

# Link libraries
target_link_libraries(SystemResourceMonitor 
    SysMonCore 
    SysMonUtils 
    SysMonUI
)

# Windows-specific libraries
if(WIN32)
    target_link_libraries(SystemResourceMonitor
        kernel32
        user32
        psapi
        pdh
        ws2_32
        iphlpapi
        advapi32
        version
        shell32
    )
endif()

# Include header files for better IDE integration
target_sources(SystemResourceMonitor PRIVATE
    src/core/proc_enum.h
    src/core/sampler.h
    src/core/policy.h
    src/core/process_actions.h
    src/core/metrics.h
    src/core/watchdog.h
    src/utils/settings.h
    src/utils/logger.h
    src/utils/json_helper.h
    src/utils/windows_helper.h
    src/utils/performance_counter.h
    src/ui/dashboard.h
    src/ui/console_ui.h
    src/ui/themes.h
    src/ui/input_handler.h
    src/ui/chart_renderer.h
    src/application.h
    src/common.h
)

# Compiler-specific optimizations
if(MSVC)
    # Enable multi-processor compilation
    target_compile_options(SystemResourceMonitor PRIVATE /MP)
    
    # Link-time optimization for release builds
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        target_compile_options(SystemResourceMonitor PRIVATE /GL)
        target_link_options(SystemResourceMonitor PRIVATE /LTCG)
    endif()
endif()

# Set output directories
set_target_properties(SystemResourceMonitor PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
)

# Copy configuration files to build directory
configure_file(
    ${CMAKE_SOURCE_DIR}/config/default_settings.json
    ${CMAKE_BINARY_DIR}/bin/default_settings.json
    COPYONLY
)

# Enable testing
enable_testing()

# Test executable
add_executable(SystemResourceMonitorTests
    tests/test_main.cpp
    tests/test_proc_enum.cpp
    tests/test_sampler.cpp
    tests/test_settings.cpp
    tests/test_logger.cpp
)

target_link_libraries(SystemResourceMonitorTests
    SysMonCore
    SysMonUtils
)

# Add test
add_test(NAME UnitTests COMMAND SystemResourceMonitorTests)

# Installation (optional)
install(TARGETS SystemResourceMonitor
    RUNTIME DESTINATION bin
)

install(FILES 
    ${CMAKE_BINARY_DIR}/bin/default_settings.json
    DESTINATION bin
)

# CPack for creating installers
set(CPACK_PACKAGE_NAME "SystemResourceMonitor")
set(CPACK_PACKAGE_VERSION_MAJOR ${PROJECT_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${PROJECT_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${PROJECT_VERSION_PATCH})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Lightweight Windows System Resource Monitor")
set(CPACK_PACKAGE_VENDOR "404-Brain not found")

include(CPack)

# Print build configuration
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Compiler: ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")