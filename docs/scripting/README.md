# Brute UI-Consumer Documentation

Brute serves two distinct audiences. Jump straight to the guide that matches your role:

- **Writing UI in Lua (no C++ required)?** Go to [Lua UI Scripting Guide](lua-ui.md).
- **Embedding Brute in a C++ application?** Go to [C++ Embedding Guide](cpp-embedding.md).

## Overview

- **Single SDK Target (`Brute::Brute`)**: Link against a single static library (`Brute.lib`, default) or optional DLL (`Brute.dll`) using `find_package(Brute CONFIG REQUIRED)`, `add_subdirectory()`, or `FetchContent`. Only `#include <Brute/...>` headers are exposed — Lua 5.4 and `sol2` stay completely private inside Brute.
- **Platform**: Win32 windowing (framed or `noFrame` frameless with drag/resize edges, `setTitle`, `setMinSize`, `showWindow`/`hideWindow`/`minimizeWindow`/`toggleMaximizeWindow`, system tray icon and popup menu, Per-Monitor DPI Awareness V2, high-resolution frame pacing) and input events (mouse, wheel, double-click, right-click, middle-click, drag, cursor shapes, keyboard `KeyDown`/`KeyUp`, UTF-8 `TextInput`).
- **Rendering**: `IRenderBackend` / `CPUBackend` with nested clip-rect stack, configurable SIMD (`AVX512`, `AVX2`, `NATIVE`, `SCALAR`), multi-weight `stb_truetype` glyph cache, styled UTF-8 `TextRenderer`, and `stb_image` + `nanosvg` image cache.
- **Widgets**: **`Window`**, **`Panel`**, **`ScrollContainer`**, **`VerticalBox`**, **`HorizontalBox`**, **`Text`**, **`Button`**, **`Image`**, **`List`**, **`TextInput`**, **`TextArea`**, **`ToggleSwitch`**, **`Slider`**, **`ResizeHandle`**, **`Popup`**, **`ProgressBar`**, and **`TimelineCanvas`** — with two-tier dirty tracking, layout constraints, stretch, visibility, absolute positioning, `zIndex` layering, tooltips, focus/keyboard/tick hooks, animations, and timers.
- **Scripting & Hot Reload**: `camelCase` `ui.*` APIs, host-registered `app.*` functions/values via `Brute::ScriptValue` / `Brute::ScriptArgs`, protected error handling, and file-watching hot reload (`FileWatcher`) with rollback to the last valid UI tree.
