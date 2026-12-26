# C++ Embedding Guide

This guide covers consuming **Brute** from a C++20 application via an installed SDK, `add_subdirectory()`, or `FetchContent`, registering custom C++ functions callable from UI scripts, and running the application loop.

If you are only writing `.lua` UI files, go straight to the [Lua UI Scripting Guide](lua-ui.md).

## Consuming Brute with CMake

### Option 1: Installed SDK (`find_package`)

Install Brute once:

```powershell
cmake -S Brute -B Brute/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Brute/build
cmake --install Brute/build --prefix Brute/dist
```

Then in your application's `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.20)
project(HelloBrute LANGUAGES CXX)

find_package(Brute CONFIG REQUIRED)

add_executable(HelloBrute src/main.cpp)
target_link_libraries(HelloBrute PRIVATE Brute::Brute)

# Copy Brute.dll next to the .exe if linking against a shared build (BRUTE_BUILD_SHARED=ON).
get_target_property(BRUTE_LIB_TYPE Brute::Brute TYPE)
if(WIN32 AND BRUTE_LIB_TYPE STREQUAL "SHARED_LIBRARY")
    add_custom_command(TARGET HelloBrute POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:Brute::Brute>
            $<TARGET_FILE_DIR:HelloBrute>
    )
endif()
```

Configure with `-DCMAKE_PREFIX_PATH="C:/path/to/Brute/dist"`.

### Option 2: `add_subdirectory`

```cmake
set(BRUTE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BRUTE_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/Brute)

add_executable(HelloBrute src/main.cpp)
target_link_libraries(HelloBrute PRIVATE Brute::Brute)
```

### Option 3: `FetchContent`

```cmake
include(FetchContent)
FetchContent_Declare(brute GIT_REPOSITORY <repo-url> GIT_TAG main)
set(BRUTE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BRUTE_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(brute)

add_executable(HelloBrute src/main.cpp)
target_link_libraries(HelloBrute PRIVATE Brute::Brute)
```

> **Note on shared (DLL) builds:** Brute's public API uses C++20 STL types (`std::string`, `std::vector`, `std::function`). Static linking (`BRUTE_BUILD_SHARED=OFF`, the default) is ABI-safe and requires no runtime DLL deployment. If you enable `BRUTE_BUILD_SHARED=ON` on Windows, compile both Brute and your app with the same MSVC toolset, build configuration, and `/MD` CRT.

## Worked Example: Hello Counter App (C++ + Lua)

Notice that the C++ application includes **only `<Brute/Brute.hpp>`** — no `<windows.h>`, no `lua.h`, and no `sol/sol.hpp`.

### C++ Host (`src/main.cpp`)

```cpp
#include <Brute/Brute.hpp>

int main() {
    Brute::ApplicationConfig config;
    config.window.title = "Hello Brute";
    config.window.width = 640;
    config.window.height = 400;
    config.uiScriptPath = "ui/main.lua";
    config.enableHotReload = true;

    Brute::Application app(config);
    app.registerFunction("getAppTitle", [](const Brute::ScriptArgs&) -> Brute::ScriptValue {
        return "Brute Counter";
    });
    app.registerFunction("formatClickStatus", [](const Brute::ScriptArgs& args) -> Brute::ScriptValue {
        return "Clicks: " + std::to_string(args.getInt(0));
    });

    return app.run();
}
```

### UI Script (`ui/main.lua`)

```lua
local clickCount = 0

return {
    type = "Window",
    id = "root",
    backgroundColor = "#0F172A",
    padding = 32,
    children = {
        {
            type = "VerticalBox",
            spacing = 16,
            padding = 0,
            alignment = "center",
            children = {
                {
                    type = "Text",
                    text = app.getAppTitle(),
                    fontSize = 28,
                    fontWeight = 700,
                    color = "#F8FAFC",
                },
                {
                    type = "Text",
                    id = "status",
                    text = app.formatClickStatus(clickCount),
                    fontSize = 18,
                    color = "#94A3B8",
                },
                {
                    type = "Button",
                    label = "Click Me",
                    paddingX = 20,
                    paddingY = 10,
                    onClick = function()
                        clickCount = clickCount + 1
                        ui.setText("status", app.formatClickStatus(clickCount))
                    end,
                },
            },
        },
    },
}
```

## Host-to-Script Bridge (`ScriptValue` & `ScriptArgs`)

Include `<Brute/lua/ScriptValue.hpp>` (included automatically by `<Brute/Brute.hpp>`):

- `Brute::ScriptValue` holds `nil` (`std::monostate`), `bool`, `std::int64_t`, `double`, `std::string`, `ScriptArray` (`std::vector<ScriptValue>`), or `ScriptMap` (`std::unordered_map<std::string, ScriptValue>`).
- `Brute::ScriptArgs` provides safe bounds-checked getters: `getBool(i)`, `getInt(i)`, `getDouble(i)`, `getString(i)`, `getArray(i)`, and `getMap(i)`.
- `registerFunction(name, fn)` / `registerValue(name, value)` expose entries under `app.*`; the 3-argument overload `registerFunction(tableName, name, fn)` places them under a custom Lua table name.
- Exceptions thrown by host C++ callbacks are caught and logged cleanly without crashing the app.
- Use `addModulePath(dir)` to add directories to the script `require()` search path.

### Generating Editor Autocomplete Stubs (`---@meta`)

Provide optional `ScriptFunctionMeta` when registering functions and set `config.typeStubsOutputPath` (or call `writeLuaTypeStubs(path)` directly) so Brute emits LuaLS type stubs for your app's custom API automatically (rewriting only when contents change):

```cpp
config.typeStubsOutputPath = "ui/brute_app.meta.lua";

app.registerValue("version", "1.0.0", "Application version string.");
app.registerFunction(
    "formatClickStatus",
    [](const Brute::ScriptArgs& args) -> Brute::ScriptValue {
        return "Clicks: " + std::to_string(args.getInt(0));
    },
    {
        "Formats the click counter label.",
        {{"count", "integer"}},
        "string",
    });
```

Functions registered without metadata still emit stubs (`---@param ... any` / `---@return any`) so their names always autocomplete. See [Editor Autocomplete in the Lua UI Guide](lua-ui.md#editor-autocomplete--type-checking-luals) for `.luarc.json` setup.

## Frameless Windows & System Tray Menus

```cpp
Brute::ApplicationConfig config;
config.window.title = "My App";
config.window.width = 960;
config.window.height = 680;
config.window.noFrame = true;
config.window.minWidth = 480;
config.window.minHeight = 360;
config.window.titleBarHeight = 36;
config.trayTooltip = "My App";
config.trayMenuItems = {
    {1, "Show Window", false},
    {0, "", true}, // separator
    {2, "Quit", false},
};

Brute::Application app(config);
app.setTrayMenuCallback([&](std::uint32_t itemId) {
    if (itemId == 1 && app.getWindow()) app.getWindow()->showWindow();
    if (itemId == 2) app.quit();
});
return app.run();
```

## Low-Level Embedding APIs

If you prefer managing your own event/render loop instead of `Brute::Application`, include individual headers from `<Brute/...>`:

| Header | Key Symbols | Purpose |
| --- | --- | --- |
| `<Brute/platform/PlatformWindow.hpp>` | `createPlatformWindow`, `IPlatformWindow`, `WindowConfig`, `TrayMenuItem`, `PlatformEvent`, `CursorShape`, `KeyCode` | Window creation, OS event pumping, input events, cursor shapes, tray menu, frame pacing, and buffer presentation. |
| `<Brute/render/CPUBackend.hpp>` | `CPUBackend` (implements `IRenderBackend`) | CPU software renderer with nested clip-rect stack and SIMD hot paths. |
| `<Brute/render/GlyphCache.hpp>` | `GlyphCache` | Loads `.ttf` fonts by weight and caches rasterized glyph bitmaps on demand. |
| `<Brute/lua/UiRuntime.hpp>` | `UiRuntime`, `BeforeTeardownCallback` | Manages the widget tree, host registrations, animations, timers, and reloads. |
| `<Brute/lua/FileWatcher.hpp>` | `FileWatcher` | Single-threaded polling watcher for hot reload. |
