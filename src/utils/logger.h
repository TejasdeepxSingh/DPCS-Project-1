#pragma once
#include <string>

namespace SysMon {

// Stub logger for UI-only build
class Logger {
public:
    static void info(const std::string& message) {
        // No-op for UI demo
    }
    
    static void warning(const std::string& message) {
        // No-op for UI demo
    }
    
    static void error(const std::string& message) {
        // No-op for UI demo
    }
    
    static void debug(const std::string& message) {
        // No-op for UI demo
    }
};

// Global logger instance
extern Logger logger;

}