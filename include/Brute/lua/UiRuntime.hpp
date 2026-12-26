#pragma once

#include <Brute/Export.hpp>
#include <Brute/lua/ScriptValue.hpp>

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Brute {

class ImageCache;
class Widget;

// Invoked immediately before an active widget tree is torn down so the host app
// can clear any non-owning transient pointers (e.g. hovered/pressed/focused widgets).
using BeforeTeardownCallback = std::function<void()>;

// Manages the embedded scripting VM, built-in ui.* API, host-registered functions
// and values, timers, animations, ImageCache, and the C++-owned widget tree.
// Completely hides Lua and sol2 from embedding C++ applications.
//
// Ownership & teardown order (see docs/contributing/lua-ownership.md):
//   1. Host clears transient pointers via BeforeTeardownCallback.
//   2. timers_ and animations_ are cleared.
//   3. widgetsById_ lookup map is cleared.
//   4. root_ std::unique_ptr<Widget> is reset (destroying all widgets and closures).
//   5. callbacks_ vector is cleared while the scripting VM is alive.
//   6. The scripting VM is destroyed last.
class BRUTE_API UiRuntime {
public:
    UiRuntime();
    ~UiRuntime();

    UiRuntime(const UiRuntime&) = delete;
    UiRuntime& operator=(const UiRuntime&) = delete;

    // Registers a host C++ callback under `app.<name>` (or `<tableName>.<name>`).
    // Optional metadata enriches auto-generated LuaLS stubs written by writeLuaTypeStubs().
    // Registrations persist across initial load and hot reloads.
    void registerFunction(std::string name, ScriptFunction callback, ScriptFunctionMeta meta = {});
    void registerFunction(std::string tableName, std::string name, ScriptFunction callback, ScriptFunctionMeta meta = {});

    // Registers a constant/value under `app.<name>` (or `<tableName>.<name>`).
    void registerValue(std::string name, ScriptValue value, std::string description = {});
    void registerValue(std::string tableName, std::string name, ScriptValue value, std::string description = {});

    void clearRegistrations();

    // Writes a LuaLS `---@meta` definition file describing all registered tables,
    // values, and functions. Only rewrites the file when content changes.
    bool writeLuaTypeStubs(const std::string& outputPath) const;

    // Adds a directory to the script module search path (for `require("module")`).
    void addModulePath(std::string directoryPath);

    void setBeforeTeardownCallback(BeforeTeardownCallback callback);

    bool loadFile(const std::string& filePath);
    bool loadString(const std::string& scriptSource, const std::string& chunkName = "inline");
    bool reload();
    void unload();

    // Advances active property animations AND scheduled timers by deltaSeconds.
    // Returns true if any animation or timer fired/updated this frame.
    bool updateAnimations(float deltaSeconds);
    bool hasActiveAnimations() const;
    bool hasActiveTimers() const;

    bool isLoaded() const;
    Widget* getRoot() const;
    Widget* findWidgetById(const std::string& id) const;

    const std::string& getLastError() const;
    const std::string& getCurrentFilePath() const;

private:
    struct LoadedUi;
    struct RegisteredFunction {
        std::string tableName;
        std::string name;
        ScriptFunction callback;
        ScriptFunctionMeta meta;
    };
    struct RegisteredValue {
        std::string tableName;
        std::string name;
        ScriptValue value;
        std::string description;
    };

    bool commitCandidate(std::unique_ptr<LoadedUi> candidate, const std::string& sourcePath);
    std::unique_ptr<LoadedUi> createCandidateState() const;
    bool parseAndBuildTree(LoadedUi& ui, const std::string& chunkName, const std::string& source, bool isFile);

    std::vector<RegisteredFunction> registeredFunctions_;
    std::vector<RegisteredValue> registeredValues_;
    std::vector<std::string> modulePaths_;
    BeforeTeardownCallback beforeTeardown_;
    std::unique_ptr<ImageCache> imageCache_;
    std::unique_ptr<LoadedUi> activeUi_;
    std::string lastError_;
    std::string currentFilePath_;
};

} // namespace Brute
