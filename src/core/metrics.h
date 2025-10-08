#pragma once
#include <cstdint>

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

}