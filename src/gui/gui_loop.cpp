#include "gui_loop.h"
#include "application.h"
#include "utils/logger.h"
#include <thread>
#include <chrono>
#ifdef USE_IMGUI
#if __has_include("imgui.h")
#include "imgui.h"
#define IMGUI_AVAILABLE 1
#else
#define IMGUI_AVAILABLE 0
#endif
#else
#define IMGUI_AVAILABLE 0
#endif
namespace SysMon {
static constexpr int GUI_FRAME_MS = 100;
int GuiLoop::run(){
    LOG_INFO("GUI scaffolding starting");
#if USE_IMGUI && IMGUI_AVAILABLE
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    ImGui::StyleColorsDark();
    LOG_INFO("ImGui context created (backend pending)");
#else
    LOG_WARNING("ImGui not available - running stub loop");
#endif
    int frame=0; while(!stop_.load()){ auto latest = app_.getLatestMetrics(); if((frame++%10)==0){ LOG_DEBUG("[GUI] cpu="+std::to_string(latest.cpuUsagePercent)+"% memUsed="+std::to_string(latest.memoryUsedBytes)); } std::this_thread::sleep_for(std::chrono::milliseconds(GUI_FRAME_MS)); }
#if USE_IMGUI && IMGUI_AVAILABLE
    ImGui::DestroyContext();
#endif
    LOG_INFO("GUI scaffolding ended"); return 0; }
} // namespace SysMon
