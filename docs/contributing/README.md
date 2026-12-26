# Brute Contributor Documentation

Welcome to the contributor docs for **Brute**, a CPU-only, retained-mode UI framework written in C++20. This track covers engine internals, module boundaries, and design decisions for developers maintaining or extending Brute itself.

If you want to embed Brute in an application or author `.lua` UI files, see the [UI-Consumer Documentation](../scripting/README.md) instead.

## Architecture Overview

Brute builds as a single library target (`Brute` / `Brute::Brute`, `STATIC` by default or `SHARED` with `-DBRUTE_BUILD_SHARED=ON`) organized into four strict single-threaded layers:

1. **Platform Layer** (`include/Brute/platform/`, `src/platform/`)  
   Isolates OS window creation (framed or frameless), dynamic title, minimum size, system tray icon/menu, event pumping, input events, cursor shapes, and presenting a CPU-side `BGRA8888` pixel buffer to the screen. Implemented for Windows via Win32 and a top-down GDI DIB section; Linux (Wayland) can be added later behind the same `IPlatformWindow` interface.
2. **Rendering Layer** (`include/Brute/render/`, `src/render/`)  
   Abstracted behind `IRenderBackend` (`fillRect`, `fillRoundedRect`, `fillLinearGradient`, `blitGlyph`, `blend`, `present`, clip-rect stack) with `CPUBackend` delegating to SIMD hot paths (`SimdRasterizer`, controlled by `BRUTE_SIMD_MODE`), multi-weight `GlyphCache` (`stb_truetype`), `ImageCache` (`stb_image` + `nanosvg`), backend-agnostic `TextRenderer`, and scalar `SoftwareRasterizer` retained as the reference benchmark baseline.
3. **Widget & Layout Layer** (`include/Brute/widget/`, `src/widget/`)  
   Base `Widget` (with `PositionMode::Absolute`, `zIndex`, `tooltip`, focus/keyboard/tick hooks, `getPaintDirtyBounds`), `WindowWidget`, `Panel`, `ScrollContainer`, `VerticalBox`, `HorizontalBox`, `TextWidget`, `Button`, `ImageWidget`, `ListWidget`, `TextInput`, `TextArea`, `ToggleSwitch`, `Slider`, `ResizeHandle`, `Popup`, `ProgressBar`, and `TimelineCanvas`, with vertical/horizontal stacking, main-axis alignment, layout constraints, stretch, visibility, mouse/wheel/drag/keyboard hit-testing, resize-triggered reflow, two-tier dirty tracking, `AnimationManager`, and `TimerManager`.
4. **Lua Scripting & Host Abstraction Layer** (`include/Brute/lua/`, `src/lua/`)  
   `sol2` + Lua 5.4 stay completely private inside `src/lua/UiRuntime.cpp`. Public headers expose only `ScriptValue`, `ScriptArgs`, `ScriptFunction`, `UiRuntime`, and `FileWatcher`. `Brute::Application` (`include/Brute/Application.hpp`, `src/Application.cpp`) wraps all four layers into a reusable host runner.

## Repository Layout

```text
CMakeLists.txt                   # Library-first build + install/export rules
cmake/
  BruteConfig.cmake.in           # find_package(Brute) config template
  Version.hpp.in                 # Generated Brute/Version.hpp template
include/Brute/                   # Public SDK headers (zero OS / Lua / sol2 / stb leaks)
  Brute.hpp                      # Convenience umbrella header
  Export.hpp                     # BRUTE_API export/import macro
  Application.hpp                # High-level host runner
  platform/
  render/
  widget/
  lua/
src/
  Application.cpp
  platform/win32/                # Private Win32 implementation (never installed)
  render/                        # Backend, rasterizers, glyph & image caches
  widget/                        # Native widgets & animation/timer managers
  lua/                           # Private sol2/Lua runtime & FileWatcher
examples/
  sandbox/                       # Example host app + Lua test scripts
benchmarks/
  RasterBench.cpp                # Scalar vs. SIMD correctness + benchmark
third_party/                     # Private bundled deps (FetchContent fallbacks)
docs/
  contributing/                  # Engine architecture & internals (this track)
  scripting/                     # App embedding & Lua UI docs
```

## Deep Dives

- [Platform Layer](platform-layer.md) — `PixelBuffer` memory layout, `IPlatformWindow`, Win32 message loop, frameless windows, tray menu, and DIB presentation.
- [Software Rasterizer](software-rasterizer.md) — clipping, `BGRA8888` straight-alpha source-over blending, and scalar reference baseline.
- [Text Rendering & Glyph Cache](text-rendering.md) — `stb_truetype` integration, multi-weight caching, UTF-8 decoding, and styled text layout.
- [Render Backend](render-backend.md) — `IRenderBackend`, `CPUBackend`, clip-rect stack, and backend-agnostic `TextRenderer`.
- [Widgets & Layout](widgets-and-layout.md) — widget ownership, `measure`/`layout`, absolute positioning, `zIndex`, focus/keyboard dispatch, and resize reflow.
- [Dirty Tracking & Partial Repaints](dirty-tracking.md) — layout-dirty vs. paint-dirty tiers, `applyBounds`, and clipped repainting.
- [Lua↔C++ Ownership & Error Handling](lua-ownership.md) — widget/callback lifetimes, 6-step teardown order, transactional reloads, and protected calls.
- [Hot Reload](hot-reload.md) — single-threaded polling `FileWatcher`, atomic-save safety, and fallback to the last valid UI tree.
- [Animations, Easing & Timers](animations.md) — time-based interpolation, easing curves, `getVisualBounds()`, `TimerManager`, and paint-only updates.
- [AVX-512 SIMD & Benchmarks](simd-and-benchmarks.md) — `SimdRasterizer`, bit-exact integer math, benchmark results, and high-res frame pacing.
- [Image Rendering & Dependencies](image-rendering.md) — `ImageCache`, runtime SVG rasterization (`nanosvg`), PNG decoding (`stb_image`), and dependency rationale.
