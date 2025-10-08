# Build and Run System Resource Monitor (WinUI 3)
# Simple script to build and launch the application

Write-Host "🚀 Building System Resource Monitor..." -ForegroundColor Cyan
dotnet build

if ($LASTEXITCODE -eq 0) {
    Write-Host "✅ Build successful!" -ForegroundColor Green
    Write-Host "🎨 Launching application..." -ForegroundColor Cyan
    dotnet run
} else {
    Write-Host "❌ Build failed! Check the errors above." -ForegroundColor Red
}
