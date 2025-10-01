@echo off
setlocal EnableDelayedExpansion

echo.
echo ================================================
echo Windows System Resource Monitor - Installation
echo ================================================
echo.
echo Team: 404-Brain not found
echo Focus: Process Management and Safe Termination
echo.

REM Check if running as administrator
net session >nul 2>&1
if %errorlevel% neq 0 (
    echo Error: Administrator privileges required for installation
    echo Please right-click and select "Run as administrator"
    echo.
    pause
    exit /b 1
)

REM Check Windows version
for /f "tokens=4-5 delims=. " %%i in ('ver') do set VERSION=%%i.%%j
echo Detected Windows version: %VERSION%
if "%VERSION%" lss "10.0" (
    echo.
    echo Error: Windows 10 or later required
    echo Current version is not supported
    echo.
    pause
    exit /b 1
)

echo Windows version check: PASSED
echo.

REM Set installation directory
set INSTALL_DIR=%ProgramFiles%\SystemResourceMonitor
echo Installation directory: %INSTALL_DIR%

REM Create directories
echo Creating installation directories...
if not exist "%INSTALL_DIR%" mkdir "%INSTALL_DIR%"
if not exist "%INSTALL_DIR%\config" mkdir "%INSTALL_DIR%\config"
if not exist "%INSTALL_DIR%\logs" mkdir "%INSTALL_DIR%\logs"
if not exist "%INSTALL_DIR%\docs" mkdir "%INSTALL_DIR%\docs"

REM Copy executable (placeholder - will be created after compilation)
echo Copying application files...
if exist "SystemResourceMonitor.exe" (
    copy /Y "SystemResourceMonitor.exe" "%INSTALL_DIR%\"
    echo Executable: INSTALLED
) else (
    echo Warning: SystemResourceMonitor.exe not found
    echo Please compile the application first using BUILD_GUIDE.md
    echo Creating placeholder for manual copy...
    echo Compile the source code and copy SystemResourceMonitor.exe to this location > "%INSTALL_DIR%\README_FIRST.txt"
)

REM Copy configuration files
if exist "config\default_settings.json" (
    copy /Y "config\default_settings.json" "%INSTALL_DIR%\config\"
    echo Configuration: INSTALLED
) else (
    echo Warning: Configuration file not found, creating default...
    echo {> "%INSTALL_DIR%\config\default_settings.json"
    echo   "monitoring": {>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "processListInterval": 1000,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "metricsInterval": 500,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "enableCaching": true>> "%INSTALL_DIR%\config\default_settings.json"
    echo   },>> "%INSTALL_DIR%\config\default_settings.json"
    echo   "termination": {>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "requireConfirmation": true,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "politeCloseTimeout": 5000,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "priorityReductionTimeout": 2000,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "maxRestartAttempts": 3>> "%INSTALL_DIR%\config\default_settings.json"
    echo   },>> "%INSTALL_DIR%\config\default_settings.json"
    echo   "protection": {>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "allowSystemProcessTermination": false,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "protectedProcesses": [>> "%INSTALL_DIR%\config\default_settings.json"
    echo       "System", "Registry", "csrss.exe", "services.exe", "lsass.exe">> "%INSTALL_DIR%\config\default_settings.json"
    echo     ]>> "%INSTALL_DIR%\config\default_settings.json"
    echo   },>> "%INSTALL_DIR%\config\default_settings.json"
    echo   "logging": {>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "level": "INFO",>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "enableFileLogging": true,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "enableCSVExport": true,>> "%INSTALL_DIR%\config\default_settings.json"
    echo     "maxLogFileSizeMB": 10>> "%INSTALL_DIR%\config\default_settings.json"
    echo   }>> "%INSTALL_DIR%\config\default_settings.json"
    echo }>> "%INSTALL_DIR%\config\default_settings.json"
    echo Configuration: CREATED DEFAULT
)

REM Copy documentation
echo Copying documentation...
if exist "README.md" copy /Y "README.md" "%INSTALL_DIR%\docs\"
if exist "BUILD_GUIDE.md" copy /Y "BUILD_GUIDE.md" "%INSTALL_DIR%\docs\"
if exist "IMPLEMENTATION_SUMMARY.md" copy /Y "IMPLEMENTATION_SUMMARY.md" "%INSTALL_DIR%\docs\"

REM Create Start Menu shortcut
echo Creating Start Menu shortcut...
powershell "$WshShell = New-Object -comObject WScript.Shell; $Shortcut = $WshShell.CreateShortcut('%ProgramData%\Microsoft\Windows\Start Menu\Programs\System Resource Monitor.lnk'); $Shortcut.TargetPath = '%INSTALL_DIR%\SystemResourceMonitor.exe'; $Shortcut.WorkingDirectory = '%INSTALL_DIR%'; $Shortcut.Description = 'Windows System Resource Monitor - Process Management'; $Shortcut.Save()"

REM Create desktop shortcut (optional)
set /p CREATE_DESKTOP="Create desktop shortcut? (Y/N): "
if /i "%CREATE_DESKTOP%"=="Y" (
    powershell "$WshShell = New-Object -comObject WScript.Shell; $Shortcut = $WshShell.CreateShortcut('%USERPROFILE%\Desktop\System Resource Monitor.lnk'); $Shortcut.TargetPath = '%INSTALL_DIR%\SystemResourceMonitor.exe'; $Shortcut.WorkingDirectory = '%INSTALL_DIR%'; $Shortcut.Description = 'Windows System Resource Monitor - Process Management'; $Shortcut.Save()"
    echo Desktop shortcut: CREATED
)

REM Create uninstaller
echo Creating uninstaller...
echo @echo off > "%INSTALL_DIR%\uninstall.bat"
echo echo Uninstalling System Resource Monitor... >> "%INSTALL_DIR%\uninstall.bat"
echo taskkill /f /im SystemResourceMonitor.exe 2^>nul >> "%INSTALL_DIR%\uninstall.bat"
echo rmdir /s /q "%INSTALL_DIR%" >> "%INSTALL_DIR%\uninstall.bat"
echo del "%ProgramData%\Microsoft\Windows\Start Menu\Programs\System Resource Monitor.lnk" 2^>nul >> "%INSTALL_DIR%\uninstall.bat"
echo del "%USERPROFILE%\Desktop\System Resource Monitor.lnk" 2^>nul >> "%INSTALL_DIR%\uninstall.bat"
echo echo Uninstallation complete. >> "%INSTALL_DIR%\uninstall.bat"
echo pause >> "%INSTALL_DIR%\uninstall.bat"

echo.
echo ================================================
echo Installation Summary
echo ================================================
echo Installation Directory: %INSTALL_DIR%
echo Configuration: %INSTALL_DIR%\config\default_settings.json
echo Logs Directory: %INSTALL_DIR%\logs
echo Documentation: %INSTALL_DIR%\docs
echo.
echo Shortcuts Created:
echo - Start Menu: Yes
if /i "%CREATE_DESKTOP%"=="Y" echo - Desktop: Yes
echo.
echo ================================================
echo Next Steps
echo ================================================
echo 1. If executable not found, compile source code using BUILD_GUIDE.md
echo 2. Copy SystemResourceMonitor.exe to %INSTALL_DIR%
echo 3. Run application from Start Menu or:
echo    "%INSTALL_DIR%\SystemResourceMonitor.exe"
echo.
echo 4. For best functionality, always run as Administrator
echo.
echo Key Features Available:
echo - Safe process termination with 4-step sequence
echo - User confirmation with risk assessment
echo - Protected process management
echo - Real-time system monitoring
echo - Comprehensive logging and audit trails
echo.
echo To uninstall: Run "%INSTALL_DIR%\uninstall.bat"
echo.
pause