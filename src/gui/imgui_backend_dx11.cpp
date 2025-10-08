#include "imgui_backend_dx11.h"
#include "utils/logger.h"
#include <imgui_impl_win32.h>
#include <codecvt>
#ifdef USE_IMGUI
#if IMGUI_DX11_BACKEND_AVAILABLE
#include <dxgi.h>
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace SysMon {

static LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return 1;
    switch (msg) {
    case WM_DESTROY: PostQuitMessage(0); return 0;
    case WM_CLOSE:   PostQuitMessage(0); return 0;
    }
    return DefWindowProc(hWnd, msg, wParam, lParam);
}

bool ImGuiDx11Backend::initialize(ImGuiDx11Context& ctx, const char* title, int width, int height) {
    WNDCLASSEX wc{ sizeof(WNDCLASSEX), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(NULL), NULL, NULL, NULL, NULL, L"SysMonImGuiWnd", NULL };
    RegisterClassEx(&wc);
    wchar_t wideTitle[256];
    MultiByteToWideChar(CP_UTF8, 0, title, -1, wideTitle, 256);
    ctx.hwnd = CreateWindowW(wc.lpszClassName, wideTitle, WS_OVERLAPPEDWINDOW, 100, 100, width, height, NULL, NULL, wc.hInstance, NULL);
    if (!ctx.hwnd) { LOG_ERROR("Failed to create Win32 window for ImGui"); return false; }

    DXGI_SWAP_CHAIN_DESC sd{}; sd.BufferCount = 2; sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.OutputWindow = ctx.hwnd; sd.SampleDesc.Count = 1; sd.Windowed = TRUE; sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT flags = 0; D3D_FEATURE_LEVEL featureLevel; const D3D_FEATURE_LEVEL levels[1] = { D3D_FEATURE_LEVEL_11_0 };
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 1, D3D11_SDK_VERSION, &sd, ctx.swapChain.GetAddressOf(), ctx.device.GetAddressOf(), &featureLevel, ctx.context.GetAddressOf());
    if (FAILED(hr)) { LOG_ERROR("D3D11CreateDeviceAndSwapChain failed"); return false; }

    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer; hr = ctx.swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    if (FAILED(hr)) { LOG_ERROR("Failed to get swap chain buffer"); return false; }
    hr = ctx.device->CreateRenderTargetView(backBuffer.Get(), nullptr, ctx.rtv.GetAddressOf());
    if (FAILED(hr)) { LOG_ERROR("Failed to create RTV"); return false; }

    ShowWindow(ctx.hwnd, SW_SHOWDEFAULT);
    UpdateWindow(ctx.hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();

    ImGui_ImplWin32_Init(ctx.hwnd);
    ImGui_ImplDX11_Init(ctx.device.Get(), ctx.context.Get());
    LOG_INFO("ImGui Win32/DX11 backend initialized");
    return true;
}

void ImGuiDx11Backend::newFrame(ImGuiDx11Context& ctx) {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
}

void ImGuiDx11Backend::render(ImGuiDx11Context& ctx) {
    ImGui::Render();
    const float clear[4] = {0.07f,0.07f,0.09f,1.0f};
    ctx.context->OMSetRenderTargets(1, ctx.rtv.GetAddressOf(), nullptr);
    ctx.context->ClearRenderTargetView(ctx.rtv.Get(), clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    ctx.swapChain->Present(1,0);
    MSG msg; while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) { if (msg.message==WM_QUIT) { shouldClose_ = true; } TranslateMessage(&msg); DispatchMessage(&msg);}    
}

void ImGuiDx11Backend::shutdown(ImGuiDx11Context& ctx) {
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    if (ctx.rtv) ctx.rtv.Reset();
    if (ctx.swapChain) ctx.swapChain.Reset();
    if (ctx.context) ctx.context.Reset();
    if (ctx.device) ctx.device.Reset();
    LOG_INFO("ImGui DX11 backend shutdown");
}

} // namespace SysMon
#endif
#endif
