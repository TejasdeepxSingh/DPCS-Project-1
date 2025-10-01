#include "ui/dashboard.h"
#include "utils/logger.h"

#include <windows.h>
#include <conio.h>
#include <iostream>
#include <iomanip>
#include <algorithm>
#include <sstream>
#include <string_view>
#include <chrono>
#include <ctime>

namespace SysMon {

namespace {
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

} // namespace

ProcessListPane::ProcessListPane(int x, int y, int width, int height)
    : x_(x)
    , y_(y)
    , width_(width)
    , height_(height)
    , sortColumn_(ProcessSortColumn::CPU)
    , sortAscending_(false)
    , selectedIndex_(0)
    , scrollOffset_(0) {
    visibleRows_ = std::max(0, height_ - 3);
}

void ProcessListPane::Update(const std::vector<ProcessRow>& processes) {
    processes_ = processes;
    SortProcesses();

    if (selectedIndex_ >= static_cast<int>(processes_.size())) {
        selectedIndex_ = std::max(0, static_cast<int>(processes_.size()) - 1);
    }

    if (selectedIndex_ < scrollOffset_) {
        scrollOffset_ = selectedIndex_;
    } else if (selectedIndex_ >= scrollOffset_ + visibleRows_) {
        scrollOffset_ = std::max(0, selectedIndex_ - visibleRows_ + 1);
    }
}

void ProcessListPane::Render() {
    const auto& theme = ConsoleUI::GetTheme();
    ConsoleUI::DrawPanel(x_, y_, width_, height_, "Processes", theme.accentPrimary, theme.surface);

    auto headerLabel = [&](ProcessSortColumn column, const char* title) {
        if (sortColumn_ == column) {
            return std::string(title) + (sortAscending_ ? " ▲" : " ▼");
        }
        return std::string(title);
    };

    std::ostringstream header;
    header << std::left << std::setw(24) << headerLabel(ProcessSortColumn::Name, "Name")
           << std::right << std::setw(8) << headerLabel(ProcessSortColumn::PID, "PID")
           << std::setw(7) << headerLabel(ProcessSortColumn::CPU, "CPU")
           << std::setw(12) << headerLabel(ProcessSortColumn::Memory, "Memory");
    ConsoleUI::WriteAt(x_ + 1, y_ + 1, header.str(), theme.textMuted, theme.surface);

    int rowsToRender = std::min(visibleRows_, static_cast<int>(processes_.size()) - scrollOffset_);
    for (int i = 0; i < visibleRows_; ++i) {
        int cursorY = y_ + 2 + i;
        ConsoleUI::MoveCursor(x_ + 1, cursorY);

        if (i < rowsToRender) {
            int processIndex = scrollOffset_ + i;
            const ProcessRow& process = processes_[processIndex];

            std::string processName = process.name;
            if (processName.length() > 23) {
                processName = processName.substr(0, 20) + "...";
            }

            std::ostringstream row;
            row << std::left << std::setw(24) << processName
                << std::right << std::setw(8) << process.pid
                << std::setw(6) << std::fixed << std::setprecision(1) << process.cpuPercent << "%"
                << std::setw(12) << FormatBytes(process.memWorkingSetBytes);

            if (processIndex == selectedIndex_) {
                ConsoleUI::SetColor(theme.background, theme.accentPrimary);
            } else {
                ConsoleUI::SetColor(theme.textSecondary, theme.surface);
            }

            std::string rowText = row.str();
            std::cout << rowText;

            int remaining = width_ - 2 - static_cast<int>(rowText.length());
            for (int j = 0; j < remaining; ++j) {
                std::cout << ' ';
            }
        } else {
            ConsoleUI::SetColor(theme.textMuted, theme.surface);
            for (int j = 0; j < width_ - 2; ++j) {
                std::cout << ' ';
            }
        }
    }

    if (processes_.size() > static_cast<size_t>(visibleRows_)) {
        int totalRows = static_cast<int>(processes_.size());
        int scrollBarHeight = visibleRows_;
        int thumbSize = std::max(1, (visibleRows_ * scrollBarHeight) / totalRows);
        int thumbPosition = (scrollOffset_ * scrollBarHeight) / totalRows;

        for (int i = 0; i < scrollBarHeight; ++i) {
            ConsoleUI::MoveCursor(x_ + width_ - 2, y_ + 2 + i);
            if (i >= thumbPosition && i < thumbPosition + thumbSize) {
                ConsoleUI::SetColor(theme.accentSecondary, theme.surfaceAlt);
                std::cout << "█";
            } else {
                ConsoleUI::SetColor(theme.textMuted, theme.surfaceAlt);
                std::cout << "░";
            }
        }
    }

    ConsoleUI::ResetColor();
}

void ProcessListPane::HandleInput(char key) {
    switch (key) {
        case 'w':
        case 'W':
        case VK_UP:
            if (selectedIndex_ > 0) {
                --selectedIndex_;
            }
            break;

        case 's':
        case 'S':
        case VK_DOWN:
            if (selectedIndex_ < static_cast<int>(processes_.size()) - 1) {
                ++selectedIndex_;
            }
            break;

        case '1':
            if (sortColumn_ == ProcessSortColumn::Name) {
                sortAscending_ = !sortAscending_;
            } else {
                sortColumn_ = ProcessSortColumn::Name;
                sortAscending_ = true;
            }
            SortProcesses();
            break;

        case '2':
            if (sortColumn_ == ProcessSortColumn::PID) {
                sortAscending_ = !sortAscending_;
            } else {
                sortColumn_ = ProcessSortColumn::PID;
                sortAscending_ = true;
            }
            SortProcesses();
            break;

        case '3':
            if (sortColumn_ == ProcessSortColumn::CPU) {
                sortAscending_ = !sortAscending_;
            } else {
                sortColumn_ = ProcessSortColumn::CPU;
                sortAscending_ = false;
            }
            SortProcesses();
            break;

        case '4':
            if (sortColumn_ == ProcessSortColumn::Memory) {
                sortAscending_ = !sortAscending_;
            } else {
                sortColumn_ = ProcessSortColumn::Memory;
                sortAscending_ = false;
            }
            SortProcesses();
            break;
    }
}

const ProcessRow* ProcessListPane::GetSelectedProcess() const {
    if (selectedIndex_ >= 0 && selectedIndex_ < static_cast<int>(processes_.size())) {
        return &processes_[selectedIndex_];
    }
    return nullptr;
}

void ProcessListPane::SortProcesses() {
    switch (sortColumn_) {
        case ProcessSortColumn::Name:
            std::sort(processes_.begin(), processes_.end(),
                      [this](const ProcessRow& a, const ProcessRow& b) {
                          std::string_view nameA(a.name);
                          std::string_view nameB(b.name);
                          return sortAscending_ ? nameA < nameB : nameA > nameB;
                      });
            break;

        case ProcessSortColumn::PID:
            std::sort(processes_.begin(), processes_.end(),
                      [this](const ProcessRow& a, const ProcessRow& b) {
                          return sortAscending_ ? a.pid < b.pid : a.pid > b.pid;
                      });
            break;

        case ProcessSortColumn::CPU:
            std::sort(processes_.begin(), processes_.end(),
                      [this](const ProcessRow& a, const ProcessRow& b) {
                          return sortAscending_ ? a.cpuPercent < b.cpuPercent : a.cpuPercent > b.cpuPercent;
                      });
            break;

        case ProcessSortColumn::Memory:
            std::sort(processes_.begin(), processes_.end(),
                      [this](const ProcessRow& a, const ProcessRow& b) {
                          return sortAscending_
                                     ? a.memWorkingSetBytes < b.memWorkingSetBytes
                                     : a.memWorkingSetBytes > b.memWorkingSetBytes;
                      });
            break;

        default:
            break;
    }
}

ProcessDetailsPane::ProcessDetailsPane(int x, int y, int width, int height)
    : x_(x)
    , y_(y)
    , width_(width)
    , height_(height)
    , selectedProcess_(nullptr) {
}

void ProcessDetailsPane::Update(const ProcessRow* process) {
    selectedProcess_ = process;
}

void ProcessDetailsPane::Render() {
    const auto& theme = ConsoleUI::GetTheme();
    ConsoleUI::DrawPanel(x_, y_, width_, height_, "Details", theme.accentSecondary, theme.surface);

    if (!selectedProcess_) {
        ConsoleUI::WriteAt(x_ + 2, y_ + 2, "No process selected", theme.textMuted, theme.surface);
        return;
    }

    int currentY = y_ + 2;
    std::string nameLine = std::string("Name: ") + selectedProcess_->name;
    ConsoleUI::WriteAt(x_ + 2, currentY++, nameLine,
                       theme.textSecondary, theme.surface);
    ConsoleUI::WriteAt(x_ + 2, currentY++, "PID:  " + std::to_string(selectedProcess_->pid),
                       theme.textSecondary, theme.surface);

    std::ostringstream cpuLine;
    cpuLine << "CPU:  " << std::fixed << std::setprecision(2) << selectedProcess_->cpuPercent << "%";
    ConsoleUI::WriteAt(x_ + 2, currentY++, cpuLine.str(), theme.warning, theme.surface);

    ConsoleUI::WriteAt(x_ + 2, currentY++, "Memory: " + FormatBytes(selectedProcess_->memWorkingSetBytes),
                       theme.accentSecondary, theme.surface);

    currentY++;
    ConsoleUI::WriteAt(x_ + 2, currentY++, "Memory Breakdown", theme.textMuted, theme.surface);
    ConsoleUI::WriteAt(x_ + 4, currentY++, "Working Set: " + FormatBytes(selectedProcess_->memWorkingSetBytes),
                       theme.textSecondary, theme.surface);
    ConsoleUI::WriteAt(x_ + 4, currentY++, "Private:     " + FormatBytes(selectedProcess_->memPrivateBytes),
                       theme.textSecondary, theme.surface);

    currentY++;
    ConsoleUI::WriteAt(x_ + 2, currentY++, "I/O Activity", theme.textMuted, theme.surface);
    ConsoleUI::WriteAt(x_ + 4, currentY++, "Read:  " + FormatThroughput(selectedProcess_->diskReadBps),
                       theme.success, theme.surface);
    ConsoleUI::WriteAt(x_ + 4, currentY++, "Write: " + FormatThroughput(selectedProcess_->diskWriteBps),
                       theme.warning, theme.surface);

    currentY++;
    ConsoleUI::WriteAt(x_ + 2, currentY++, "Handles: " + std::to_string(selectedProcess_->handleCount),
                       theme.textSecondary, theme.surface);
    ConsoleUI::WriteAt(x_ + 2, currentY++, "Threads: " + std::to_string(selectedProcess_->threadCount),
                       theme.textSecondary, theme.surface);
}

Dashboard::Dashboard()
    : running_(false)
    , currentLayout_(LayoutMode::Overview)
    , updateInterval_(std::chrono::milliseconds(500)) {
    latestMetrics_.memoryTotalBytes = 1;

    auto consoleSize = ConsoleUI::GetConsoleSize();
    cpuPane_ = std::make_unique<CPUPane>(1, 1, 60, 18);
    memoryPane_ = std::make_unique<MemoryPane>(32, 1, 60, 18);
    diskPane_ = std::make_unique<DiskPane>(1, 20, 60, 18);
    networkPane_ = std::make_unique<NetworkPane>(32, 20, 60, 18);

    processListPane_ = std::make_unique<ProcessListPane>(1, 2, 80, 30);
    processDetailsPane_ = std::make_unique<ProcessDetailsPane>(82, 2, 40, 30);

    inputHandler_ = std::make_unique<InputHandler>();

    lastConsoleSize_ = consoleSize;
    RecalculateLayout(lastConsoleSize_);
}

Dashboard::~Dashboard() = default;

void Dashboard::RecalculateLayout(const std::pair<int, int>& consoleSize) {
    int width = std::max(100, consoleSize.first);
    int height = std::max(32, consoleSize.second);

    const int topMargin = 2;
    const int bottomMargin = 2;
    const int sideMargin = 1;
    const int columnGap = 2;
    const int rowGap = 1;

    int contentWidth = std::max(40, width - sideMargin * 2);
    int contentHeight = std::max(12, height - (topMargin + bottomMargin));

    int paneWidth = std::max(30, (contentWidth - columnGap) / 2);
    int paneHeight = std::max(10, (contentHeight - rowGap) / 2);

    int leftX = sideMargin;
    int rightX = sideMargin + paneWidth + columnGap;
    int topY = topMargin;
    int bottomY = topMargin + paneHeight + rowGap;

    cpuPane_->SetPosition(leftX, topY);
    cpuPane_->SetSize(paneWidth, paneHeight);

    memoryPane_->SetPosition(rightX, topY);
    memoryPane_->SetSize(contentWidth - paneWidth - columnGap, paneHeight);

    diskPane_->SetPosition(leftX, bottomY);
    diskPane_->SetSize(paneWidth, contentHeight - paneHeight - rowGap);

    networkPane_->SetPosition(rightX, bottomY);
    networkPane_->SetSize(contentWidth - paneWidth - columnGap, contentHeight - paneHeight - rowGap);

    int processListWidth = std::max(50, (contentWidth * 2) / 3);
    int processDetailsWidth = std::max(30, contentWidth - processListWidth - columnGap);

    processListPane_->SetPosition(leftX, topMargin);
    processListPane_->SetSize(processListWidth, contentHeight);

    processDetailsPane_->SetPosition(leftX + processListWidth + columnGap, topMargin);
    processDetailsPane_->SetSize(processDetailsWidth, contentHeight);
}

void Dashboard::Run() {
    running_ = true;

    ConsoleUI::Initialize();

    ConsoleTheme theme;
    theme.background = ConsoleColor::Black;
    theme.surface = ConsoleColor::DarkBlue;
    theme.surfaceAlt = ConsoleColor::DarkGray;
    theme.accentPrimary = ConsoleColor::Blue;
    theme.accentSecondary = ConsoleColor::Cyan;
    theme.textPrimary = ConsoleColor::White;
    theme.textSecondary = ConsoleColor::Gray;
    theme.textMuted = ConsoleColor::DarkGray;
    theme.success = ConsoleColor::Green;
    theme.warning = ConsoleColor::Yellow;
    theme.danger = ConsoleColor::Red;
    ConsoleUI::ApplyTheme(theme);

    lastConsoleSize_ = ConsoleUI::GetConsoleSize();
    RecalculateLayout(lastConsoleSize_);

    ConsoleUI::ClearScreen();
    ConsoleUI::HideCursor();

    LOG_INFO("Starting System Monitor Dashboard");

    try {
        while (running_) {
            Update();
            Render();
            HandleInput();
            Sleep(static_cast<DWORD>(updateInterval_.count()));
        }
    } catch (const std::exception& ex) {
        LOG_ERROR("Dashboard error: " + std::string(ex.what()));
    }

    ConsoleUI::ShowCursor();
    ConsoleUI::ResetColor();
    ConsoleUI::ClearScreen();

    LOG_INFO("System Monitor Dashboard stopped");
}

void Dashboard::Stop() {
    running_ = false;
}

void Dashboard::Update() {
    SystemMetrics metricsCopy;
    std::vector<ProcessRow> processesCopy;
    {
        std::lock_guard<std::mutex> lock(dataMutex_);
        metricsCopy = latestMetrics_;
        processesCopy = latestProcesses_;
    }

    if (currentLayout_ == LayoutMode::Overview) {
        cpuPane_->Update(metricsCopy, processesCopy);
        memoryPane_->Update(metricsCopy, processesCopy);
        diskPane_->Update(metricsCopy, processesCopy);
        networkPane_->Update(metricsCopy, processesCopy);
    } else {
        processListPane_->Update(processesCopy);
        processDetailsPane_->Update(processListPane_->GetSelectedProcess());
    }
}

void Dashboard::UpdateData(const SystemMetrics& metrics, const std::vector<ProcessRow>& processes) {
    std::lock_guard<std::mutex> lock(dataMutex_);
    latestMetrics_ = metrics;
    latestProcesses_ = processes;
}

void Dashboard::Render() {
    auto consoleSize = ConsoleUI::GetConsoleSize();
    if (consoleSize != lastConsoleSize_) {
        RecalculateLayout(consoleSize);
        ConsoleUI::ClearScreen();
        lastConsoleSize_ = consoleSize;
    }

    std::time_t now = std::time(nullptr);
    std::tm localTime {};
#if defined(_WIN32)
    localtime_s(&localTime, &now);
#else
    localtime_r(&now, &localTime);
#endif
    std::ostringstream subtitle;
    subtitle << (currentLayout_ == LayoutMode::Overview ? "Overview Dashboard" : "Process Explorer")
             << " • " << std::put_time(&localTime, "%a %d %b %H:%M:%S");

    ConsoleUI::DrawTitleBar("System Resource Monitor", subtitle.str());

    if (currentLayout_ == LayoutMode::Overview) {
        cpuPane_->Render();
        memoryPane_->Render();
        diskPane_->Render();
        networkPane_->Render();
    } else {
        processListPane_->Render();
        processDetailsPane_->Render();
    }

    SystemMetrics metricsSnapshot;
    size_t processCount = 0;
    {
        std::lock_guard<std::mutex> lock(dataMutex_);
        metricsSnapshot = latestMetrics_;
        processCount = latestProcesses_.size();
    }

    double memoryPercent = metricsSnapshot.memoryTotalBytes > 0
        ? (static_cast<double>(metricsSnapshot.memoryUsedBytes) / metricsSnapshot.memoryTotalBytes) * 100.0
        : 0.0;

    std::ostringstream right;
    right << std::fixed << std::setprecision(1)
          << "CPU " << metricsSnapshot.cpuUsagePercent << "%"
          << " • Mem " << memoryPercent << "%"
          << " • Procs " << processCount;

    std::ostringstream left;
    left << "Commands: Q Quit | "
         << (currentLayout_ == LayoutMode::Overview ? "P Process" : "O Overview");
    if (currentLayout_ == LayoutMode::Overview) {
        left << " | M Memory";
    } else {
        left << " | T Terminate";
    }
    left << " • Refresh " << updateInterval_.count() << "ms";

    ConsoleUI::DrawStatusBar(left.str(), right.str());
}

void Dashboard::HandleInput() {
    if (!ConsoleUI::IsKeyPressed()) {
        return;
    }

    char key = ConsoleUI::GetKeyPress();

    switch (key) {
        case 'q':
        case 'Q':
        case 27:
            Stop();
            return;

        case 'o':
        case 'O':
            currentLayout_ = LayoutMode::Overview;
            return;

        case 'p':
        case 'P':
            currentLayout_ = LayoutMode::ProcessList;
            return;

        case 'm':
        case 'M':
            if (currentLayout_ == LayoutMode::Overview) {
                memoryPane_->ToggleMemoryView();
            }
            return;
    }

    if (currentLayout_ == LayoutMode::ProcessList) {
        processListPane_->HandleInput(key);
        processDetailsPane_->Update(processListPane_->GetSelectedProcess());

        if (key == 't' || key == 'T') {
            if (const ProcessRow* selected = processListPane_->GetSelectedProcess()) {
                LOG_INFO("Terminate process requested for PID " + std::to_string(selected->pid));
            }
        }
    }
}

InputHandler::InputHandler() = default;
InputHandler::~InputHandler() = default;

bool InputHandler::HasInput() {
    return ConsoleUI::IsKeyPressed();
}

char InputHandler::GetInput() {
    return ConsoleUI::GetKeyPress();
}

void InputHandler::FlushInput() {
    while (ConsoleUI::IsKeyPressed()) {
        ConsoleUI::GetKeyPress();
    }
}

} // namespace SysMon