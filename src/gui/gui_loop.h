#pragma once
#include <atomic>
namespace SysMon { class Application; class GuiLoop { public: explicit GuiLoop(Application& app):app_(app),stop_(false){} void requestStop(){stop_=true;} int run(); private: Application& app_; std::atomic<bool> stop_; }; }
