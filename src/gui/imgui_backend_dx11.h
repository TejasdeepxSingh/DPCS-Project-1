#pragma once
#ifdef USE_IMGUI
#if __has_include("imgui.h") && __has_include("backends/imgui_impl_win32.h") && __has_include("backends/imgui_impl_dx11.h")
#define IMGUI_DX11_BACKEND_AVAILABLE 1
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include "imgui.h"
#include "backends/imgui_impl_win32.h"
#include "backends/imgui_impl_dx11.h"
#else
#define IMGUI_DX11_BACKEND_AVAILABLE 0
#endif
#endif // USE_IMGUI

namespace SysMon {
struct ImGuiDx11Context {
#if IMGUI_DX11_BACKEND_AVAILABLE
    HWND hwnd = nullptr;
    Microsoft::WRL::ComPtr<ID3D11Device> device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
    Microsoft::WRL::ComPtr<IDXGISwapChain> swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
#endif
};

class ImGuiDx11Backend {
public:
    bool initialize(ImGuiDx11Context& ctx, const char* title, int width, int height);
    void newFrame(ImGuiDx11Context& ctx);
    void render(ImGuiDx11Context& ctx);
    void shutdown(ImGuiDx11Context& ctx);
    bool shouldClose() const { return shouldClose_; }
private:
    bool shouldClose_ = false;
};
}
