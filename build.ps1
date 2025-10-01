# Simple Build Script for Windows System Resource Monitor
# 
# This script provides a quick way to build the project with different configurations

param(
    [string]$Configuration = "Release",
    [string]$Compiler = "gcc", 
    [switch]$Clean,
    [switch]$Install,
    [switch]$Test,
    [switch]$Gui,
    [switch]$Help
)

function Initialize-ClangMsvcEnvironment {
    param(
        [string]$Architecture = "x64"
    )

    if ($env:INCLUDE -and $env:LIB -and $env:LIBPATH -and $env:Path -match "Microsoft Visual Studio") {
        return
    }

    $vsWherePath = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio/Installer/vswhere.exe"
    if (-not (Test-Path $vsWherePath)) {
        Write-Warning "vswhere.exe not found. Skipping MSVC environment initialization."
        return
    }

    $vsInstallPath = & $vsWherePath -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $vsInstallPath) {
        Write-Warning "Unable to locate Visual Studio Build Tools installation."
        return
    }

    $vcvars = Join-Path $vsInstallPath "VC/Auxiliary/Build/vcvarsall.bat"
    if (-not (Test-Path $vcvars)) {
        Write-Warning "vcvarsall.bat not found at $vcvars."
        return
    }

    $cmdArgs = "`"$vcvars`" $Architecture && set"
    $envDump = & cmd.exe /c $cmdArgs

    foreach ($line in $envDump) {
        if ($line -match '^(.*?)=(.*)$') {
            $name = $matches[1]
            $value = $matches[2]
            [System.Environment]::SetEnvironmentVariable($name, $value, 'Process')
        }
    }
}

function Show-Help {
    Write-Host "Windows System Resource Monitor Build Script"
    Write-Host ""
    Write-Host "Usage: .\build.ps1 [OPTIONS]"
    Write-Host ""
    Write-Host "Options:"
    Write-Host "  -Configuration <Release|Debug>  Build configuration (default: Release)"
    Write-Host "  -Compiler <gcc|clang>           Compiler to use (default: gcc)"
    Write-Host "  -Clean                          Clean build directory first"
    Write-Host "  -Install                        Install after building"
    Write-Host "  -Test                           Run tests after building"
    Write-Host "  -Gui                            Enable experimental ImGui GUI (adds -DUSE_IMGUI)"
    Write-Host "  -Help                           Show this help message"
    Write-Host ""
    Write-Host "Examples:"
    Write-Host "  .\build.ps1                     # Build with default settings"
    Write-Host "  .\build.ps1 -Clean              # Clean build"
    Write-Host "  .\build.ps1 -Configuration Debug # Debug build"
    Write-Host "  .\build.ps1 -Test               # Build and test"
}

if ($Help) {
    Show-Help
    exit 0
}

Write-Host "Windows System Resource Monitor Build Script" -ForegroundColor Cyan
Write-Host "=============================================" -ForegroundColor Cyan

# Validate configuration
if ($Configuration -notin @("Release", "Debug")) {
    Write-Error "Invalid configuration: $Configuration. Use 'Release' or 'Debug'."
    exit 1
}

# Validate compiler
if ($Compiler -notin @("gcc", "clang")) {
    Write-Error "Invalid compiler: $Compiler. Use 'gcc' or 'clang'."
    exit 1
}

# Check if compiler is available
$compilerExe = if ($Compiler -eq "gcc") { "g++" } else { "clang++" }
try {
    $null = Get-Command $compilerExe -ErrorAction Stop
    Write-Host "Using compiler: $compilerExe" -ForegroundColor Green
} catch {
    Write-Error "Compiler '$compilerExe' not found. Please install MinGW-w64 or Clang."
    Write-Host "MinGW-w64 download: https://www.mingw-w64.org/downloads/"
    Write-Host "LLVM/Clang download: https://releases.llvm.org/download.html"
    exit 1
}

# Set build target based on configuration
$Target = if ($Configuration -eq "Debug") { "debug" } else { "all" }

# Clean if requested
if ($Clean) {
    Write-Host "Cleaning build directory..." -ForegroundColor Yellow
    if (Test-Path "build") {
        Remove-Item -Recurse -Force "build"
    }
    Write-Host "Clean completed." -ForegroundColor Green
}

# Create build directory
if (-not (Test-Path "build")) {
    New-Item -ItemType Directory -Path "build" | Out-Null
}

# Build the project
Write-Host "Building $Configuration configuration with $Compiler..." -ForegroundColor Yellow

try {
    if ($Compiler -eq "gcc") {
        # Use Makefile for GCC
        $env:CXX = "g++"
        $makeCommand = Get-Command make -ErrorAction SilentlyContinue
        if (-not $makeCommand) {
            $makeCommand = Get-Command mingw32-make -ErrorAction SilentlyContinue
        }
        if (-not $makeCommand) {
            throw "GNU Make (make or mingw32-make) not found in PATH."
        }
        if ($Gui) {
            & $makeCommand.Source $Target USE_IMGUI=1
        } else {
            & $makeCommand.Source $Target
        }
    } else {
        # Use CMake for Clang (if CMakeLists.txt exists) or fallback to manual compilation
        $cmakeAvailable = Get-Command cmake -ErrorAction SilentlyContinue
        if ((Test-Path "CMakeLists.txt") -and $cmakeAvailable) {
            & cmake -B build -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_BUILD_TYPE=$Configuration
            & cmake --build build --config $Configuration
        } else {
            if ((Test-Path "CMakeLists.txt") -and -not $cmakeAvailable) {
                Write-Host "CMakeLists.txt detected but 'cmake' not available. Falling back to manual clang++ compilation." -ForegroundColor Yellow
            } else {
                Write-Host "CMakeLists.txt not found, using manual compilation for Clang..." -ForegroundColor Yellow
            }
            # Manual compilation for Clang
            Initialize-ClangMsvcEnvironment -Architecture "x64"
            $clangCommand = Get-Command clang++ -ErrorAction SilentlyContinue
            if (-not $clangCommand) {
                throw "Unable to locate clang++ after initial detection"
            }
            $clangBin = Split-Path -Parent $clangCommand.Source
            $llvmRoot = Split-Path -Parent $clangBin
            $libDir = Join-Path $llvmRoot "lib"
            $libcxxInclude = Join-Path $llvmRoot "include/c++/v1"
            $clangIncludeRoot = Join-Path $libDir "clang"
            $builtinInclude = $null
            if (Test-Path $clangIncludeRoot) {
                $builtinInclude = Get-ChildItem $clangIncludeRoot -Directory | Sort-Object Name -Descending | Select-Object -First 1
            }
            $flagArgs = if ($Configuration -eq "Debug") {
                @("-std=c++17", "-Wall", "-Wextra", "-g", "-O0", "-DDEBUG", "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX", "-D_WIN32_WINNT=0x0A00", "-D_CRT_SECURE_NO_WARNINGS")
            } else {
                @("-std=c++17", "-Wall", "-Wextra", "-O2", "-DNDEBUG", "-DWIN32_LEAN_AND_MEAN", "-DNOMINMAX", "-D_WIN32_WINNT=0x0A00", "-D_CRT_SECURE_NO_WARNINGS")
            }
            if ($Gui) { $flagArgs += "-DUSE_IMGUI" }
            $flagArgs += @("-fuse-ld=lld")
            $includeArgs = @("-Isrc", "-Isrc/core", "-Isrc/ui", "-Isrc/utils", "-Iexternal")
            $usingLibcxx = $false
            if (Test-Path $libcxxInclude) {
                $flagArgs += "-stdlib=libc++"
                $includeArgs += @("-isystem", $libcxxInclude)
                $usingLibcxx = $true
            } else {
                Write-Host "LLVM libc++ headers not found at $libcxxInclude. Falling back to MSVC standard library." -ForegroundColor DarkYellow
            }
            if ($builtinInclude -and (Test-Path $builtinInclude.FullName)) {
                $includeArgs += @("-isystem", (Join-Path $builtinInclude.FullName "include"))
            }
            if (-not $usingLibcxx -and $env:INCLUDE) {
                $msvcIncludePaths = $env:INCLUDE -split ';' | Where-Object { $_ -and (Test-Path $_) }
                foreach ($path in $msvcIncludePaths) {
                    $includeArgs += @("-isystem", $path)
                }
            }
            $libArgs = @("-lkernel32", "-luser32", "-lpsapi", "-lpdh", "-lws2_32", "-liphlpapi", "-ladvapi32")
            if ($usingLibcxx -and (Test-Path $libDir)) {
                $libArgs = @("-L`"$libDir`"") + $libArgs + @("-lc++", "-lc++abi", "-lunwind")
            } elseif ($usingLibcxx) {
                Write-Warning "LLVM library directory not found at $libDir. Linking may fail."
            }
            if (-not $usingLibcxx -and $env:LIB) {
                $msvcLibPaths = $env:LIB -split ';' | Where-Object { $_ -and (Test-Path $_) }
                foreach ($path in $msvcLibPaths) {
                    $libArgs += "-L`"$path`""
                }
            }
            
            $sources = @(
                "src/main.cpp",
                "src/application.cpp", 
                "src/core/metrics.cpp",
                "src/core/proc_enum.cpp",
                "src/core/process_actions.cpp",
                "src/core/process_dependency_analyzer.cpp",
                "src/core/process_watchdog.cpp",
                "src/utils/json_helper.cpp",
                "src/utils/logger.cpp",
                "src/utils/windows_helper.cpp",
                "src/ui/dashboard.cpp",
                "src/ui/dashboard_extended.cpp"
            )
            if ($Gui) { $sources += "src/gui/gui_loop.cpp" }
            
            $output = "build/SystemResourceMonitor.exe"
            
            & clang++ @flagArgs @includeArgs $sources @libArgs -o $output

            if ($LASTEXITCODE -ne 0) {
                throw "Failed to compile SystemResourceMonitor.exe"
            }

            # Build helper CLI used by BDD scenarios
            $testSources = @(
                "tests/json_helper_cli.cpp",
                "src/core/metrics.cpp",
                "src/utils/json_helper.cpp",
                "src/utils/logger.cpp",
                "src/utils/windows_helper.cpp"
            )

            $testOutput = "build/json_helper_cli.exe"
            & clang++ @flagArgs @includeArgs $testSources @libArgs -o $testOutput

            # Ensure required clang runtime DLLs are available next to the binaries
            if ($clangCommand -and $usingLibcxx) {
                $clangBin = Split-Path -Parent $clangCommand.Source
                $runtimeDlls = @("libc++.dll", "libunwind.dll")
                if (Test-Path (Join-Path $clangBin "libc++abi.dll")) {
                    $runtimeDlls += "libc++abi.dll"
                }
                foreach ($dll in $runtimeDlls) {
                    $sourceDll = Join-Path $clangBin $dll
                    if (Test-Path $sourceDll) {
                        Copy-Item $sourceDll "build" -Force
                    } else {
                        Write-Warning "Expected clang runtime '${dll}' not found at ${sourceDll}. Executable may require manual installation of LLVM runtime."
                    }
                }
            } elseif (-not $usingLibcxx) {
                Write-Host "MSVC standard library in use; no additional clang runtime DLLs required." -ForegroundColor DarkYellow
            } else {
                Write-Warning "Unable to locate clang++ command to copy runtime DLLs."
            }
            if ($LASTEXITCODE -ne 0) {
                throw "Failed to compile json_helper_cli.exe"
            }
        }
    }
    
    if ($LASTEXITCODE -eq 0) {
        Write-Host "Build completed successfully!" -ForegroundColor Green
        
        # Show build artifact info
        $exe = if ($Compiler -eq "gcc") { "SystemResourceMonitor.exe" } else { "build/SystemResourceMonitor.exe" }
        if (Test-Path $exe) {
            $fileInfo = Get-Item $exe
            Write-Host "Executable: $($fileInfo.FullName)" -ForegroundColor Cyan
            Write-Host "Size: $([math]::Round($fileInfo.Length / 1KB, 2)) KB" -ForegroundColor Cyan
            Write-Host "Modified: $($fileInfo.LastWriteTime)" -ForegroundColor Cyan
        }
    } else {
        Write-Error "Build failed with exit code $LASTEXITCODE"
        exit $LASTEXITCODE
    }
} catch {
    Write-Error "Build error: $($_.Exception.Message)"
    exit 1
}

# Install if requested
if ($Install) {
    Write-Host "Installing application..." -ForegroundColor Yellow
    
    # Create install directory
    $installDir = "$env:LOCALAPPDATA\SystemResourceMonitor"
    if (-not (Test-Path $installDir)) {
        New-Item -ItemType Directory -Path $installDir | Out-Null
    }
    
    # Copy executable
    $sourceExe = if ($Compiler -eq "gcc") { "SystemResourceMonitor.exe" } else { "build/SystemResourceMonitor.exe" }
    Copy-Item $sourceExe "$installDir\"
    
    # Create desktop shortcut
    $shell = New-Object -ComObject WScript.Shell
    $shortcut = $shell.CreateShortcut("$env:USERPROFILE\Desktop\System Resource Monitor.lnk")
    $shortcut.TargetPath = "$installDir\SystemResourceMonitor.exe"
    $shortcut.WorkingDirectory = $installDir
    $shortcut.Description = "Windows System Resource Monitor"
    $shortcut.Save()
    
    Write-Host "Installation completed!" -ForegroundColor Green
    Write-Host "Installed to: $installDir" -ForegroundColor Cyan
    Write-Host "Desktop shortcut created." -ForegroundColor Cyan
}

# Run tests if requested
if ($Test) {
    Write-Host "Running tests..." -ForegroundColor Yellow
    
    # For now, just run the executable to see if it starts
    $testExe = if ($Compiler -eq "gcc") { ".\SystemResourceMonitor.exe" } else { ".\build\SystemResourceMonitor.exe" }
    
    if (Test-Path $testExe) {
        Write-Host "Testing executable startup..." -ForegroundColor Yellow
        
        # Run with --version flag if available, or just check if it runs
        try {
            & $testExe "--help" | Out-Null
            $exitCode = $LASTEXITCODE
            if ($exitCode -eq 0) {
                Write-Host "Executable test passed!" -ForegroundColor Green
            } else {
                Write-Warning "Executable returned exit code $exitCode"
            }
        } catch {
            Write-Warning "Could not test executable: $($_.Exception.Message)"
        }
    } else {
        Write-Error "Test executable not found: $testExe"
    }

    $pythonPath = $null
    if (Test-Path "C:/Python313/python.exe") {
        $pythonPath = "C:/Python313/python.exe"
    } else {
        $pythonCmd = Get-Command python -ErrorAction SilentlyContinue
        if ($pythonCmd) {
            $pythonPath = $pythonCmd.Source
        }
    }

    if ($pythonPath) {
        Write-Host "Running BDD feature tests (behave)..." -ForegroundColor Yellow
        Push-Location $PSScriptRoot
        try {
            & $pythonPath -m behave "tests/features"
            if ($LASTEXITCODE -ne 0) {
                throw "BDD scenarios failed with exit code $LASTEXITCODE"
            }
        } finally {
            Pop-Location
        }
    } else {
        Write-Warning "Python runtime not found. Skipping behave BDD tests."
    }
}

Write-Host ""
Write-Host "Build process completed!" -ForegroundColor Green
if (-not $Install) {
    Write-Host "To install, run: .\build.ps1 -Install" -ForegroundColor Cyan
}
if (-not $Test) {
    Write-Host "To test, run: .\build.ps1 -Test" -ForegroundColor Cyan
}