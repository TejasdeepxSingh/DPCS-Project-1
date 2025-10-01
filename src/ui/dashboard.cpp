#include "ui/dashboard.h"
#include "utils/logger.h"
#include <windows.h>
#include <conio.h>
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <sstream>
#include <chrono>
#include <ctime>

namespace SysMon {

ConsoleTheme ConsoleUI::currentTheme_ {};
bool ConsoleUI::initialized_ = false;
WORD ConsoleUI::defaultAttributes_ = 0;

namespace {
WORD MakeAttributes(ConsoleColor foreground, ConsoleColor background) {
    return static_cast<WORD>(foreground) | (static_cast<WORD>(background) << 4);
}

std::string FormatBytes(uint64_t bytes) {
    static const char* suffixes[] = {"B", "KB", "MB", "GB", "TB"};
    double value = static_cast<double>(bytes);
    int index = 0;
    while (value >= 1024.0 && index < 4) {
        value /= 1024.0;
        ++index;
    }

    std::ostringstream oss;
    if (index == 0) {
        oss << static_cast<uint64_t>(value) << ' ' << suffixes[index];
    } else {
        oss << std::fixed << std::setprecision(value >= 10.0 ? 1 : 2)
            << value << ' ' << suffixes[index];
    }
    return oss.str();
}

std::string FormatThroughput(uint64_t bytesPerSecond) {
    static const char* suffixes[] = {"B/s", "KB/s", "MB/s", "GB/s"};
    double value = static_cast<double>(bytesPerSecond);
    int index = 0;
    while (value >= 1024.0 && index < 3) {
        value /= 1024.0;
        ++index;
    }

    std::ostringstream oss;
    oss << std::fixed << std::setprecision(value >= 10.0 ? 1 : 2)
        << value << ' ' << suffixes[index];
    return oss.str();
}

template <typename T>
ConsoleColor SeverityColor(const ConsoleTheme& theme, T value, T warningThreshold, T dangerThreshold) {
    if (value >= dangerThreshold) {
        return theme.danger;
    }
    if (value >= warningThreshold) {
        return theme.warning;
    }
    return theme.success;
}
}

void ConsoleUI::Initialize() {
    if (initialized_) {
        return;
    }

    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(hConsole, &csbi)) {
        defaultAttributes_ = csbi.wAttributes;
    }

    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    DWORD consoleMode = 0;
    if (GetConsoleMode(hConsole, &consoleMode)) {
        consoleMode |= ENABLE_PROCESSED_OUTPUT | ENABLE_WRAP_AT_EOL_OUTPUT;
        consoleMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(hConsole, consoleMode);
    }

    HANDLE hInput = GetStdHandle(STD_INPUT_HANDLE);
    DWORD inputMode = 0;
    if (GetConsoleMode(hInput, &inputMode)) {
        inputMode &= ~ENABLE_QUICK_EDIT_MODE;
        inputMode |= ENABLE_EXTENDED_FLAGS;
        SetConsoleMode(hInput, inputMode);
    }

    currentTheme_ = {};
    initialized_ = true;
    ResetColor();
}

void ConsoleUI::ApplyTheme(const ConsoleTheme& theme) {
    currentTheme_ = theme;
    ResetColor();
}

const ConsoleTheme& ConsoleUI::GetTheme() {
    return currentTheme_;
}

// Console UI utility functions implementation
void ConsoleUI::SetColor(ConsoleColor foreground, ConsoleColor background) {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    SetConsoleTextAttribute(hConsole, MakeAttributes(foreground, background));
}

void ConsoleUI::ResetColor() {
    if (!initialized_) {
        SetColor(ConsoleColor::Gray, ConsoleColor::Black);
        return;
    }
    SetColor(currentTheme_.textPrimary, currentTheme_.background);
}

void ConsoleUI::ClearScreen() {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD dwConSize;
    COORD coordScreen = {0, 0};
    DWORD cCharsWritten;

    GetConsoleScreenBufferInfo(hConsole, &csbi);
    dwConSize = csbi.dwSize.X * csbi.dwSize.Y;
    WORD attributes = initialized_
        ? MakeAttributes(currentTheme_.textPrimary, currentTheme_.background)
        : csbi.wAttributes;
    FillConsoleOutputCharacterA(hConsole, ' ', dwConSize, coordScreen, &cCharsWritten);
    GetConsoleScreenBufferInfo(hConsole, &csbi);
    FillConsoleOutputAttribute(hConsole, attributes, dwConSize, coordScreen, &cCharsWritten);
    SetConsoleCursorPosition(hConsole, coordScreen);
}

void ConsoleUI::MoveCursor(int x, int y) {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    COORD coord = {static_cast<SHORT>(x), static_cast<SHORT>(y)};
    SetConsoleCursorPosition(hConsole, coord);
}

void ConsoleUI::HideCursor() {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(hConsole, &cursorInfo);
    cursorInfo.bVisible = FALSE;
    SetConsoleCursorInfo(hConsole, &cursorInfo);
}

void ConsoleUI::ShowCursor() {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(hConsole, &cursorInfo);
    cursorInfo.bVisible = TRUE;
    SetConsoleCursorInfo(hConsole, &cursorInfo);
}

void ConsoleUI::WriteAt(int x, int y, const std::string& text,
                        ConsoleColor foreground,
                        ConsoleColor background) {
    MoveCursor(x, y);
    SetColor(foreground, background);
    std::cout << text;
    ResetColor();
}

void ConsoleUI::FillRegion(int x, int y, int width, int height,
                           ConsoleColor foreground,
                           ConsoleColor background,
                           char fillChar) {
    if (width <= 0 || height <= 0) {
        return;
    }

    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    WORD attributes = MakeAttributes(foreground, background);
    DWORD charsWritten = 0;
    for (int row = 0; row < height; ++row) {
        COORD position = {static_cast<SHORT>(x), static_cast<SHORT>(y + row)};
        FillConsoleOutputCharacterA(hConsole, fillChar, static_cast<DWORD>(width), position, &charsWritten);
        FillConsoleOutputAttribute(hConsole, attributes, static_cast<DWORD>(width), position, &charsWritten);
    }
}

void ConsoleUI::DrawBox(int x, int y, int width, int height, const std::string& title) {
    // Draw top border
    MoveCursor(x, y);
    std::cout << "┌";
    for (int i = 1; i < width - 1; i++) {
        std::cout << "─";
    }
    std::cout << "┐";

    // Draw side borders
    for (int i = 1; i < height - 1; i++) {
        MoveCursor(x, y + i);
        std::cout << "│";
        MoveCursor(x + width - 1, y + i);
        std::cout << "│";
    }

    // Draw bottom border
    MoveCursor(x, y + height - 1);
    std::cout << "└";
    for (int i = 1; i < width - 1; i++) {
        std::cout << "─";
    }
    std::cout << "┘";

    // Draw title if provided
    if (!title.empty() && title.length() + 4 < static_cast<size_t>(width)) {
        MoveCursor(x + 2, y);
        SetColor(ConsoleColor::Yellow);
        std::cout << "[ " << title << " ]";
        ResetColor();
    }
}

void ConsoleUI::DrawPanel(int x, int y, int width, int height, const std::string& title,
                          ConsoleColor accentColor,
                          ConsoleColor surfaceColor) {
    if (width < 4 || height < 3) {
        return;
    }

    FillRegion(x + 1, y + 1, width - 2, height - 2,
               currentTheme_.textPrimary, surfaceColor);

    auto [consoleWidth, consoleHeight] = GetConsoleSize();
    if (x + width < consoleWidth) {
        FillRegion(x + width, y + 1, 1, height - 1,
                   currentTheme_.textPrimary, currentTheme_.surfaceAlt);
    }
    if (y + height < consoleHeight) {
        FillRegion(x + 1, y + height, width, 1,
                   currentTheme_.textPrimary, currentTheme_.surfaceAlt);
    }

    SetColor(currentTheme_.textPrimary, accentColor);
    MoveCursor(x, y);
    std::cout << "╭";
    for (int i = 0; i < width - 2; i++) {
        std::cout << "─";
    }
    std::cout << "╮";

    SetColor(currentTheme_.textPrimary, surfaceColor);
    for (int row = 1; row < height - 1; ++row) {
        MoveCursor(x, y + row);
        std::cout << "│";
        MoveCursor(x + width - 1, y + row);
        std::cout << "│";
    }

    MoveCursor(x, y + height - 1);
    std::cout << "╰";
    for (int i = 0; i < width - 2; i++) {
        std::cout << "─";
    }
    std::cout << "╯";

    if (!title.empty() && static_cast<int>(title.length()) < width - 4) {
        MoveCursor(x + 2, y);
        SetColor(currentTheme_.textPrimary, currentTheme_.accentSecondary);
        std::cout << " " << title << " ";
    }

    ResetColor();
}

void ConsoleUI::DrawTitleBar(const std::string& title, const std::string& subtitle) {
    auto [width, _] = GetConsoleSize();
    FillRegion(0, 0, width, 1, currentTheme_.textPrimary, currentTheme_.accentPrimary, ' ');
    WriteAt(2, 0, title, currentTheme_.textPrimary, currentTheme_.accentPrimary);

    if (!subtitle.empty()) {
        int subtitleX = std::max(2, width - static_cast<int>(subtitle.size()) - 2);
        WriteAt(subtitleX, 0, subtitle, currentTheme_.textSecondary, currentTheme_.accentPrimary);
    }
}

void ConsoleUI::DrawStatusBar(const std::string& leftContent, const std::string& rightContent) {
    auto [width, height] = GetConsoleSize();
    int y = height - 1;
    FillRegion(0, y, width, 1, currentTheme_.textSecondary, currentTheme_.surfaceAlt, ' ');
    WriteAt(1, y, leftContent, currentTheme_.textSecondary, currentTheme_.surfaceAlt);

    if (!rightContent.empty()) {
        int rightX = std::max(1, width - static_cast<int>(rightContent.size()) - 1);
        WriteAt(rightX, y, rightContent, currentTheme_.textSecondary, currentTheme_.surfaceAlt);
    }
}

void ConsoleUI::DrawProgressBar(int x, int y, int width, double percentage, ConsoleColor color) {
    MoveCursor(x, y);
    
    int filledWidth = static_cast<int>((percentage / 100.0) * width);
    filledWidth = std::max(0, std::min(width, filledWidth));

    SetColor(currentTheme_.textPrimary, color);
    for (int i = 0; i < filledWidth; i++) {
        std::cout << ' ';
    }

    SetColor(currentTheme_.textMuted, currentTheme_.surfaceAlt);
    for (int i = filledWidth; i < width; i++) {
        std::cout << ' ';
    }

    std::ostringstream labelStream;
    labelStream << std::fixed << std::setprecision(1) << std::setw(5) << percentage << "%";
    std::string label = labelStream.str();
    int labelX = x + std::max(0, (width - static_cast<int>(label.size())) / 2);
    WriteAt(labelX, y, label, currentTheme_.textPrimary,
            filledWidth >= width / 2 ? color : currentTheme_.surfaceAlt);

    ResetColor();
}

void ConsoleUI::DrawGraph(int x, int y, int width, int height, const std::vector<double>& data, double maxValue) {
    if (data.empty() || width <= 0 || height <= 0) return;
    
    size_t dataSize = data.size();
    size_t startIndex = (dataSize > static_cast<size_t>(width)) ? dataSize - width : 0;
    
    for (int row = 0; row < height; row++) {
        MoveCursor(x, y + row);
        double threshold = maxValue * (1.0 - static_cast<double>(row) / height);
        
        for (int col = 0; col < width && (startIndex + col) < dataSize; col++) {
            double value = data[startIndex + col];
            if (value >= threshold) {
                if (value > maxValue * 0.8) {
                    SetColor(ConsoleColor::Red);
                } else if (value > maxValue * 0.6) {
                    SetColor(ConsoleColor::Yellow);
                } else {
                    SetColor(ConsoleColor::Green);
                }
                std::cout << "█";
            } else {
                std::cout << " ";
            }
        }
        ResetColor();
    }
}

std::pair<int, int> ConsoleUI::GetConsoleSize() {
    HANDLE hConsole = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    GetConsoleScreenBufferInfo(hConsole, &csbi);
    
    int width = csbi.srWindow.Right - csbi.srWindow.Left + 1;
    int height = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
    
    return {width, height};
}

bool ConsoleUI::IsKeyPressed() {
    return _kbhit();
}

char ConsoleUI::GetKeyPress() {
    return _getch();
}

// CPUPane implementation
CPUPane::CPUPane(int x, int y, int width, int height) 
    : x_(x), y_(y), width_(width), height_(height), maxHistorySize_(60) {
    cpuHistory_.reserve(maxHistorySize_);
    topCPUProcesses_.reserve(5);
}

void CPUPane::Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes) {
    // Update CPU history
    cpuHistory_.push_back(metrics.cpuUsagePercent);
    if (cpuHistory_.size() > maxHistorySize_) {
        cpuHistory_.erase(cpuHistory_.begin());
    }
    
    // Find top CPU processes
    topCPUProcesses_.clear();
    std::vector<ProcessRow> sortedProcesses = processes;
    std::sort(sortedProcesses.begin(), sortedProcesses.end(),
              [](const ProcessRow& a, const ProcessRow& b) {
                  return a.cpuPercent > b.cpuPercent;
              });
    
    const size_t diskLimit = std::min<size_t>(5, sortedProcesses.size());
    for (size_t i = 0; i < diskLimit; i++) {
        if (sortedProcesses[i].cpuPercent > 0.1) {
            topCPUProcesses_.push_back(sortedProcesses[i]);
        }
    }
}

void CPUPane::Render() {
    const auto& theme = ConsoleUI::GetTheme();
    ConsoleUI::DrawPanel(x_, y_, width_, height_, "CPU", theme.accentPrimary, theme.surface);

    double currentCPU = cpuHistory_.empty() ? 0.0 : cpuHistory_.back();
    std::ostringstream overall;
    overall << "Overall Utilization: " << std::fixed << std::setprecision(1) << currentCPU << "%";
    ConsoleUI::WriteAt(x_ + 2, y_ + 2, overall.str(), theme.textSecondary, theme.surface);

    ConsoleColor barColor = SeverityColor(theme, currentCPU, 60.0, 85.0);
    ConsoleUI::DrawProgressBar(x_ + 2, y_ + 3, width_ - 4, currentCPU, barColor);

    int graphHeight = std::max(2, height_ - 11);
    if (graphHeight > 0) {
        ConsoleUI::DrawGraph(x_ + 2, y_ + 5, width_ - 4, graphHeight, cpuHistory_, 100.0);
        ConsoleUI::WriteAt(x_ + 2, y_ + 5 + graphHeight, "History (last 60 samples)",
                           theme.textMuted, theme.surface);
    }

    int processY = y_ + height_ - 5;
    ConsoleUI::WriteAt(x_ + 2, processY, "Top CPU Processes", theme.textMuted, theme.surface);

    for (size_t i = 0; i < topCPUProcesses_.size() && i < 4; i++) {
        std::string processName = topCPUProcesses_[i].name;
        if (processName.length() > 18) {
            processName = processName.substr(0, 15) + "...";
        }

        std::ostringstream row;
        row << std::left << std::setw(20) << processName
            << std::right << std::setw(6) << std::fixed << std::setprecision(1)
            << topCPUProcesses_[i].cpuPercent << "%";
        ConsoleUI::WriteAt(x_ + 2, processY + 1 + static_cast<int>(i), row.str(),
                           theme.textSecondary, theme.surface);
    }
}

// MemoryPane implementation
MemoryPane::MemoryPane(int x, int y, int width, int height) 
    : x_(x), y_(y), width_(width), height_(height), maxHistorySize_(60), showWorkingSet_(true) {
    memoryHistory_.reserve(maxHistorySize_);
    topMemoryProcesses_.reserve(5);
}

void MemoryPane::Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes) {
    // Update memory history
    double memoryPercent = (static_cast<double>(metrics.memoryUsedBytes) / metrics.memoryTotalBytes) * 100.0;
    memoryHistory_.push_back(memoryPercent);
    if (memoryHistory_.size() > maxHistorySize_) {
        memoryHistory_.erase(memoryHistory_.begin());
    }

    lastUsedBytes_ = metrics.memoryUsedBytes;
    totalBytes_ = std::max<uint64_t>(metrics.memoryTotalBytes, 1);
    
    // Find top memory processes
    topMemoryProcesses_.clear();
    std::vector<ProcessRow> sortedProcesses = processes;
    std::sort(sortedProcesses.begin(), sortedProcesses.end(),
              [this](const ProcessRow& a, const ProcessRow& b) {
                  if (showWorkingSet_) {
                      return a.memWorkingSetBytes > b.memWorkingSetBytes;
                  } else {
                      return a.memPrivateBytes > b.memPrivateBytes;
                  }
              });
    
    for (size_t i = 0; i < std::min(size_t(5), sortedProcesses.size()); i++) {
        uint64_t memBytes = showWorkingSet_ ? sortedProcesses[i].memWorkingSetBytes : 
                                            sortedProcesses[i].memPrivateBytes;
        if (memBytes > 1024 * 1024) { // > 1MB
            topMemoryProcesses_.push_back(sortedProcesses[i]);
        }
    }
}

void MemoryPane::Render() {
    const auto& theme = ConsoleUI::GetTheme();
    std::string title = "Memory • " + std::string(showWorkingSet_ ? "Working Set" : "Private Bytes");
    ConsoleUI::DrawPanel(x_, y_, width_, height_, title, theme.accentSecondary, theme.surface);

    double memoryPercent = memoryHistory_.empty() ? 0.0 : memoryHistory_.back();
    std::ostringstream summary;
    summary << "In Use: " << FormatBytes(lastUsedBytes_) << " / " << FormatBytes(totalBytes_);
    ConsoleUI::WriteAt(x_ + 2, y_ + 2, summary.str(), theme.textSecondary, theme.surface);

    ConsoleColor barColor = SeverityColor(theme, memoryPercent, 72.0, 90.0);
    ConsoleUI::DrawProgressBar(x_ + 2, y_ + 3, width_ - 4, memoryPercent, barColor);

    int graphHeight = std::max(2, height_ - 11);
    if (graphHeight > 0) {
        ConsoleUI::DrawGraph(x_ + 2, y_ + 5, width_ - 4, graphHeight, memoryHistory_, 100.0);
        ConsoleUI::WriteAt(x_ + 2, y_ + 5 + graphHeight, "History (last 60 samples)",
                           theme.textMuted, theme.surface);
    }

    int processY = y_ + height_ - 5;
    ConsoleUI::WriteAt(x_ + 2, processY, "Top Memory Processes", theme.textMuted, theme.surface);

    for (size_t i = 0; i < topMemoryProcesses_.size() && i < 4; i++) {
        std::string processName = topMemoryProcesses_[i].name;
        if (processName.length() > 18) {
            processName = processName.substr(0, 15) + "...";
        }

        uint64_t memBytes = showWorkingSet_ ? topMemoryProcesses_[i].memWorkingSetBytes
                                            : topMemoryProcesses_[i].memPrivateBytes;

        std::ostringstream row;
        row << std::left << std::setw(20) << processName
            << std::right << std::setw(9) << FormatBytes(memBytes);
        ConsoleUI::WriteAt(x_ + 2, processY + 1 + static_cast<int>(i), row.str(),
                           theme.textSecondary, theme.surface);
    }
}

// DiskPane implementation
DiskPane::DiskPane(int x, int y, int width, int height) 
    : x_(x), y_(y), width_(width), height_(height), maxHistorySize_(60) {
    diskReadHistory_.reserve(maxHistorySize_);
    diskWriteHistory_.reserve(maxHistorySize_);
    topDiskProcesses_.reserve(5);
}

void DiskPane::Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes) {
    // Update disk history
    diskReadHistory_.push_back(static_cast<double>(metrics.diskReadBytesPerSec) / (1024 * 1024)); // MB/s
    diskWriteHistory_.push_back(static_cast<double>(metrics.diskWriteBytesPerSec) / (1024 * 1024)); // MB/s
    
    if (diskReadHistory_.size() > maxHistorySize_) {
        diskReadHistory_.erase(diskReadHistory_.begin());
    }
    if (diskWriteHistory_.size() > maxHistorySize_) {
        diskWriteHistory_.erase(diskWriteHistory_.begin());
    }

    lastReadBps_ = metrics.diskReadBytesPerSec;
    lastWriteBps_ = metrics.diskWriteBytesPerSec;
    
    // Find top disk processes
    topDiskProcesses_.clear();
    std::vector<ProcessRow> sortedProcesses = processes;
    std::sort(sortedProcesses.begin(), sortedProcesses.end(),
              [](const ProcessRow& a, const ProcessRow& b) {
                  return (a.diskReadBps + a.diskWriteBps) > (b.diskReadBps + b.diskWriteBps);
              });
    
    for (size_t i = 0; i < std::min(size_t(5), sortedProcesses.size()); i++) {
        if ((sortedProcesses[i].diskReadBps + sortedProcesses[i].diskWriteBps) > 1024 * 1024) {
            topDiskProcesses_.push_back(sortedProcesses[i]);
        }
    }
}

void DiskPane::Render() {
    const auto& theme = ConsoleUI::GetTheme();
    ConsoleUI::DrawPanel(x_, y_, width_, height_, "Disk", theme.accentPrimary, theme.surface);

    double currentRead = diskReadHistory_.empty() ? 0.0 : diskReadHistory_.back();
    double currentWrite = diskWriteHistory_.empty() ? 0.0 : diskWriteHistory_.back();

    ConsoleUI::WriteAt(x_ + 2, y_ + 2, "Read:  " + FormatThroughput(lastReadBps_),
                       theme.success, theme.surface);
    ConsoleUI::WriteAt(x_ + 2, y_ + 3, "Write: " + FormatThroughput(lastWriteBps_),
                       theme.warning, theme.surface);

    double totalActivity = currentRead + currentWrite;
    ConsoleColor totalColor = SeverityColor(theme, totalActivity, 80.0, 200.0);
    std::ostringstream totalLine;
    totalLine << "Total: " << std::fixed << std::setprecision(1) << totalActivity << " MB/s";
    ConsoleUI::WriteAt(x_ + 2, y_ + 4, totalLine.str(), totalColor, theme.surface);

    int graphHeight = std::max(2, height_ - 12);
    if (graphHeight > 0) {
        ConsoleUI::WriteAt(x_ + 2, y_ + 6, "Recent Activity", theme.textMuted, theme.surface);
        for (int i = 0; i < graphHeight; ++i) {
            ConsoleUI::MoveCursor(x_ + 2, y_ + 7 + i);
            size_t idx = diskReadHistory_.size() > static_cast<size_t>(width_ - 4)
                ? diskReadHistory_.size() - (width_ - 4) + i
                : i;
            if (idx < diskReadHistory_.size()) {
                double readVal = diskReadHistory_[idx];
                double writeVal = diskWriteHistory_[idx];
                if (readVal > 1.0) {
                    ConsoleUI::SetColor(theme.success, theme.surface);
                    std::cout << "█";
                } else if (writeVal > 1.0) {
                    ConsoleUI::SetColor(theme.warning, theme.surface);
                    std::cout << "█";
                } else {
                    ConsoleUI::SetColor(theme.textMuted, theme.surface);
                    std::cout << "░";
                }
            }
        }
        ConsoleUI::ResetColor();
    }

    int processY = y_ + height_ - 5;
    ConsoleUI::WriteAt(x_ + 2, processY, "Top Disk Processes", theme.textMuted, theme.surface);

    for (size_t i = 0; i < topDiskProcesses_.size() && i < 4; i++) {
        std::string processName = topDiskProcesses_[i].name;
        if (processName.length() > 18) {
            processName = processName.substr(0, 15) + "...";
        }

        uint64_t totalIO = topDiskProcesses_[i].diskReadBps + topDiskProcesses_[i].diskWriteBps;
        std::ostringstream row;
        row << std::left << std::setw(20) << processName
            << std::right << std::setw(10) << FormatThroughput(totalIO);
        ConsoleUI::WriteAt(x_ + 2, processY + 1 + static_cast<int>(i), row.str(),
                           theme.textSecondary, theme.surface);
    }
}

// NetworkPane implementation
NetworkPane::NetworkPane(int x, int y, int width, int height) 
    : x_(x), y_(y), width_(width), height_(height), maxHistorySize_(60) {
    networkSendHistory_.reserve(maxHistorySize_);
    networkReceiveHistory_.reserve(maxHistorySize_);
    topNetworkProcesses_.reserve(5);
}

void NetworkPane::Update(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes) {
    // Update network history (convert to KB/s)
    networkSendHistory_.push_back(static_cast<double>(metrics.networkSentBytesPerSec) / 1024);
    networkReceiveHistory_.push_back(static_cast<double>(metrics.networkReceivedBytesPerSec) / 1024);
    
    if (networkSendHistory_.size() > maxHistorySize_) {
        networkSendHistory_.erase(networkSendHistory_.begin());
    }
    if (networkReceiveHistory_.size() > maxHistorySize_) {
        networkReceiveHistory_.erase(networkReceiveHistory_.begin());
    }

    lastSendBps_ = metrics.networkSentBytesPerSec;
    lastReceiveBps_ = metrics.networkReceivedBytesPerSec;
    
    // Find top network processes based on observed throughput
    topNetworkProcesses_.clear();
    std::vector<ProcessRow> sortedProcesses = processes;
    std::sort(sortedProcesses.begin(), sortedProcesses.end(),
              [](const ProcessRow& a, const ProcessRow& b) {
                  return (a.netSendBps + a.netReceiveBps) > (b.netSendBps + b.netReceiveBps);
              });
    
    const size_t limit = std::min<size_t>(5, sortedProcesses.size());
    for (size_t i = 0; i < limit; i++) {
        if ((sortedProcesses[i].netSendBps + sortedProcesses[i].netReceiveBps) > 1024) {
            topNetworkProcesses_.push_back(sortedProcesses[i]);
        }
    }
}

void NetworkPane::Render() {
    const auto& theme = ConsoleUI::GetTheme();
    ConsoleUI::DrawPanel(x_, y_, width_, height_, "Network", theme.accentSecondary, theme.surface);

    double currentSend = networkSendHistory_.empty() ? 0.0 : networkSendHistory_.back();
    double currentReceive = networkReceiveHistory_.empty() ? 0.0 : networkReceiveHistory_.back();

    ConsoleUI::WriteAt(x_ + 2, y_ + 2, "Send:    " + FormatThroughput(lastSendBps_),
                       theme.warning, theme.surface);
    ConsoleUI::WriteAt(x_ + 2, y_ + 3, "Receive: " + FormatThroughput(lastReceiveBps_),
                       theme.accentSecondary, theme.surface);

    double totalTraffic = currentSend + currentReceive;
    ConsoleColor totalColor = SeverityColor(theme, totalTraffic, 256.0, 1024.0);
    std::ostringstream totalLine;
    totalLine << "Total:   " << std::fixed << std::setprecision(1) << totalTraffic << " KB/s";
    ConsoleUI::WriteAt(x_ + 2, y_ + 4, totalLine.str(), totalColor, theme.surface);

    if (height_ > 10) {
        ConsoleUI::WriteAt(x_ + 2, y_ + 6, "Traffic History", theme.textMuted, theme.surface);
        int indicatorWidth = width_ - 4;
        int indicatorY = y_ + 7;
        for (int i = 0; i < indicatorWidth; ++i) {
            size_t index = networkSendHistory_.size() > static_cast<size_t>(indicatorWidth)
                ? networkSendHistory_.size() - indicatorWidth + i
                : i;
            if (index < networkSendHistory_.size()) {
                ConsoleUI::MoveCursor(x_ + 2 + i, indicatorY);
                double sendVal = networkSendHistory_[index];
                double recvVal = networkReceiveHistory_[index];
                if (sendVal > 32.0 || recvVal > 32.0) {
                    ConsoleUI::SetColor(theme.warning, theme.surface);
                    std::cout << "█";
                } else if (sendVal > 4.0 || recvVal > 4.0) {
                    ConsoleUI::SetColor(theme.accentSecondary, theme.surface);
                    std::cout << "▓";
                } else {
                    ConsoleUI::SetColor(theme.textMuted, theme.surface);
                    std::cout << "░";
                }
            }
        }
        ConsoleUI::ResetColor();
    }

    int processY = y_ + height_ - 5;
    ConsoleUI::WriteAt(x_ + 2, processY, "Active Network Processes", theme.textMuted, theme.surface);

    for (size_t i = 0; i < topNetworkProcesses_.size() && i < 4; i++) {
        std::string processName = topNetworkProcesses_[i].name;
        if (processName.length() > 20) {
            processName = processName.substr(0, 17) + "...";
        }

        uint64_t totalBps = topNetworkProcesses_[i].netSendBps + topNetworkProcesses_[i].netReceiveBps;
        std::ostringstream row;
        row << std::left << std::setw(22) << processName
            << std::right << std::setw(10) << FormatThroughput(totalBps);
        ConsoleUI::WriteAt(x_ + 2, processY + 1 + static_cast<int>(i), row.str(),
                           theme.textSecondary, theme.surface);
    }
}

} // namespace SysMon