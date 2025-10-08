#pragma once
#ifdef USE_IMGUI
#include <vector>
#include <string>
#include "core/proc_enum.h" // for ProcessRow
namespace SysMon {
struct EnhancedSamples {
    std::vector<double> cpuHistory;
    std::vector<double> memHistory;
    std::vector<double> diskReadHistory;
    std::vector<double> diskWriteHistory;
    std::vector<double> netSendHistory;
    std::vector<double> netRecvHistory;
    size_t maxSamples = 300; // 30s @10Hz
    void push(std::vector<double>& v, double value){ v.push_back(value); if(v.size()>maxSamples) v.erase(v.begin()); }
};

class EnhancedImGuiUI {
public:
    EnhancedImGuiUI();
    void applyDarkTheme();
    void render(const struct SystemMetrics& metrics, const std::vector<ProcessRow>& processes, EnhancedSamples& samples);
private:
    double lastCPUPct_ {0};
};
}
#endif
