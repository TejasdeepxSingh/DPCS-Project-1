#pragma once
#include <string>
#include <cstdint>

namespace SysMon {

struct ProcessRow {
    std::string imageName;
    std::string name;  // UI expects this field
    uint32_t pid = 0;
    double cpuPercent = 0.0;
    uint64_t memoryBytes = 0;
    uint64_t memWorkingSetBytes = 0;  // UI expects this field
    double diskReadBps = 0.0;  // UI expects this field
    double diskWriteBps = 0.0; // UI expects this field
    std::string status = "Running";
};

}