@echo off
echo Building System Resource Monitor UI Demo...
echo.

cd /d "%~dp0"

if not exist "build" (
    echo Creating build directory...
    mkdir build
)

cd build

echo Configuring project with CMake...
cmake ..

if %ERRORLEVEL% neq 0 (
    echo CMake configuration failed!
    pause
    exit /b %ERRORLEVEL%
)

echo Building project...
cmake --build . --config Release

if %ERRORLEVEL% neq 0 (
    echo Build failed!
    pause
    exit /b %ERRORLEVEL%
)

echo.
echo Build successful! The UI demo executable is located at:
echo %CD%\Release\UIDemo.exe
echo.
echo To run the demo, navigate to the Release folder and double-click UIDemo.exe
echo or run it from the command line.
echo.
pause