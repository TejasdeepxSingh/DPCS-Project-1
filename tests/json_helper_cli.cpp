#include "common.h"
#include "utils/json_helper.h"
#include "utils/logger.h"

#include <fstream>
#include <iostream>
#include <string>

using namespace SysMon;

namespace {
MetricSample createSample() {
    MetricSample sample{};
    sample.timestamp = JsonHelper::timestampFromString("2025-09-30T12:34:56.123Z");
    sample.cpuTotalPercent = 42.5f;
    sample.numCores = 4;
    for (size_t i = 0; i < sample.numCores && i < MAX_CPU_CORES; ++i) {
        sample.cpuPerCorePercent[i] = static_cast<float>(10.0 + i * 5.0);
    }
    sample.memUsedBytes = 8ull * 1024 * 1024 * 1024;
    sample.memTotalBytes = 16ull * 1024 * 1024 * 1024;
    sample.memAvailableBytes = sample.memTotalBytes - sample.memUsedBytes;
    sample.pageFileUsedBytes = 2ull * 1024 * 1024 * 1024;
    sample.pageFileTotalBytes = 4ull * 1024 * 1024 * 1024;
    sample.diskReadBps = 512ull * 1024;
    sample.diskWriteBps = 256ull * 1024;
    sample.diskQueueLength = 3;
    sample.netUpBps = 64ull * 1024;
    sample.netDownBps = 128ull * 1024;
    sample.netConnectionCount = 12;
    sample.systemLoadPercent = 55.0f;
    sample.processCount = 123;
    sample.threadCount = 456;
    sample.handleCount = 789;
    return sample;
}

Settings createDefaultSettings() {
    Settings settings{};
    settings.validate();
    return settings;
}

void printUsage() {
    std::cerr << "Usage: json_helper_cli <command> [args]\n";
    std::cerr << "Commands:\n";
    std::cerr << "  metric-export                  Output sample metric JSON to stdout\n";
    std::cerr << "  metric-parse <file>           Parse metric JSON file and print summary\n";
    std::cerr << "  settings-validate <file>      Validate settings JSON file\n";
    std::cerr << "  settings-export                Output default settings JSON to stdout\n";
}
} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        printUsage();
        return 1;
    }

    const std::string command = argv[1];

    if (command == "metric-export") {
        auto json = JsonHelper::fromMetricSample(createSample());
        std::cout << json.toString(true) << std::endl;
        return 0;
    }

    if (command == "metric-parse") {
        if (argc < 3) {
            std::cerr << "metric-parse requires <file> argument\n";
            return 1;
        }
        const std::string path = argv[2];
        auto jsonResult = JsonHelper::parseFile(path);
        if (jsonResult.hasError()) {
            std::cerr << "failed to parse JSON: " << jsonResult.errorMessage() << std::endl;
            return 2;
        }
        auto sampleResult = JsonHelper::toMetricSample(jsonResult.value());
        if (sampleResult.hasError()) {
            std::cerr << "failed to convert metric sample: " << sampleResult.errorMessage() << std::endl;
            return 3;
        }
        const auto& sample = sampleResult.value();
        std::cout << "metric parse ok "
                  << "cpuTotalPercent=" << sample.cpuTotalPercent << ' '
                  << "numCores=" << static_cast<int>(sample.numCores) << ' '
                  << "processCount=" << sample.processCount << std::endl;
        return 0;
    }

    if (command == "settings-validate") {
        if (argc < 3) {
            std::cerr << "settings-validate requires <file> argument\n";
            return 1;
        }
        const std::string path = argv[2];
        auto jsonResult = JsonHelper::parseFile(path);
        if (jsonResult.hasError()) {
            std::cerr << "failed to parse JSON: " << jsonResult.errorMessage() << std::endl;
            return 2;
        }
        auto settingsResult = JsonHelper::toSettings(jsonResult.value());
        if (settingsResult.hasError()) {
            std::cerr << "invalid settings: " << settingsResult.errorMessage() << std::endl;
            return 3;
        }
        const auto& settings = settingsResult.value();
        std::cout << "settings valid "
                  << "refreshIntervalMs=" << settings.refreshIntervalMs << ' '
                  << "historyLength=" << settings.historyLength << ' '
                  << "lowResourceMode=" << (settings.lowResourceMode ? "true" : "false") << std::endl;
        return 0;
    }

    if (command == "settings-export") {
        auto json = JsonHelper::fromSettings(createDefaultSettings());
        std::cout << json.toString(true) << std::endl;
        return 0;
    }

    printUsage();
    return 1;
}
