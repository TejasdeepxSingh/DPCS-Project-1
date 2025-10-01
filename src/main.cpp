#include "application.h"
#include "common.h"
#include <iostream>
#include <exception>

using namespace SysMon;

/**
 * @brief Main entry point for System Resource Monitor
 * 
 * Initializes and runs the application with proper error handling
 * and resource cleanup.
 */
int main(int argc, char* argv[]) {
    try {
        // Get the global application instance
        Application& app = getApplication();
        
        // Initialize the application
        ErrorCode initResult = app.initialize(argc, argv);
        if (initResult != ErrorCode::Success) {
            if (initResult == ErrorCode::Success) {
                // This handles cases like --help or --version where we exit successfully
                return 0;
            } else {
                std::cerr << "Failed to initialize application: " << static_cast<int>(initResult) << std::endl;
                return static_cast<int>(initResult);
            }
        }
        
        // Display startup banner
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════════════════════╗\n";
        std::cout << "║                System Resource Monitor v" << VERSION_STRING << "                   ║\n";
        std::cout << "║                    " << ORGANIZATION_NAME << "                     ║\n";
        std::cout << "╠════════════════════════════════════════════════════════════════╣\n";
        std::cout << "║  Lightweight Windows system monitoring with process management ║\n";
        std::cout << "║  Press 'Q' to quit, 'H' for help, 'C' for configuration       ║\n";
        std::cout << "╚════════════════════════════════════════════════════════════════╝\n";
        std::cout << "\n";
        
        // Log startup information
        LOG_INFO("=== System Resource Monitor Started ===");
        LOG_INFO("Version: " + std::string(VERSION_STRING));
        LOG_INFO("Platform: " + getWindowsVersion());
        LOG_INFO("Computer: " + getComputerName());
        LOG_INFO("User: " + getCurrentUserName());
        LOG_INFO("Elevated: " + std::string(isRunningAsAdministrator() ? "Yes" : "No"));
        
        // Run the application
        ErrorCode runResult = app.run();
        
        // Shutdown gracefully
        app.shutdown();
        
        LOG_INFO("=== System Resource Monitor Ended ===");
        
        if (runResult != ErrorCode::Success) {
            std::cerr << "Application ended with error: " << static_cast<int>(runResult) << std::endl;
            return static_cast<int>(runResult);
        }
        
        return 0;
        
    } catch (const std::bad_alloc& e) {
        std::cerr << "FATAL: Out of memory: " << e.what() << std::endl;
        return static_cast<int>(ErrorCode::InsufficientMemory);
        
    } catch (const std::exception& e) {
        std::cerr << "FATAL: Unhandled exception: " << e.what() << std::endl;
        return static_cast<int>(ErrorCode::UnknownError);
        
    } catch (...) {
        std::cerr << "FATAL: Unknown exception occurred" << std::endl;
        return static_cast<int>(ErrorCode::UnknownError);
    }
}

/**
 * @brief Windows-specific DLL entry point
 * 
 * Required for Windows applications that use DLLs
 */
#ifdef _WIN32
BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    (void)hModule;
    (void)lpReserved;
    switch (ul_reason_for_call) {
        case DLL_PROCESS_ATTACH:
        case DLL_THREAD_ATTACH:
        case DLL_THREAD_DETACH:
        case DLL_PROCESS_DETACH:
            break;
    }
    return TRUE;
}
#endif