#include <Brute/Brute.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace {

std::string resolveUiScriptPath(int argc, char* argv[]) {
    if (argc > 1 && argv[1] && argv[1][0] != '\0') {
        return argv[1];
    }

    const std::vector<std::string> candidates = {
        "ui/main.lua",
        "examples/sandbox/ui/main.lua",
        "../examples/sandbox/ui/main.lua",
    };
    for (const auto& path : candidates) {
        if (std::filesystem::exists(path)) {
            return path;
        }
    }
    return "examples/sandbox/ui/main.lua";
}

} // namespace

int main(int argc, char* argv[]) {
    const std::string uiPath = resolveUiScriptPath(argc, argv);
    const std::filesystem::path uiDir = std::filesystem::path(uiPath).parent_path();

    Brute::ApplicationConfig config;
    config.window.title = "Brute Sandbox";
    config.window.width = 860;
    config.window.height = 720;
    config.uiScriptPath = uiPath;
    config.enableHotReload = true;
    config.typeStubsOutputPath = (uiDir / "brute_app.meta.lua").string();

    Brute::Application app(config);
    app.registerFunction(
        "getAppTitle",
        [](const Brute::ScriptArgs&) -> Brute::ScriptValue {
            return "Brute UI Framework";
        },
        {"Returns the display title for the sandbox window.", {}, "string"});
    app.registerFunction(
        "formatClickStatus",
        [](const Brute::ScriptArgs& args) -> Brute::ScriptValue {
            return "Clicks: " + std::to_string(args.getInt(0));
        },
        {"Formats the click counter status line.", {{"count", "integer"}}, "string"});
    app.registerFunction(
        "getAssetPath",
        [uiDir](const Brute::ScriptArgs& args) -> Brute::ScriptValue {
            return (uiDir / "assets" / args.getString(0)).string();
        },
        {"Resolves a file name inside the UI assets folder.", {{"fileName", "string"}}, "string"});

    return app.run();
}
