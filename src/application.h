#pragma once

namespace SysMon {

// Stub application class for UI-only build
class Application {
public:
    bool isRunning() const { return true; }
    void shutdown() { }
};

// Global application instance
inline Application& getApplication() {
    static Application app;
    return app;
}

}