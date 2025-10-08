#include <iostream>
#include <windows.h>
#include <d3d11.h>
#include <vector>
#include <string>
#include <cmath>

#ifdef USE_IMGUI
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#endif

// DirectX 11 data
static ID3D11Device*            g_pd3dDevice = nullptr;
static ID3D11DeviceContext*     g_pd3dDeviceContext = nullptr;
static IDXGISwapChain*          g_pSwapChain = nullptr;
static ID3D11RenderTargetView*  g_mainRenderTargetView = nullptr;

// Forward declarations
bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Sample data for UI demonstration

int main() {
    // Create application window
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"System Resource Monitor UI Demo", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"System Resource Monitor UI Demo", WS_OVERLAPPEDWINDOW, 100, 100, 1280, 800, nullptr, nullptr, wc.hInstance, nullptr);

    // Initialize DirectX
    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    // Show the window
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

#ifdef USE_IMGUI
    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    // Setup Platform/Renderer backends
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    // Demo data
    struct DemoSystemMetrics {
        double cpuUsagePercent = 45.2;
        uint64_t memoryUsedBytes = 8589934592;  // 8GB
        uint64_t memoryTotalBytes = 17179869184; // 16GB
        uint64_t diskReadBytesPerSec = 1048576;  // 1MB/s
        uint64_t diskWriteBytesPerSec = 524288;  // 512KB/s
        uint64_t networkSentBytesPerSec = 102400; // 100KB/s
        uint64_t networkReceivedBytesPerSec = 204800; // 200KB/s
    } demoMetrics;
    
    struct DemoProcessRow {
        std::string name;
        uint32_t pid;
        double cpuPercent;
        uint64_t memoryBytes;
    };
    
    std::vector<DemoProcessRow> demoProcesses = {
        {"explorer.exe", 1000, 5.2, 209715200},    // 200MB
        {"chrome.exe", 2000, 15.8, 524288000},     // 500MB
        {"code.exe", 3000, 8.1, 314572800},       // 300MB
        {"notepad.exe", 4000, 0.1, 10485760},     // 10MB
    };
#endif

    // Main loop
    bool done = false;
    while (!done)
    {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done)
            break;

#ifdef USE_IMGUI
        // Start the Dear ImGui frame
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // Update sample data for animation
        static int frameCount = 0;
        frameCount++;
        if (frameCount % 30 == 0) { // Update every 30 frames (~0.5 seconds)
            // Simulate changing metrics
            demoMetrics.cpuUsagePercent = 30.0 + 20.0 * sin(frameCount * 0.01);
            demoMetrics.memoryUsedBytes = 6442450944 + (uint64_t)(2147483648 * sin(frameCount * 0.005)); // 6-8GB
        }

        // Simple System Monitor UI Demo
        if (ImGui::Begin("System Resource Monitor")) {
            // CPU Section
            ImGui::Text("CPU Usage: %.1f%%", demoMetrics.cpuUsagePercent);
            ImGui::ProgressBar(demoMetrics.cpuUsagePercent / 100.0f, ImVec2(0.0f, 0.0f));
            
            // Memory Section
            ImGui::Separator();
            double memoryPercent = (double)demoMetrics.memoryUsedBytes / demoMetrics.memoryTotalBytes;
            ImGui::Text("Memory: %.1f%% (%.1f GB / %.1f GB)", 
                memoryPercent * 100.0,
                demoMetrics.memoryUsedBytes / 1073741824.0,
                demoMetrics.memoryTotalBytes / 1073741824.0);
            ImGui::ProgressBar(memoryPercent, ImVec2(0.0f, 0.0f));
            
            // Disk I/O Section
            ImGui::Separator();
            ImGui::Text("Disk Read: %.1f MB/s", demoMetrics.diskReadBytesPerSec / 1048576.0);
            ImGui::Text("Disk Write: %.1f MB/s", demoMetrics.diskWriteBytesPerSec / 1048576.0);
            
            // Network Section
            ImGui::Separator();
            ImGui::Text("Network Send: %.1f KB/s", demoMetrics.networkSentBytesPerSec / 1024.0);
            ImGui::Text("Network Receive: %.1f KB/s", demoMetrics.networkReceivedBytesPerSec / 1024.0);
            
            // Process List Section
            ImGui::Separator();
            ImGui::Text("Running Processes:");
            if (ImGui::BeginTable("Processes", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                ImGui::TableSetupColumn("Name");
                ImGui::TableSetupColumn("PID");
                ImGui::TableSetupColumn("CPU %%");
                ImGui::TableSetupColumn("Memory (MB)");
                ImGui::TableHeadersRow();
                
                for (const auto& proc : demoProcesses) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("%s", proc.name.c_str());
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%d", proc.pid);
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%.1f", proc.cpuPercent);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%.1f", proc.memoryBytes / 1048576.0);
                }
                ImGui::EndTable();
            }
        }
        ImGui::End();

        // Show ImGui demo window for reference
        static bool show_demo = true;
        if (show_demo) {
            ImGui::ShowDemoWindow(&show_demo);
        }
#endif

        // Rendering
        const float clear_color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color);

#ifdef USE_IMGUI
        ImGui::Render();
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
#endif

        g_pSwapChain->Present(1, 0); // Present with vsync
    }

#ifdef USE_IMGUI
    // Cleanup
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
#endif

    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return 0;
}

// Helper functions for DirectX
bool CreateDeviceD3D(HWND hWnd)
{
    // Setup swap chain
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED) // Try high-performance WARP software driver if hardware is not available.
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK)
        return false;

    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D()
{
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget()
{
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget()
{
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0 // From Windows SDK 8.1+ headers
#endif

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Win32 message handler
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
#ifdef USE_IMGUI
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;
#endif

    switch (msg)
    {
    case WM_SIZE:
        if (g_pd3dDevice != nullptr && wParam != SIZE_MINIMIZED)
        {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, (UINT)LOWORD(lParam), (UINT)HIWORD(lParam), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    case WM_DPICHANGED:
        {
            const RECT* suggested_rect = (RECT*)lParam;
            ::SetWindowPos(hWnd, nullptr, suggested_rect->left, suggested_rect->top, suggested_rect->right - suggested_rect->left, suggested_rect->bottom - suggested_rect->top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        break;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}