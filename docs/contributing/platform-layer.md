# Platform Layer

The platform layer lives in `src/platform/` and isolates all OS-specific code from the rest of Brute. Its responsibilities are:

1. Create and manage a native OS window.
2. Pump pending OS events once per frame.
3. Accept a CPU-side `BGRA8888` `PixelBuffer` and present it to the window's client area.

## `PixelBuffer` (`src/platform/PixelBuffer.hpp`)

`PixelBuffer` holds a tightly packed array of `std::uint32_t` pixels in **`BGRA8888`** format with a **top-left origin** (`y = 0` is the top row).

On little-endian x86-64 machines, `packBgra(r, g, b, a)` stores each pixel as:

| Byte offset | Channel | Bit shift in `uint32_t` |
| --- | --- | --- |
| `0` | Blue (`B`) | `0` |
| `1` | Green (`G`) | `8` |
| `2` | Red (`R`) | `16` |
| `3` | Alpha (`A`) | `24` |

### Why keep a separate CPU `PixelBuffer` instead of writing straight into the DIB pointer?

Keeping `PixelBuffer` owned by the renderer/application rather than exposing `dibPixels_` directly achieves two goals:

1. **Portability**: A future Linux (Wayland) backend can accept the exact same `PixelBuffer` and copy it into a `wl_shm` shared-memory pool without changing any rendering or widget code.
2. **Clear lifetime boundary**: The platform layer can freely recreate its backing DIB section on window resize without invalidating pointers held by upper layers.

## `IPlatformWindow` (`src/platform/PlatformWindow.hpp`)

Higher layers talk exclusively to `Brute::IPlatformWindow` and construct it through the factory function `Brute::createPlatformWindow(const WindowConfig&)`.

- `pollEvents()` drains all queued OS messages without blocking.
- `shouldClose()` reports whether the user or OS requested shutdown.
- `getWidth()` / `getHeight()` report the current client-area dimensions in pixels.
- `presentBuffer(const PixelBuffer&)` copies and displays the frame.

CMake selects the platform implementation at configure time (`if(WIN32)` compiles `src/platform/win32/`). Adding Linux (Wayland) later only requires adding `src/platform/wayland/` and selecting it in `CMakeLists.txt`.

## `Win32Window` (`src/platform/win32/Win32Window.{hpp,cpp}`)

### Instance Routing Without Globals

`Win32Window` passes `this` through `CreateWindowExW`'s `lpParam`. On `WM_NCCREATE`, the static `windowProc` stores that pointer in `GWLP_USERDATA` and dispatches subsequent messages to `handleMessage`. No global window pointer is needed.

### Top-Down 32-bit DIB Section

Windows DIB sections are bottom-up by default when `biHeight` is positive. `Win32Window::createOrResizeDibSection` sets:

```cpp
bitmapInfo.bmiHeader.biHeight = -height;
bitmapInfo.bmiHeader.biBitCount = 32;
bitmapInfo.bmiHeader.biCompression = BI_RGB;
```

The negative height creates a **top-down** DIB section matching `PixelBuffer`'s row order so `presentBuffer` can perform a straight `std::memcpy` per frame followed by `BitBlt(..., SRCCOPY)`.

### Exception Safety Across the Win32 Boundary

`WM_SIZE` only records the updated `clientWidth_` and `clientHeight_`. It does **not** allocate or recreate the DIB section inside `windowProc`. Instead, `presentBuffer` detects size mismatches and recreates the DIB section on the normal C++ call stack so any allocation error propagates safely as a C++ exception rather than crossing an OS callback boundary.

### Input Events, Pointer Capture & Cursor Shapes

`IPlatformWindow` emits OS-agnostic `PlatformEvent` records queued in `Win32Window::handleMessage` and flushed inside `pollEvents()` outside `windowProc`:

- `Resize` (`WM_SIZE`)
- `MouseMove` (`WM_MOUSEMOVE`)
- `MouseDown` / `MouseUp` (`WM_LBUTTONDOWN`/`UP`, `WM_RBUTTONDOWN`/`UP`, `WM_MBUTTONDOWN`/`UP`) with ref-counted `captureCount_` (`SetCapture`/`ReleaseCapture`, reset on `WM_CAPTURECHANGED`)
- `DoubleClick` (`WM_LBUTTONDBLCLK`, enabled via `CS_DBLCLKS`)
- `MouseWheel` (`WM_MOUSEWHEEL`, converted via `ScreenToClient` and normalized to `1.0f` per `WHEEL_DELTA`)
- `KeyDown` / `KeyUp` (`WM_KEYDOWN`/`WM_KEYUP`, mapping navigation/editing keys to `Brute::KeyCode`)
- `TextInput` (`WM_CHAR`, decoding UTF-16 including surrogate pairs via `pendingHighSurrogate_` into UTF-8 `event.text`; control chars `< 0x20` and `0x7F` are filtered out)

`IPlatformWindow::setCursor(CursorShape)` maps `Default` (`IDC_ARROW`), `Pointer` (`IDC_HAND`), `RowResize` (`IDC_SIZENS`), and `TextBeam` (`IDC_IBEAM`), persisted across `WM_SETCURSOR` messages inside `HTCLIENT`.

### Frameless Window, Dynamic Title, Min Size & System Tray Menu

All desktop window chrome stays strictly behind `IPlatformWindow` so Linux (Wayland) can implement the same contract without touching higher layers:

- **`WindowConfig::noFrame`**: creates a borderless window (`WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU`) with `WM_NCCALCSIZE` returning `0`. `WM_NCHITTEST` provides 8-edge resize borders (`resizeBorderWidth`, disabled while zoomed) and an optional draggable caption band (`titleBarHeight` / `setTitleBarHeight()`).
- **`setTitle(title)`**: updates the native title bar text via `SetWindowTextW`.
- **`setMinSize(minWidth, minHeight)`**: enforces minimum client track dimensions via `WM_GETMINMAXINFO` (adjusting for outer frame only when `noFrame == false`).
- **Window state helpers**: `showWindow()`, `hideWindow()`, `minimizeWindow()`, `toggleMaximizeWindow()`.
- **System tray icon & popup menu (`setTrayMenu` / `removeTrayIcon`)**: manages a Win32 notification icon (`Shell_NotifyIconW`, linking `shell32`) using custom message `WM_APP + 42`. Right-click opens an `HMENU` with `TrackPopupMenu(..., TPM_RETURNCMD)` and queues `EventType::TrayMenuItem` (with `menuItemId`) outside `windowProc`; left-click/double-click queues `EventType::TrayActivate`. `~Win32Window()` removes the tray icon automatically so no ghost icon lingers.

### Per-Monitor DPI Awareness V2

`Win32Window` calls `SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)` (via runtime lookup on `user32.dll`, falling back to `SetProcessDPIAware()`) before creating the window. Without this, Windows DWM bilinearly stretches the 96-DPI DIB section on scaled displays (e.g. 125% / 150%), making text and edges blurry. With Per-Monitor DPI Awareness V2 enabled, `clientWidth_`, `clientHeight_`, and the DIB section map 1:1 to physical pixels, and `IPlatformWindow::getDpiScale()` exposes the current monitor scale factor.

### Shutdown & Flicker Prevention

- `WM_ERASEBKGND` returns `1` because `BitBlt` overwrites the entire client area every frame.
- `WM_CLOSE` sets `shouldClose_ = true` without destroying the window inside the callback; `~Win32Window()` releases the DIB section, DCs, and `HWND` in reverse creation order once the main loop exits.
