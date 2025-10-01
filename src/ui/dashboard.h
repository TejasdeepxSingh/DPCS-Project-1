#pragma once

#include "common.h"
#include "core/metrics.h"
#include "core/proc_enum.h"
#include <vector>
#include <string>
#include <memory>
#include <functional>
#include <mutex>
#include <chrono>
#include <cstdint>
#include <algorithm>

namespace SysMon {

struct SystemMetrics {
    double cpuUsagePercent {0.0};
    uint64_t memoryUsedBytes {0};
    uint64_t memoryTotalBytes {1};
    uint64_t diskReadBytesPerSec {0};
    uint64_t diskWriteBytesPerSec {0};
    uint64_t networkSentBytesPerSec {0};
    uint64_t networkReceivedBytesPerSec {0};
};

/**
 * @brief Console-based UI colors and formatting
 */
enum class ConsoleColor : int {
    Black = 0,
    DarkBlue = 1,
    DarkGreen = 2,
    DarkCyan = 3,
    DarkRed = 4,
    DarkMagenta = 5,
    DarkYellow = 6,
    Gray = 7,
    DarkGray = 8,
    Blue = 9,
    Green = 10,
    Cyan = 11,
    Red = 12,
    Magenta = 13,
    Yellow = 14,
    White = 15
};

struct ConsoleTheme {
    ConsoleColor background {ConsoleColor::Black};
    ConsoleColor surface {ConsoleColor::DarkBlue};
    ConsoleColor surfaceAlt {ConsoleColor::DarkCyan};
    ConsoleColor accentPrimary {ConsoleColor::Blue};
    ConsoleColor accentSecondary {ConsoleColor::Cyan};
    ConsoleColor textPrimary {ConsoleColor::White};
    ConsoleColor textSecondary {ConsoleColor::Gray};
    ConsoleColor textMuted {ConsoleColor::DarkGray};
    ConsoleColor success {ConsoleColor::Green};
    ConsoleColor warning {ConsoleColor::Yellow};
    ConsoleColor danger {ConsoleColor::Red};
};

/**
 * @brief Sorting options for process lists
 */
enum class SortOrder {
    Ascending,
    Descending
};

enum class LayoutMode {
    Overview,
    ProcessList
};

/**
 * @brief Console UI utility functions
 */
class ConsoleUI {
public:
    static void Initialize();
    static void ApplyTheme(const ConsoleTheme& theme);
    static const ConsoleTheme& GetTheme();
    static void SetColor(ConsoleColor foreground, ConsoleColor background = ConsoleColor::Black);
    static void ResetColor();
    static void ClearScreen();
    static void MoveCursor(int x, int y);
    static void HideCursor();
    static void ShowCursor();
    static void WriteAt(int x, int y, const std::string& text,
                        ConsoleColor foreground = ConsoleColor::Gray,
                        ConsoleColor background = ConsoleColor::Black);
    static void FillRegion(int x, int y, int width, int height,
                           ConsoleColor foreground,
                           ConsoleColor background,
                           char fillChar = ' ');
    static void DrawBox(int x, int y, int width, int height, const std::string& title = "");
    static void DrawPanel(int x, int y, int width, int height, const std::string& title,
                          ConsoleColor accentColor,
                          ConsoleColor surfaceColor);
    static void DrawTitleBar(const std::string& title, const std::string& subtitle = "");
    static void DrawStatusBar(const std::string& leftContent, const std::string& rightContent);
    static void DrawProgressBar(int x, int y, int width, double percentage, ConsoleColor color = ConsoleColor::Green);
    static void DrawGraph(int x, int y, int width, int height, const std::vector<double>& data, double maxValue = 100.0);
    static std::pair<int, int> GetConsoleSize();
    static bool IsKeyPressed();
    static char GetKeyPress();

private:
    static ConsoleTheme currentTheme_;
    static bool initialized_;
    static WORD defaultAttributes_;
};

/**
 * @brief CPU monitoring pane
 */
class CPUPane {
private:
    int x_, y_, width_, height_;
    std::vector<double> cpuHistory_;
    std::vector<ProcessRow> topCPUProcesses_;
    size_t maxHistorySize_;

public:
    CPUPane(int x, int y, int width, int height);
    void Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes);
    void Render();
    void SetPosition(int x, int y) { x_ = x; y_ = y; }
    void SetSize(int width, int height) { width_ = width; height_ = height; }
};

/**
 * @brief Memory monitoring pane
 */
class MemoryPane {
private:
    int x_, y_, width_, height_;
    std::vector<double> memoryHistory_;
    std::vector<ProcessRow> topMemoryProcesses_;
    size_t maxHistorySize_;
    bool showWorkingSet_;
    uint64_t lastUsedBytes_ {0};
    uint64_t totalBytes_ {1};

public:
    MemoryPane(int x, int y, int width, int height);
    void Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes);
    void Render();
    void SetPosition(int x, int y) { x_ = x; y_ = y; }
    void SetSize(int width, int height) { width_ = width; height_ = height; }
    void ToggleMemoryType() { showWorkingSet_ = !showWorkingSet_; }
    void ToggleMemoryView() { ToggleMemoryType(); }
};

/**
 * @brief Disk monitoring pane
 */
class DiskPane {
private:
    int x_, y_, width_, height_;
    std::vector<double> diskReadHistory_;
    std::vector<double> diskWriteHistory_;
    std::vector<ProcessRow> topDiskProcesses_;
    size_t maxHistorySize_;
    uint64_t lastReadBps_ {0};
    uint64_t lastWriteBps_ {0};

public:
    DiskPane(int x, int y, int width, int height);
    void Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes);
    void Render();
    void SetPosition(int x, int y) { x_ = x; y_ = y; }
    void SetSize(int width, int height) { width_ = width; height_ = height; }
};

/**
 * @brief Network monitoring pane
 */
class NetworkPane {
private:
    int x_, y_, width_, height_;
    std::vector<double> networkSendHistory_;
    std::vector<double> networkReceiveHistory_;
    std::vector<ProcessRow> topNetworkProcesses_;
    size_t maxHistorySize_;
    uint64_t lastSendBps_ {0};
    uint64_t lastReceiveBps_ {0};

public:
    NetworkPane(int x, int y, int width, int height);
    void Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes);
    void Render();
    void SetPosition(int x, int y) { x_ = x; y_ = y; }
    void SetSize(int width, int height) { width_ = width; height_ = height; }
};

/**
 * @brief Process list pane with sorting and selection
 */
class ProcessListPane {
private:
    int x_, y_, width_, height_;
    std::vector<ProcessRow> processes_;
    ProcessSortColumn sortColumn_;
    bool sortAscending_;
    int selectedIndex_;
    int scrollOffset_;
    int visibleRows_;

public:
    ProcessListPane(int x, int y, int width, int height);
    void Update(const std::vector<ProcessRow>& processes);
    void Render();
    void SetPosition(int x, int y) { x_ = x; y_ = y; }
    void SetSize(int width, int height) { width_ = width; height_ = height; visibleRows_ = std::max(0, height_ - 3); }
    void HandleInput(char key);
    const ProcessRow* GetSelectedProcess() const;

private:
    void SortProcesses();
};

/**
 * @brief Process details pane
 */
class ProcessDetailsPane {
private:
    int x_, y_, width_, height_;
    const ProcessRow* selectedProcess_;

public:
    ProcessDetailsPane(int x, int y, int width, int height);
    void Update(const ProcessRow* process);
    void Render();
    void SetPosition(int x, int y) { x_ = x; y_ = y; }
    void SetSize(int width, int height) { width_ = width; height_ = height; }
};

/**
 * @brief Main dashboard combining all panes
 */
class InputHandler;

class Dashboard {
private:
    std::unique_ptr<CPUPane> cpuPane_;
    std::unique_ptr<MemoryPane> memoryPane_;
    std::unique_ptr<DiskPane> diskPane_;
    std::unique_ptr<NetworkPane> networkPane_;
    std::unique_ptr<ProcessListPane> processListPane_;
    std::unique_ptr<ProcessDetailsPane> processDetailsPane_;
    std::unique_ptr<InputHandler> inputHandler_;
    
    bool running_;
    LayoutMode currentLayout_;
    std::chrono::milliseconds updateInterval_;
    SystemMetrics latestMetrics_;
    std::vector<ProcessRow> latestProcesses_;
    std::mutex dataMutex_;
    std::pair<int, int> lastConsoleSize_;

public:
    Dashboard();
    ~Dashboard();
    
    // Main loop
    void Run();
    void Stop();
    
    // Data updates from application
    void UpdateData(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes);

    // Internal data updates
    void Update();
    void Render();
    
    // Input handling
    void HandleInput();
    
    // Configuration
    void SetUpdateInterval(std::chrono::milliseconds interval) { updateInterval_ = interval; }

private:
    void RecalculateLayout(const std::pair<int, int>& consoleSize);
};

/**
 * @brief Performance graph renderer
 */
class GraphRenderer {
public:
    static void DrawLineGraph(int x, int y, int width, int height, 
                             const std::vector<double>& data, 
                             double minValue, double maxValue,
                             ConsoleColor color = ConsoleColor::Green,
                             const std::string& title = "");
    
    static void DrawBarGraph(int x, int y, int width, int height,
                            const std::vector<double>& data,
                            const std::vector<std::string>& labels,
                            double maxValue,
                            ConsoleColor color = ConsoleColor::Cyan);
    
    static void DrawMultiLineGraph(int x, int y, int width, int height,
                                  const std::vector<std::vector<double>>& datasets,
                                  const std::vector<std::string>& labels,
                                  const std::vector<ConsoleColor>& colors,
                                  double minValue, double maxValue,
                                  const std::string& title = "");

private:
    static char GetGraphChar(double value, double minValue, double maxValue);
    static std::string CreateScaleLabels(double minValue, double maxValue, int steps);
};

/**
 * @brief Input handler for keyboard navigation
 */
class InputHandler {
public:
    InputHandler();
    ~InputHandler();
    
    bool HasInput();
    char GetInput();
    void FlushInput();
};

} // namespace SysMon