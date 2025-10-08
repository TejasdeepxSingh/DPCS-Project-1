#include "ui_enhanced.h"
#include "core/metrics.h"
#include "ui/dashboard.h" // for SystemMetrics struct
#include <algorithm>
#ifdef USE_IMGUI
#if __has_include("imgui.h")
#include "imgui.h"
#endif
namespace SysMon {

EnhancedImGuiUI::EnhancedImGuiUI() = default;

void EnhancedImGuiUI::applyDarkTheme(){
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg]        = ImVec4(0.10f,0.11f,0.13f,1.0f);
    colors[ImGuiCol_ChildBg]         = ImVec4(0.12f,0.13f,0.16f,1.0f);
    colors[ImGuiCol_PopupBg]         = ImVec4(0.08f,0.08f,0.09f,0.94f);
    colors[ImGuiCol_Border]          = ImVec4(0.25f,0.25f,0.28f,0.60f);
    colors[ImGuiCol_FrameBg]         = ImVec4(0.20f,0.22f,0.26f,1.0f);
    colors[ImGuiCol_FrameBgHovered]  = ImVec4(0.27f,0.30f,0.36f,1.0f);
    colors[ImGuiCol_FrameBgActive]   = ImVec4(0.30f,0.33f,0.40f,1.0f);
    colors[ImGuiCol_TitleBg]         = ImVec4(0.08f,0.09f,0.10f,1.0f);
    colors[ImGuiCol_TitleBgActive]   = ImVec4(0.15f,0.16f,0.18f,1.0f);
    colors[ImGuiCol_CheckMark]       = ImVec4(0.33f,0.67f,0.86f,1.0f);
    colors[ImGuiCol_SliderGrab]      = ImVec4(0.33f,0.67f,0.86f,1.0f);
    colors[ImGuiCol_SliderGrabActive]= ImVec4(0.47f,0.80f,0.96f,1.0f);
    colors[ImGuiCol_Button]          = ImVec4(0.20f,0.45f,0.65f,1.0f);
    colors[ImGuiCol_ButtonHovered]   = ImVec4(0.27f,0.55f,0.78f,1.0f);
    colors[ImGuiCol_ButtonActive]    = ImVec4(0.15f,0.40f,0.60f,1.0f);
    style.FrameRounding = 5.f;
    style.WindowRounding = 6.f;
}

static void PlotTiny(const char* label, const std::vector<double>& data, float height=50.f, double scaleMax = 100.0){
    if(data.empty()){ ImGui::Text("%s n/a", label); return; }
    double maxV = scaleMax; if(scaleMax<=0){ maxV = *std::max_element(data.begin(), data.end()); }
    ImGui::PlotLines(label, [](void* user,int idx){return (float)((std::vector<double>*)user)->at(idx);}, (void*)&data, (int)data.size(), 0, nullptr, 0.0f, (float)maxV, ImVec2(0,height));
}

static void ProcessTable(const std::vector<ProcessRow>& processes){
    if(ImGui::BeginTable("proc_table", 5, ImGuiTableFlags_ScrollY|ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersOuter|ImGuiTableFlags_BordersV, ImVec2(0,300))){
        ImGui::TableSetupScrollFreeze(0,1);
        ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_WidthFixed, 60);
        ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch, 200);
        ImGui::TableSetupColumn("CPU%", ImGuiTableColumnFlags_WidthFixed, 60);
        ImGui::TableSetupColumn("Mem MB", ImGuiTableColumnFlags_WidthFixed, 80);
        ImGui::TableSetupColumn("I/O KB/s", ImGuiTableColumnFlags_WidthFixed, 90);
        ImGui::TableHeadersRow();
        int rowIndex=0;
        for(const auto& p : processes){
            if(rowIndex++>500) break; // safety cap
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0); ImGui::Text("%u", p.pid);
            ImGui::TableSetColumnIndex(1); ImGui::TextUnformatted(p.name);
            ImGui::TableSetColumnIndex(2); ImGui::Text("%.1f", p.cpuPercent);
            ImGui::TableSetColumnIndex(3); ImGui::Text("%.1f", p.memWorkingSetBytes/1024.0/1024.0);
            ImGui::TableSetColumnIndex(4); ImGui::Text("%.1f", (p.diskReadBps + p.diskWriteBps)/1024.0);
        }
        ImGui::EndTable();
    }
}

void EnhancedImGuiUI::render(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes, EnhancedSamples& samples){
    samples.push(samples.cpuHistory, metrics.cpuUsagePercent);
    double memPct = metrics.memoryTotalBytes>0 ? (double)metrics.memoryUsedBytes/metrics.memoryTotalBytes*100.0 : 0.0;
    samples.push(samples.memHistory, memPct);
    samples.push(samples.diskReadHistory, (double)metrics.diskReadBytesPerSec/1024.0/1024.0);
    samples.push(samples.diskWriteHistory, (double)metrics.diskWriteBytesPerSec/1024.0/1024.0);
    samples.push(samples.netSendHistory, (double)metrics.networkSentBytesPerSec/1024.0);
    samples.push(samples.netRecvHistory, (double)metrics.networkReceivedBytesPerSec/1024.0);

    if(ImGui::Begin("Overview")){
        ImGui::Text("CPU: %.1f%%", metrics.cpuUsagePercent);
        ImGui::SameLine(); ImGui::Text("Mem: %.1f%%", memPct);
        ImGui::Separator();
        PlotTiny("CPU %", samples.cpuHistory, 80.f, 100.0);
        PlotTiny("Mem %", samples.memHistory, 80.f, 100.0);
        PlotTiny("Disk Read MB/s", samples.diskReadHistory, 60.f, -1);
        PlotTiny("Disk Write MB/s", samples.diskWriteHistory, 60.f, -1);
        PlotTiny("Net Send KB/s", samples.netSendHistory, 60.f, -1);
        PlotTiny("Net Recv KB/s", samples.netRecvHistory, 60.f, -1);
    }
    ImGui::End();

    if(ImGui::Begin("Details")){
        ImGui::Text("Memory Used: %.2f / %.2f GB", metrics.memoryUsedBytes/1024.0/1024.0/1024.0, metrics.memoryTotalBytes/1024.0/1024.0/1024.0);
        ImGui::Text("Disk R: %.2f MB/s W: %.2f MB/s", metrics.diskReadBytesPerSec/1024.0/1024.0, metrics.diskWriteBytesPerSec/1024.0/1024.0);
        ImGui::Text("Net Up: %.2f KB/s Down: %.2f KB/s", metrics.networkSentBytesPerSec/1024.0, metrics.networkReceivedBytesPerSec/1024.0);
        ImGui::Separator();
        ImGui::Text("Processes: %zu", processes.size());
        ProcessTable(processes);
    }
    ImGui::End();
}

}
#endif
