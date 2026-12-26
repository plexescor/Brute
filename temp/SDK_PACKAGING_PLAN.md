# Brute Framework Packaging & SDK Implementation Plan

Goal: turn Brute from a single-app CMake repo into a standalone, linkable, installable C++20 UI framework (`Brute.lib` / `libBrute.a`, with optional `Brute.dll` support) that any external consumer application can link to via `find_package(Brute)`, `add_subdirectory(Brute)`, `FetchContent`, or a prebuilt SDK folder.

---

## 1. Current State (What Already Works vs. What's Missing)

### Already Clean (Zero Refactor Pain)
- **Public headers are completely clean:** A scan of `src/{platform,render,widget,lua}/*.hpp` shows **zero** `<windows.h>`, `stb_*`, `nanosvg`, `lua.h`, or `sol.hpp` includes in any public header.
- **Logical layer separation already exists:** `platform`, `render`, `widget`, and `lua` have strict one-way dependencies.
- **Offline-ready third-party deps:** `stb_truetype.h`, `stb_image.h`, `nanosvg`, Lua 5.4.7, and `sol2` v3.3.0 are bundled under `third_party/` with `FetchContent` fallbacks.

### What Prevents It From Being a Real Framework Today
1. **No single linkable target:** Consumers currently have to link `brute_lua`, `brute_widget`, `brute_render`, `brute_platform`, and `lua_lib` individually.
2. **Headers live inside `src/`:** There is no public `include/` tree separated from private implementation headers (`Win32Window.hpp`, internal sources).
3. **No CMake `install()` / `export()` rules:** No `BruteConfig.cmake`, no `BruteConfigVersion.cmake`, no `Brute::Brute` alias target, and no `cmake --install` layout.
4. **Demo host app is baked into the root build:** `src/main.cpp` and `ui/` are always built alongside the engine, and `src/main.cpp` contains ~180 lines of boilerplate event/focus/tooltip/popup/render loop code every embedder currently has to copy-paste.
5. **No DLL export macros (`BRUTE_API`):** Building with `BUILD_SHARED_LIBS=ON` on Windows will not export symbols cleanly.
6. **Target-specific ISA flag is unconditional:** `SimdRasterizer.cpp` always compiles with `/arch:AVX512` on MSVC (no CMake option for portable AVX2/scalar builds if a consumer ships to other machines).
7. **Consumer `sol::state&` leak:** `UiRuntime.hpp` currently exposes `sol::state` via `setLuaRegistrar(std::function<void(sol::state&)>)` and `getLuaState()`, forcing embedders to `#include <sol/sol.hpp>` and pull in Lua headers. **Fix:** Introduce `Brute::ScriptValue`, `Brute::ScriptArgs`, and `Brute::ScriptFunction` so consumers never see Lua or `sol2` at all.

---

## 2. Static Library vs. Shared Library (DLL)

| Aspect | Static Library (`Brute.lib`) *(Recommended Default)* | Shared Library (`Brute.dll` + `Brute.lib`) |
| --- | --- | --- |
| ABI safety with C++ STL (`std::string`, `std::vector`, `std::function`, `std::unique_ptr`) | **Safe** (same toolchain/CRT/link step) | **Fragile** unless consumer uses exact same MSVC version, build type, and `/MD` CRT |
| ABI safety with scripting layer | **Safe** (zero Lua/`sol2` types in public headers) | **Much cleaner** (no `sol::state&` or header-only templates cross DLL boundary) |
| Deployment | Zero extra runtime files next to `.exe` | Must copy `Brute.dll` next to consumer `.exe` |
| Binary size / link speed | Single self-contained `.exe`; fast incremental builds | Smaller `.exe` when shared across multiple binaries |
| Symbol exports required | None | `BRUTE_API` (`__declspec(dllexport)` / `dllimport`) on every public class & free function |

### Recommendation
- **Default to `STATIC`** (`BRUTE_BUILD_SHARED=OFF`), producing a **single** self-contained `Brute.lib` (merging `platform`, `render`, `widget`, `lua`, and `lua_lib` via `OBJECT` libraries or `PUBLIC` link closure — consumers link only `Brute::Brute`).
- **Optionally support `SHARED`** (`BRUTE_BUILD_SHARED=ON`) via a generated `Brute/Export.hpp` (`BRUTE_API`) macro for consumers who specifically want a DLL and compile both sides with the exact same toolchain and `/MD`. *(Alternative if ABI-stable DLL across arbitrary compilers/languages is ever needed: add a thin `extern "C"` C ABI layer later — out of scope for now.)*

---

## 3. Target Repository Layout

```text
Brute/
  CMakeLists.txt                   # Library-first build + install/export rules
  cmake/
    BruteConfig.cmake.in           # Package config for find_package(Brute)
  include/
    Brute/
      Brute.hpp                    # Convenience umbrella header
      Export.hpp                   # BRUTE_API macro (static empty / DLL export-import)
      Version.hpp                  # Generated from CMake project(VERSION x.y.z)
      Application.hpp              # Optional high-level host loop runner (reusable!)
      platform/
        PixelBuffer.hpp
        PlatformWindow.hpp
      render/
        Types.hpp
        IRenderBackend.hpp
        CPUBackend.hpp
        GlyphCache.hpp
        ImageCache.hpp
        TextRenderer.hpp
        SoftwareRasterizer.hpp
        SimdRasterizer.hpp
      widget/
        Widget.hpp
        LayoutTypes.hpp
        Animation.hpp
        WindowWidget.hpp
        Panel.hpp
        ScrollContainer.hpp
        VerticalBox.hpp
        HorizontalBox.hpp
        TextWidget.hpp
        Button.hpp
        ImageWidget.hpp
        ListWidget.hpp
        TextInput.hpp
        TextArea.hpp
        ToggleSwitch.hpp
        Slider.hpp
        ResizeHandle.hpp
        Popup.hpp
        ProgressBar.hpp
        TimelineCanvas.hpp
      lua/
        ScriptValue.hpp            # Lua-agnostic ScriptValue, ScriptArgs, ScriptFunction
        UiRuntime.hpp              # Zero sol2/Lua types in public header
        FileWatcher.hpp
  src/
    Application.cpp                # Reusable loop/focus/popup/tooltip/hot-reload host
    platform/win32/                # Private OS implementation (never installed)
    render/                        # .cpp implementations
    widget/                        # .cpp implementations
    lua/                           # .cpp implementations
  examples/
    sandbox/                       # Moved from src/main.cpp + ui/ (BRUTE_BUILD_EXAMPLES)
      main.cpp
      ui/
  benchmarks/
    RasterBench.cpp                # Moved from src/bench/ (BRUTE_BUILD_BENCHMARKS)
  third_party/                     # stb, nanosvg, lua 5.4, sol2
  docs/
```

### Installed SDK Layout (`cmake --install build --prefix dist/`)

```text
dist/
  include/
    Brute/...                      # Clean public C++ headers ONLY (no sol/, no lua.h!)
  lib/
    Brute.lib                      # Static archive (or import lib if SHARED)
    cmake/Brute/
      BruteConfig.cmake
      BruteConfigVersion.cmake
      BruteTargets.cmake
      BruteTargets-release.cmake
  bin/
    Brute.dll                      # Only present when BRUTE_BUILD_SHARED=ON
```

---

## 4. CMake Architecture & Build Options

Add explicit, prefixed options in root `CMakeLists.txt`:

```cmake
project(Brute VERSION 0.1.0 LANGUAGES C CXX)

option(BRUTE_BUILD_SHARED     "Build Brute as a shared library (DLL)" OFF)
option(BRUTE_BUILD_EXAMPLES   "Build example applications"            ON)
option(BRUTE_BUILD_BENCHMARKS "Build rasterizer benchmarks"           ON)
option(BRUTE_INSTALL          "Generate install and package rules"    ON)
set(BRUTE_SIMD_MODE "AVX512" CACHE STRING "SIMD mode: AVX512, AVX2, NATIVE, or SCALAR")
```

### Target Design
- Build the internal subsystems as **internal targets** (or `OBJECT` libraries) compiled cleanly under strict `/W4 /permissive-` and C++20:
  - `BrutePlatform` (`src/platform/win32/*`, links `user32`, `gdi32`, `shell32` privately)
  - `BruteRender` (`src/render/*`, links `stb_truetype`, `stb_image`, `nanosvg` privately)
  - `BruteWidget` (`src/widget/*`)
  - `BruteLua` (`src/lua/*`, links `lua_lib` + `sol2`)
- Expose **one** primary exported target:
  - `Brute` (`STATIC` or `SHARED` based on `BRUTE_BUILD_SHARED`)
  - Alias: `Brute::Brute`
  - `target_include_directories(Brute PUBLIC $<BUILD_INTERFACE:...> $<INSTALL_INTERFACE:include>)`
  - `target_compile_features(Brute PUBLIC cxx_std_20)`
  - `target_compile_definitions(Brute PUBLIC BRUTE_STATIC_DEFINE)` when static (so `Export.hpp` knows not to emit `dllimport`)
  - `sol2` and `lua` remain **100% private** inside `BruteLua` — never installed, never exposed on `Brute`'s public include path.
- **Note on `lua_lib` when building `STATIC`:** CMake doesn't automatically merge one static library into another static archive's `.lib`. To avoid leaking `lua_lib.lib` separately:
  - **Preferred:** Compile Lua C sources directly into a `BruteLuaC` `OBJECT` library (with `/w`) and include `$<TARGET_OBJECTS:BruteLuaC>` inside the `Brute` archive — result is literally **one single `Brute.lib`**!
  - Win32 system libs (`user32`, `gdi32`, `shell32`) propagate cleanly via `target_link_libraries(Brute PRIVATE ...)` in CMake export metadata (`LINK_ONLY` for static consumers).

### Note on `BRUTE_SIMD_MODE`
- `AVX512` (default on this machine): `/arch:AVX512` (MSVC) / `-mavx512bw -mavx512f` (GCC/Clang)
- `AVX2`: `/arch:AVX2` / `-mavx2`
- `NATIVE`: `-march=native` (non-MSVC)
- `SCALAR`: fallback (note: if shipping portable binaries to unknown CPUs, `SimdRasterizer.cpp` should gate AVX-512 intrinsics behind `#if defined(__AVX512BW__)` and delegate to `SoftwareRasterizer` otherwise)

---

## 5. `Brute::Application` (Optional High-Level Host Wrapper)

Right now every consumer app has to duplicate ~180 lines from `src/main.cpp`:
- Window creation + `CPUBackend` + `GlyphCache` default font loading
- `EventCallback` wiring (resize reflow, hover, pointer capture, drag, wheel bubbling, popup outside-click dismissal, focus/`Tab`/`Escape`, `KeyDown`, `TextInput`, `TrayActivate`/`TrayMenuItem`)
- Recursive `onTick(deltaSeconds)` + delayed hover tooltip overlay
- Dirty-rect partial repaint loop + high-res ~60 FPS frame pacing
- `FileWatcher` hot reload + safe teardown order

Extracting `Brute::Application` (`include/Brute/Application.hpp`, `src/Application.cpp`) makes an external consumer app **~20 lines of C++**:

```cpp
#include <Brute/Brute.hpp>

int main() {
    Brute::ApplicationConfig config;
    config.window.title = "My App";
    config.window.width = 960;
    config.window.height = 680;
    config.uiScriptPath = "ui/main.lua";
    config.enableHotReload = true;

    Brute::Application app(config);
    app.registerFunction("getVersion", []() -> Brute::ScriptValue {
        return "1.0.0";
    });
    return app.run();
}
```

Power users can still ignore `Application` and drive `createPlatformWindow` + `CPUBackend` + `UiRuntime` directly.

---

## 6. How External Apps Consume Brute (All 3 Supported Modes)

1. **Prebuilt SDK (`cmake --install`)**
   ```cmake
   find_package(Brute CONFIG REQUIRED) # with -DCMAKE_PREFIX_PATH=<dist>
   add_executable(MyApp src/main.cpp)
   target_link_libraries(MyApp PRIVATE Brute::Brute)
   ```
2. **Git submodule / `add_subdirectory`**
   ```cmake
   set(BRUTE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
   set(BRUTE_BUILD_BENCHMARKS OFF CACHE BOOL "" FORCE)
   add_subdirectory(third_party/Brute)
   add_executable(MyApp src/main.cpp)
   target_link_libraries(MyApp PRIVATE Brute::Brute)
   ```
3. **`FetchContent`**
   ```cmake
   FetchContent_Declare(brute GIT_REPOSITORY ... GIT_TAG v0.1.0)
   set(BRUTE_BUILD_EXAMPLES OFF)
   set(BRUTE_BUILD_BENCHMARKS OFF)
   FetchContent_MakeAvailable(brute)
   target_link_libraries(MyApp PRIVATE Brute::Brute)
   ```

---

## 7. Execution Steps

1. **Create `include/Brute/` layout & move public headers**
   - Move public headers from `src/{platform,render,widget,lua}/*.hpp` to `include/Brute/{platform,render,widget,lua}/*.hpp`.
   - Keep `src/platform/win32/Win32Window.{hpp,cpp}` private in `src/`.
   - Update all internal `#include` paths to `<Brute/...>` (or `"Brute/..."`).
   - Add `include/Brute/Export.hpp`, `include/Brute/Brute.hpp` (umbrella header), and `cmake/BruteConfig.cmake.in` + generated `Brute/Version.hpp`.
2. **Extract `Brute::Application` (`include/Brute/Application.hpp`, `src/Application.cpp`)**
   - Move the reusable event/focus/popup/tooltip/hot-reload/render loop out of `src/main.cpp`.
   - Slim `examples/sandbox/main.cpp` down to a tiny consumer example using `Brute::Application` + custom `app.*` functions.
3. **Add `BRUTE_API` annotations (only if `BRUTE_BUILD_SHARED=ON` is requested)**
   - Add `BRUTE_API` to public classes and factory/free functions so DLL builds export cleanly.
   - Add `/wd4251` note or pImpl guidance for STL-member DLL warnings on MSVC.
4. **Restructure `CMakeLists.txt` into single `Brute::Brute` target + install/export rules**
   - Use `OBJECT` libraries so `Brute.lib` is a single self-contained archive (Lua C included).
   - Add `BRUTE_BUILD_SHARED`, `BRUTE_BUILD_EXAMPLES`, `BRUTE_BUILD_BENCHMARKS`, `BRUTE_INSTALL`, and `BRUTE_SIMD_MODE` options.
   - Add `install(TARGETS ...)`, `install(DIRECTORY include/ ...)`, and `CMakePackageConfigHelpers` (`write_basic_package_version_file`, `configure_package_config_file`). Do **not** install `sol2` or Lua headers.
   - Add `target_compile_definitions(Brute ...)` and proper `MSVC` `/Z7` / `/W4` settings.
5. **Move `src/main.cpp` + `ui/` → `examples/sandbox/`, `src/bench/` → `benchmarks/`**
   - Ensure building with `-DBRUTE_BUILD_EXAMPLES=OFF -DBRUTE_BUILD_BENCHMARKS=OFF` produces *only* the framework library.
6. **Verify as a true external consumer**
   - Build & install static SDK into a fresh directory (`dist-static/`).
   - Create a completely separate scratch project (`external_consumer/`) with only a 20-line `main.cpp` + `CMakeLists.txt` calling `find_package(Brute CONFIG REQUIRED)` and `target_link_libraries(external_app PRIVATE Brute::Brute)`.
   - Build and run `external_app.exe` in Release mode (and Debug mode) to prove zero hidden include paths or missing `.lib`s.
   - If `BRUTE_BUILD_SHARED=ON` is enabled, also test installing `dist-shared/` and running with `Brute.dll`.
7. **Update docs**
   - Update `README.md`, `docs/scripting/cpp-embedding.md` (`find_package`, `add_subdirectory`, `Brute::Application`), and `docs/contributing/README.md` (new `include/Brute/` + `examples/` layout).

---

## 8. Open Decisions Before Implementing

1. **Static only, or Static + DLL (`BRUTE_BUILD_SHARED`)?**
   - Static (`Brute.lib`) is simplest and safest with C++ STL + `sol::state&`. Adding `BRUTE_API` for optional DLL support is straightforward if you want both right away.
2. **Include `Brute::Application` high-level loop wrapper?**
   - Recommended: keeps consumer apps ~20 lines while still exposing the low-level classes.
3. **Header path convention:**
   - Recommended: `#include <Brute/Brute.hpp>` and `#include <Brute/widget/Button.hpp>` (clean namespaced includes that never collide with consumer headers like `Widget.hpp` or `Types.hpp`).
4. **Move `src/main.cpp` + `ui/` into `examples/sandbox/`?**
   - Recommended so consumers clearly see what belongs to the library vs. the example app.
5. **Keep `BRUTE_SIMD_MODE` default as `AVX512` (with `SCALAR` fallback option)?**
   - Recommended for your target machine while staying clean for portability.
