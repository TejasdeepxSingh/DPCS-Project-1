param(
    [switch]$Elevated = $false
)

# Build and Run System Resource Monitor (WinUI 3)
# Simple script to build and launch the application (ASCII-only output for PS 5.1 reliability)

Write-Host "Building System Resource Monitor..." -ForegroundColor Cyan

# Detect host architecture and choose matching Platform
$platform = if ($env:PROCESSOR_ARCHITECTURE -eq 'ARM64') { 'ARM64' } else { 'x64' }
Write-Host "Host architecture detected: $platform" -ForegroundColor DarkCyan

dotnet build -p:Platform=$platform

if ($LASTEXITCODE -eq 0) {
    Write-Host "Build successful!" -ForegroundColor Green
    $suffix = ""
    if ($Elevated) { $suffix = " (elevated)" }
    Write-Host ("Launching application{0}..." -f $suffix) -ForegroundColor Cyan

    # Prefer a root-level packaged EXE if present (often more self-contained)
    $workspace = Split-Path -Parent $MyInvocation.MyCommand.Path
    $rootExe = Join-Path $workspace 'SystemResourceMonitor.exe'
    $binPath = Join-Path $workspace 'bin'
    $exe = $null
    if (Test-Path $rootExe) { $exe = Get-Item $rootExe }
    if (-not $exe -and (Test-Path $binPath)) {
        # Try to find the most recent built EXE, preferring the matching RID folder
        $rid = if ($platform -eq 'ARM64') { 'win-arm64' } else { 'win-x64' }
        $candidates = Get-ChildItem -Path $binPath -Recurse -Filter 'SystemResourceMonitor.exe' -ErrorAction SilentlyContinue
        $pref = $candidates | Where-Object { $_.FullName -like "*${rid}*" } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        if ($pref) { $exe = $pref } else {
            $exe = $candidates | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        }
    }

    if (-not $exe) {
        Write-Host "❌ Could not find SystemResourceMonitor.exe. Please build and try again." -ForegroundColor Red
        exit 1
    }

    try {
        Write-Host "Selected EXE: $($exe.FullName)" -ForegroundColor DarkGray
        if ($Elevated) {
            Start-Process -FilePath $exe.FullName -Verb RunAs | Out-Null
            Write-Host 'UAC prompt shown. If you cancel, the app will not start.' -ForegroundColor Yellow
        }
        else {
            Start-Process -FilePath $exe.FullName | Out-Null
        }
    }
    catch {
        $elsfx = ""
        if ($Elevated) { $elsfx = " elevated" }
        Write-Host ("Failed to launch{0} from: {1}" -f $elsfx, $exe.FullName) -ForegroundColor Red
        Write-Host "Error: $($_.Exception.Message)" -ForegroundColor Red

        # Fallback: if elevated failed due to side-by-side, try non-elevated once
        if ($Elevated) {
            try {
                Write-Host "Retrying non-elevated..." -ForegroundColor Yellow
                Start-Process -FilePath $exe.FullName | Out-Null
                exit 0
            } catch {
                Write-Host "Fallback non-elevated launch failed: $($_.Exception.Message)" -ForegroundColor Red
            }
        }

        exit 1
    }
} else {
    Write-Host "Build failed! Check the errors above." -ForegroundColor Red
}
