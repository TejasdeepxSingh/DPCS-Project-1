#include "gui_loop.h"
#include "application.h"
#include "utils/logger.h"
#include <thread>
#include <chrono>
#ifdef USE_IMGUI
#if __has_include("imgui.h")
#include "imgui.h"
#define IMGUI_CORE_AVAILABLE 1
#else
#define IMGUI_CORE_AVAILABLE 0
#endif
#else
#define IMGUI_CORE_AVAILABLE 0
#endif

#include "imgui_backend_dx11.h"
namespace SysMon {
static constexpr int GUI_FRAME_MS = 100;
int GuiLoop::run(){
    LOG_INFO("GUI mode starting (DX11 backend attempt)");
#if USE_IMGUI && IMGUI_CORE_AVAILABLE && IMGUI_DX11_BACKEND_AVAILABLE
    ImGuiDx11Context dx;
    ImGuiDx11Backend backend;
    if (!backend.initialize(dx, "System Resource Monitor", 1280, 800)) {
        LOG_ERROR("Failed to initialize ImGui DX11 backend - falling back to stub loop");
    } else {
        while(!stop_.load() && !backend.shouldClose()) {
            backend.newFrame(dx);
            // Build UI
            ImGui::Begin("Overview");
            auto latest = app_.getLatestMetrics();
            ImGui::Text("CPU: %.2f%%", latest.cpuUsagePercent);
            ImGui::Text("Memory Used: %llu MB", static_cast<unsigned long long>(latest.memoryUsedBytes/1024/1024));
            ImGui::End();
            backend.render(dx);
        }
        backend.shutdown(dx);
        LOG_INFO("GUI loop ended (DX11)");
        return 0;
    }
#endif
    // Stub fallback
    int frame=0; while(!stop_.load()){ auto latest = app_.getLatestMetrics(); if((frame++%30)==0){ LOG_DEBUG("[GUI-Stub] cpu="+std::to_string(latest.cpuUsagePercent)+"% mem="+std::to_string(latest.memoryUsedBytes)); } std::this_thread::sleep_for(std::chrono::milliseconds(GUI_FRAME_MS)); }
    LOG_INFO("GUI stub loop ended"); return 0; }
} // namespace SysMon
