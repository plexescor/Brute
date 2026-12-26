#pragma once

#include <Brute/Export.hpp>
#include <Brute/lua/ScriptValue.hpp>
#include <Brute/platform/PlatformWindow.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Brute {

class IPlatformWindow;
class UiRuntime;

struct ApplicationFontWeight {
    int weight = 400;
    std::string path;
};

struct ApplicationConfig {
    WindowConfig window;
    std::string uiScriptPath = "ui/main.lua";
    bool enableHotReload = false;
    bool logFrames = false;
    float tooltipDelaySeconds = 0.35f;
    int targetFramesPerSecond = 60;
    // Leave empty to load default Windows system Segoe UI weights (400/600/700/800).
    std::vector<ApplicationFontWeight> fonts;
    // Optional system tray icon tooltip and popup menu items.
    std::string trayTooltip;
    std::vector<TrayMenuItem> trayMenuItems;
    // Optional path where Application::run() writes auto-generated LuaLS `---@meta`
    // stubs for all host-registered values and functions (e.g. "ui/brute_app.meta.lua").
    std::string typeStubsOutputPath;
};

// High-level single-threaded host runner that manages window creation,
// CPU rendering, font loading, input/focus/popup/tooltip dispatch, hot reload,
// animations, timers, and deterministic teardown.
// Power users may ignore Application and drive IPlatformWindow, CPUBackend,
// and UiRuntime directly.
class BRUTE_API Application {
public:
    using TrayMenuCallback = std::function<void(std::uint32_t itemId)>;

    explicit Application(ApplicationConfig config = {});
    ~Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    // Register host C++ functions and values callable from UI scripts.
    void registerFunction(std::string name, ScriptFunction callback, ScriptFunctionMeta meta = {});
    void registerFunction(std::string tableName, std::string name, ScriptFunction callback, ScriptFunctionMeta meta = {});
    void registerValue(std::string name, ScriptValue value, std::string description = {});
    void registerValue(std::string tableName, std::string name, ScriptValue value, std::string description = {});
    void addModulePath(std::string directoryPath);
    bool writeLuaTypeStubs(const std::string& outputPath) const;

    void setTrayMenuCallback(TrayMenuCallback callback);
    void setTitle(const std::string& title);
    void quit();

    UiRuntime& getUiRuntime();
    IPlatformWindow* getWindow();

    // Loads the UI script, opens the window, runs the main loop, and returns an exit code.
    int run();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace Brute
