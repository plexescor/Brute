# Brute

A CPU-only, retained-mode C++20 UI framework with embedded Lua scripting.

## Features

- **Single linkable target (`Brute::Brute`)**: Builds as a self-contained static library (`Brute.lib`, default) or optional shared library (`Brute.dll` via `-DBRUTE_BUILD_SHARED=ON`), with CMake `find_package(Brute CONFIG REQUIRED)`, `add_subdirectory()`, and `FetchContent` support.
- **Zero scripting-dependency leak**: Lua 5.4 and `sol2` stay completely private inside Brute. Host C++ applications exchange data via `Brute::ScriptValue`, `Brute::ScriptArgs`, and `Brute::ScriptFunction`.
- **High-level runner (`Brute::Application`)**: Handles window creation, font loading, input/focus/popup/tooltip dispatch, hot reload, animations, timers, and deterministic teardown — or drive `IPlatformWindow`, `CPUBackend`, and `UiRuntime` directly.
- **Platform layer** (`src/platform/`): Isolates OS windowing (framed or frameless, dynamic title, minimum size, system tray icon and popup menu, Per-Monitor DPI Awareness V2) behind `IPlatformWindow`. Windows (Win32 + DIB section) is supported; Linux (Wayland) can be added behind the same interface.
- **CPU rendering backend** (`src/render/`): `IRenderBackend` + `CPUBackend` with nested clip-rect stack, AVX-512BW/AVX2/scalar rasterizer options (`BRUTE_SIMD_MODE`), multi-weight `stb_truetype` glyph cache, styled UTF-8 `TextRenderer`, and `ImageCache` (`stb_image` + `nanosvg`).
- **Retained-mode widgets**: `Window`, `Panel`, `ScrollContainer`, `VerticalBox`, `HorizontalBox`, `Text`, `Button`, `Image`, `List`, `TextInput`, `TextArea`, `ToggleSwitch`, `Slider`, `ResizeHandle`, `Popup`, `ProgressBar`, and `TimelineCanvas` — with two-tier dirty tracking, `PositionMode::Absolute`, `zIndex` layering, tooltips, animations, and timers.
- **Single-threaded**: Event pump, layout, callbacks, animations, timers, and rendering all run on the main thread.
- **Naming conventions**: `PascalCase` for namespaces, classes, structs, and Lua widget `type` names; `camelCase` for variables, functions, and Lua API properties/methods.

## Build & Install the SDK (Windows)

```powershell
# Static library SDK (default)
cmake -S . -B build-static -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-static
cmake --install build-static --prefix dist

# Optional shared library (DLL) SDK
cmake -S . -B build-shared -G Ninja -DCMAKE_BUILD_TYPE=Release -DBRUTE_BUILD_SHARED=ON
cmake --build build-shared
cmake --install build-shared --prefix dist-shared
```

Build options:

| Option | Default | Description |
| --- | --- | --- |
| `BRUTE_BUILD_SHARED` | `OFF` | Build `Brute.dll` + import lib instead of static `Brute.lib`. |
| `BRUTE_BUILD_EXAMPLES` | `ON` | Build `examples/sandbox` (`brute_sandbox.exe`). |
| `BRUTE_BUILD_BENCHMARKS` | `ON` | Build `benchmarks/RasterBench.cpp` (`brute_bench.exe`). |
| `BRUTE_INSTALL` | `ON` | Generate CMake install and package export rules. |
| `BRUTE_SIMD_MODE` | `AVX512` | `AVX512`, `AVX2`, `NATIVE`, or `SCALAR`. |

## Documentation

- **UI-consumer docs**: [docs/scripting/README.md](docs/scripting/README.md) — embedding Brute from C++ and authoring UI scripts in Lua.
- **Contributor docs**: [docs/contributing/README.md](docs/contributing/README.md) — engine internals, module boundaries, and design decisions.
