# Brute Implementation Plan — Gap Analysis Against HPR (`src/ui/*.slint`)

> **Scope note:** Analysis only. No widgets or features from this plan have been implemented yet.  
> **Source analyzed:** 29 `.slint` files in `C:\Users\Plexescor\Projects\HPR\src\ui\`.  
> **Naming note:** Following Brute's locked conventions, all code and Lua APIs use `PascalCase` for namespaces/types, `camelCase` for functions/variables/properties, and **no acronyms** (`VerticalBox` instead of `VBox`, `HorizontalBox` instead of `HBox`).

---

## 1. Current State of Brute's Core Framework (Steps 1–10 Complete)

All 10 core steps are complete, built in both Debug (`build/`) and Release (`build-release/`) with **0 warnings / 0 errors** under MSVC `/W4 /permissive-`:

| Step | Scope | Key Modules | Status |
| --- | --- | --- | --- |
| 1 | Win32 window + message pump + top-down `BGRA8888` DIB section blit (plus Per-Monitor DPI Awareness V2 & high-res ~60 FPS `waitForNextFrame`) | `src/platform/PixelBuffer.hpp`, `PlatformWindow.hpp`, `win32/Win32Window.{hpp,cpp}` | Done |
| 2 | Scalar `fillRect` + straight-alpha source-over `blendPixel` | `src/render/SoftwareRasterizer.{hpp,cpp}` | Done |
| 3 | `stb_truetype` on-demand glyph rasterizer, UTF-8 decoder & cache | `src/render/GlyphCache.{hpp,cpp}` | Done |
| 4 | `IRenderBackend` interface + `CPUBackend` + backend-agnostic `TextRenderer` (`measureText`, `drawText`) | `src/render/Types.hpp`, `IRenderBackend.hpp`, `CPUBackend.{hpp,cpp}`, `TextRenderer.{hpp,cpp}` | Done |
| 5 | Base `Widget` + `WindowWidget`, `VerticalBox`, `TextWidget`, `Button`, vertical layout, hit-testing, click callbacks & resize reflow | `src/widget/Widget.{hpp,cpp}`, `WindowWidget.{hpp,cpp}`, `VerticalBox.{hpp,cpp}`, `TextWidget.{hpp,cpp}`, `Button.{hpp,cpp}` | Done |
| 6 | Two-tier dirty tracking (`layoutDirty` vs. `paintDirty`), `IRenderBackend` clip rects, `paintClipped`, idle early-out | `Widget.{hpp,cpp}`, `IRenderBackend.hpp`, `CPUBackend.cpp` | Done |
| 7 | `sol2` v3.3.0 + Lua 5.4.7 integration, `camelCase` `ui.*` API, extensible `app.*` registrar, documented 5/6-step ownership/teardown model, protected error handling | `src/lua/UiRuntime.{hpp,cpp}`, `ui/main.lua`, `docs/contributing/lua-ownership.md` | Done |
| 8 | Single-threaded polling `FileWatcher` hot reload with fallback to last-good UI tree | `src/lua/FileWatcher.{hpp,cpp}` | Done |
| 9 | Time-based `AnimationManager` (`opacity`, `offsetX`, `offsetY`) with 6 easing curves driving paint-only updates | `src/widget/Animation.{hpp,cpp}` | Done |
| 10 | AVX-512BW SIMD hot paths (`fillRectSimd` **25.20×**, `blendBufferSimd` **15.27×**, `blitGlyphSimd` **2.95×**, opaque `fillRect` **0.98×** bandwidth-bound), bit-exact vs. scalar, Release benchmark `brute_bench` | `src/render/SimdRasterizer.{hpp,cpp}`, `src/bench/RasterBench.cpp` | Done |

**Additional locked constraints preserved:** single-threaded, CPU-only, `BGRA8888`, no blur (explicitly out of scope), dual documentation tracks (`docs/contributing/` and `docs/scripting/`).

---

## 2. HPR UI Inventory

Across HPR's 29 `.slint` files (`app-window.slint`, `dashboard-view.slint`, `settings-view.slint`, `timeline-view.slint`, `insights-view.slint`, `goals-view.slint`, `history-range-view.slint`, `project-view.slint`, `tab-view.slint`, `data-view.slint`, `themes-view.slint`, `about-view.slint`, `donation-view.slint`, `extension-view.slint`, `feedback-view.slint`, `misc-image-view.slint`, plus shared components):

- **Slint elements by frequency:** `Text` (261), `VerticalLayout` (130), `HorizontalLayout` (111), `Rectangle` (88), `TouchArea` (58), `Card` (38), `ToggleSetting` (31), `Divider` (29), `ThemeOptionButton` (17), `SectionHeader` (15), `Flickable` (14), `DashboardKpi` (8), `LineEdit` (6 imports/usages, 9 hits), `AdjustBtn` (6), `PresetButton`/`PresetBtn` (11), `ViewModeButton`/`ViewToggleButton` (8), `Image` (4 elements, 136 refs incl. icons), `DatePickerPopup` (4), `DateIconButton` (3), `VerticalResizeHandle` (3), `InsightLine` (3), `Menu`/`MenuItem` (1 menu, 2 items), `DashboardButton` (2), `SidebarButton` (2), `Slider` (2), `FocusScope` (2), `ConfirmButton` (2), `PopupWindow` (1), `Timer` (1 element, 5 refs), `LiveDot` (1), `Switch` (1 direct + 31 `ToggleSetting`, 46 hits), `TextEdit` (1).
- **Image formats:** **74 `.svg`**, **3 `.png`**.
- **Key styling properties:** `spacing` (329), `alignment` (359: `center` 259, `start` 45, `space-between` 38, `end` 13, `right` 2, `space-around` 2), `font-weight` (221: weights `400`, `500`, `600`, `700`, `800`), `background` (207), `padding` (144), `vertical-alignment` (142), `border-color` (141), `letter-spacing` (114), `border-radius` (99), `horizontal-alignment` (76), `vertical-stretch` (70), `border-width` (64), `horizontal-stretch` (28), `wrap` (24), `@linear-gradient` (24), `preferred-width`/`preferred-height` (38), `overflow` (15), `clip` (14), `opacity` (10), `visible` (5), `max-width` (4), `min-height` (3).
- **Key interaction patterns:** `clicked` (172), `has-hover` (132), `pressed` (106), `mouse-cursor` (44: `pointer`, `row-resize`), `changed` (36), `moved` (7), `edited` (7), `double-clicked` (6), `accepted` (4), `key-pressed` (1).
- **Animations:** `animate` (124 sites) covering `background`/color, `width`, `opacity`, and subtle pulse/confetti animations.
- **Window features:** `title`, `no-frame` (custom frameless title bar option), preferred size `800×700`, system tray/window `Menu` (`Show HPR`, `Quit HPR`).

---

## 3. Mapping HPR to Brute's v1 Widget Set

Brute's locked v1 widget set is: `Window`, `VerticalBox` (`VBox`), `HorizontalBox` (`HBox`), `Text`, `Button`, `Image`, `List`.

| v1 Widget | Brute Status | What in HPR Maps Cleanly | Caveats / Gaps Needed for Full Parity |
| --- | --- | --- | --- |
| `Window` | **Done** (`WindowWidget`) | `MainWindow` root container, background fill, padding, resize reflow | Needs optional `noFrame` (frameless window), dynamic `title`, `minWidth`/`minHeight`, and optional `uiScale` propagation |
| `VerticalBox` | **Done** (`VerticalBox`) | 130 `VerticalLayout` usages (view stacks, cards, sidebar, forms) | Needs `alignment` (`start`/`center`/`end`/`spaceBetween`/`spaceAround`), per-side padding, and child `stretch` / explicit size constraints |
| `HorizontalBox` | **Not started** (in v1 set) | 111 `HorizontalLayout` usages (headers, KPI rows, app rows, button bars, split layouts) | Same alignment/padding/stretch features as `VerticalBox` |
| `Text` | **Done** (`TextWidget`) | 261 `Text` usages (titles, labels, KPI numbers, row names, timestamps, descriptions) | Needs `fontWeight` (400–800), `letterSpacing`, `wrap`, `overflow: "ellipsis"`, `horizontalAlignment`/`verticalAlignment`, `maxWidth` |
| `Button` | **Done** (`Button`) | `DashboardButton`, `BackButton`, `PresetButton`, `AdjustButton`, `ViewModeButton`, `ViewToggleButton`, `ConfirmButton`, `ThemeOptionButton`, `SidebarButton` (text+bg portion) | Needs rounded corners, borders, linear gradients, optional icon child/property, `cursor: "pointer"`, disabled/active/selected toggle state, and tooltip support |
| `Image` | **Not started** (in v1 set) | 3 `.png` assets (logos/photos, `image-fit: cover`/`contain`) + 74 `.svg` icons | Brute currently has **no image decoder** (no PNG loader, no SVG rasterizer) and needs scaling/aspect-fit (`contain`/`cover`) |
| `List` | **Not started** (in v1 set) | `AppRow` lists, `SwitchRow` lists, `TimeLog` / `TimeLog_Tab` / `TimeLog_Project` views, donor/previous-goal lists, extension lists | Brute's v1 `List` covers scrollable item area + per-item `onSelect` + dynamic updates; HPR rows also embed **progress bars**, dual aligned text labels, hover accent bars, and even/odd striping (custom row content or rich `ListItem` fields) |

---

## 4. Everything HPR Needs With No Brute Equivalent Today

### A. Missing Widgets & Composite Controls
1. **Generic `Panel` / `Rectangle` (container primitive)** — 88 direct `Rectangle` + 38 `Card` + 29 `Divider` usages in HPR. Supports solid or linear-gradient fill, rounded corners, borders, clipping (`clip: true`), explicit `width`/`height`, and arbitrary child widgets (including `DashboardKpi`, `AppRow` progress bars, `SwitchRow`, `LiveDot`, tooltips).
2. **`TextInput` (single-line) & `TextArea` (multi-line)** — HPR uses `LineEdit` (goals, history search/date filters, feedback subject) and `TextEdit` (feedback body). Needs keyboard focus, caret rendering, blinking cursor timer, text selection/backspace/delete, placeholder text, `onEdited` / `onAccepted` callbacks.
3. **`ToggleSwitch`** — HPR uses 31 `ToggleSetting` / `SwitchRow` controls in `settings-view.slint` and elsewhere. Animated thumb slide + track color change, `onChanged(bool)`.
4. **`Slider`** — HPR uses `Slider` in `settings-view.slint` (e.g., UI scale / thresholds). Draggable thumb, track + filled portion, `min`/`max`/`step`, `onChanged(number)`.
5. **`ScrollContainer` (generic scrollable region)** — 14 `Flickable` usages in HPR (full-page scrolling in settings, insights, about, themes, donation views — not just `List`!). Mouse wheel + optional scrollbar thumb, clipping to viewport bounds.
6. **`ResizeHandle` (vertical drag splitter)** — 3 `VerticalResizeHandle` usages (`data-view`, `project-view`, `tab-view`). Drag delta callback (`onDragMoved`), `onDragFinished`, `onDoubleClicked`, `rowResize` cursor.
7. **`Popup` / `Overlay` + `Tooltip` + Z-Layering** — `PopupWindow` (`themes-view.slint` color picker), floating tooltips (`SidebarButton` with `z: 100` and hover delay), modal dialogs/confirm overlays, and `christmas-overlay.slint`. Requires absolute positioning (`x`, `y`), `zIndex` ordering for paint & hit-test, and dismiss-on-outside-click.
8. **`DatePicker`** — 4 `DatePickerPopup` usages (`app-window.slint`, `history-range-view.slint`). Built on top of `Popup` + `HorizontalBox`/`VerticalBox` + `Button` (calendar grid) once those exist.
9. **`TimelineCanvas` (custom bar/block drawing)** — `timeline-view.slint` renders positioned `TimelineBlock`s and `TimelineMarker`s with zoom factor, hover details, and horizontal sizing (`x`, `width`, `color`). Also covers `AppRow` progress bars and `InsightsView` charts cleanly once `Panel` supports absolute/ratio widths or a simple canvas/draw-rect hook.
10. **Native Window / Tray Menu (`Menu` / `MenuItem`)** — `app-window.slint` defines `Show HPR` / `Quit HPR`. Platform-layer concern (Win32 `Shell_NotifyIcon` / `TrackPopupMenu`), not a CPU-rendered widget.

### B. Missing Rendering Primitives
1. **Rounded Rectangles (`borderRadius`) & Borders (`borderWidth`, `borderColor`)** — 99 `border-radius`, 64 `border-width`, 141 `border-color` usages. Anti-aliased SDF rounded rect + stroke in `IRenderBackend` / `CPUBackend` (with AVX-512 fast path if hot).
2. **Linear Gradients (`linearGradient`)** — 24 `@linear-gradient` usages (every `Card`, primary buttons, progress bars, section dividers).
3. **Image Decoding (`.png`) & Vector Icon Rasterization (`.svg`)** — **74 SVG icons** and **3 PNG images**. Need either a tiny PNG loader (`stb_image` or custom/bundled — note locked dep rule: decide whether to keep deps minimal or convert SVGs to pre-rasterized PNG/atlas!) plus `imageFit` (`contain` / `cover`).
4. **Generic Subtree Clipping (`clip`)** — 14 `clip: true` usages (required for `ScrollContainer`, `List`, `AppRow`, `SwitchRow`, rounded-card clipping). Currently `IRenderBackend` supports a single clip rect; nested clipping requires a **clip-rect stack** (`pushClipRect` / `popClipRect`) intersecting parent and child clips!
5. **Typography Enhancements** — `fontWeight` (regular 400, medium 500, semibold 600, bold 700, extrabold 800 — loading matching `.ttf` variants in `GlyphCache`), `letterSpacing`, `wrap` (word wrapping), `overflow: "ellipsis"` (truncation with `"..."`), and `horizontalAlignment`/`verticalAlignment` inside text bounds.

### C. Missing Layout & Sizing Capabilities
1. **Alignment Modes** — `start`, `center`, `end`, `spaceBetween`, `spaceAround` (359 usages across HPR!).
2. **Sizing Constraints & Stretch** — `width`, `height`, `minWidth`, `maxWidth`, `minHeight`, `maxHeight`, `preferredWidth`, `preferredHeight`, `horizontalStretch`, `verticalStretch`.
3. **Per-side Padding** — `paddingLeft`, `paddingRight`, `paddingTop`, `paddingBottom` (currently uniform `padding` only).
4. **Visibility (`visible: false`)** — excludes widget from layout, paint, and hit-test (5 direct uses + conditional sections throughout HPR).
5. **Absolute Positioning & `zIndex`** — needed for tooltips, `LiveDot` badges, popups, `TimelineBlock`s, resize overlays, and modals.

### D. Missing Platform, Input & Animation Features
1. **Keyboard Events & Focus Management** — `WM_KEYDOWN`, `WM_KEYUP`, `WM_CHAR` (UTF-8 text input), `FocusScope`, Tab navigation, Escape/Enter (`accepted`), shortcuts.
2. **Mouse Wheel Scroll Events** — `WM_MOUSEWHEEL` forwarded as `EventType::MouseWheel` through `IPlatformWindow`.
3. **Double-Click Detection & Right-Click** — `WM_LBUTTONDBLCLK`, `WM_RBUTTONDOWN`/`UP` (`double-clicked` used 6× across HPR).
4. **Pointer Cursor Shapes** — `IPlatformWindow::setCursor(CursorShape)` (`Default`, `Pointer`, `RowResize`, `IBeam`), used 44× across HPR.
5. **Drag Events** — tracking pointer delta while captured (`onMouseMove` during `isPressed_`, even outside widget bounds) for `Slider` and `ResizeHandle`.
6. **Frameless Window Option & Dynamic Window Title** — `noFrame` (`WS_POPUP` + custom hit-test `WM_NCHITTEST` for dragging/resizing), `setTitle()`, `setMinSize()`.
7. **Repeating Timers & Color/Size Animations** — `AnimationManager` currently interpolates `opacity`, `offsetX`, `offsetY` once per call. HPR uses 124 `animate` declarations including **color transitions** (hover/press bg & text colors), **width animations** (progress bars), **delay**, **looping/ping-pong** (`LiveDot`), and general Lua **timers** (`donation-view.slint` confetti).
8. **Global Theme / Palette Binding in Lua** — `palette.slint` drives dark/light mode across all 29 views. In Lua, this is cleanly modeled as a reactive/reloadable theme table + helper or app-triggered reload, rather than hardcoding colors.

---

## 5. Prioritized Implementation Plan

> **Every entry below has status: `not-started`.**  
> Each phase follows Brute's established conventions:
> - **Ownership & lifetime**: `std::unique_ptr<Widget>` tree owned by `UiRuntime::LoadedUi`, non-owning `WidgetHandle` / `widgetId` references, zero raw `Widget*` in Lua or `AnimationManager`.
> - **Dirty tracking**: layout-affecting changes call `markLayoutDirty()`; visual-only changes call `markPaintDirty()` (or `markPaintDirtyRect(old)` + `markPaintDirtyRect(new)` when visual bounds change).
> - **Lua API**: `camelCase` functions/properties, `PascalCase` widget `type` names, no acronyms, protected callbacks (`sol::protected_function`) logging errors without crashing.
> - **Docs**: update **both** `docs/contributing/` (internals & ownership) and `docs/scripting/` (`lua-ui.md` + `cpp-embedding.md` with worked examples for every new widget).
> - **Verification**: unit assertions + Release smoke test + benchmark updates whenever rasterizer hot paths change.

---

### Priority 0 — Complete Brute's v1 Widget Set & Core Layout/Clipping

#### P0.1 — `HorizontalBox` Widget
- **Status:** `done`
- **What was built:** Added `src/widget/LayoutTypes.hpp` (`MainAxisAlignment`, `parseMainAxisAlignment`) and `src/widget/HorizontalBox.{hpp,cpp}` supporting `spacing`, uniform and per-side padding (`paddingLeft`/`Top`/`Right`/`Bottom`), optional `backgroundColor`, `alignment` (`start`, `center`, `end`, `spaceBetween`, `spaceAround`), and cross-axis vertical centering. Mapped `type = "HorizontalBox"` and `ui.setBackgroundColor` support in `UiRuntime.cpp`. Updated `ui/main.lua` to place `animateButton` and `clickButton` side-by-side inside a `HorizontalBox` with `alignment = "spaceBetween"`. Updated both doc tracks.
- **Deviations:** None (shared `MainAxisAlignment` extracted to `LayoutTypes.hpp` so `VerticalBox` can reuse it cleanly in `P1.1`).

#### P0.2 — Clip-Rect Stack on `IRenderBackend` + `Clip` Support
- **Status:** `done`
- **What was built:** Added `pushClipRect(const Rect&)` and `popClipRect()` to `IRenderBackend` and replaced `CPUBackend`'s single clip rect with `std::vector<Rect> clipStack_` (intersecting nested pushes with both the viewport and parent clip, safe no-op on empty pop, cleared on `resize`). Added `Widget::setClipsChildren(bool)` / `getClipsChildren()` honored in both `Widget::paint` and `Widget::paintClipped`, plus optional `clip = true/false` property in `UiRuntime`. Updated `docs/contributing/render-backend.md`, `dirty-tracking.md`, and `docs/scripting/`.
- **Deviations:** Kept `setClipRect` / `clearClipRect` as stack-replacing convenience methods so existing frame loops stay compatible.

#### P0.3 — Mouse Wheel & Drag/Cursor Platform Events
- **Status:** `done`
- **What was built:** Extended `PlatformEvent` (`EventType::DoubleClick`, `EventType::MouseWheel`, `scrollDeltaY`), added `CursorShape` (`Default`, `Pointer`, `RowResize`, `TextBeam`) and `IPlatformWindow::setCursor`. In `Win32Window`, enabled `CS_DBLCLKS`, added `WM_MOUSEWHEEL` (screen-to-client + `WHEEL_DELTA` normalization), `WM_LBUTTONDBLCLK`, `WM_RBUTTONDOWN`/`UP`, `WM_MBUTTONDOWN`/`UP`, ref-counted `captureCount_` (`WM_CAPTURECHANGED` safe), and `WM_SETCURSOR`. Added `Widget` hooks (`onMouseMove`, `onDoubleClick`, `onMouseWheel`, `getCursor`), `Button::getCursor()` returning `CursorShape::Pointer`, drag forwarding to `pressedWidget`, wheel bubbling, and diagnostic input logging in `main.cpp` for manual testing. Updated both doc tracks.
- **Deviations:** Added diagnostic `[Input]` console logs in `main.cpp` so wheel, right-click, and double-click can be verified immediately by hand before `P0.5` (`List`) consumes `onMouseWheel`.

#### P0.4 — `Image` Widget (PNG + Pre-rasterized / SVG Strategy)
- **Status:** `done`
- **What was built:** Added `stb_image.h` (`third_party/stb/stb_image.h`) for PNG/raster decoding and `nanosvg.h` + `nanosvgrast.h` (`third_party/nanosvg/`) for runtime SVG rasterization, wired with `FetchContent` fallbacks in `CMakeLists.txt`. Implemented `src/render/ImageCache.{hpp,cpp}` (converts RGBA→BGRA once at load, caches decoded sources and scaled/SVG outputs by `(path, width, height)`, logs missing paths once) and `src/widget/ImageWidget.{hpp,cpp}` (`contain`, `cover` with clip stack, `stretch`, `opacity`). `UiRuntime` owns `ImageCache` (outlives `activeUi_`) and maps `type = "Image"`, `ui.setImageSource`, and `handle:setImageSource`. Added `ui/assets/brute-logo.svg` to the live demo. Documented dependency expansion and why in `docs/contributing/image-rendering.md`.
- **Deviations:** Per user decision, added runtime SVG rasterization (`nanosvg`) + `stb_image.h` instead of pre-rasterizing SVGs.

#### P0.5 — `List` Widget (Scrollable, `onSelect`, Dynamic Updates)
- **Status:** `done`
- **What was built:** Implemented `src/widget/ListWidget.{hpp,cpp}` with scrollable viewport clipped via `pushClipRect`/`popClipRect`, visible-row-only painting, mouse wheel scrolling (`onMouseWheel`, updates hovered row under cursor), draggable scrollbar thumb (`onMouseMove` drag capture), hover/selected highlighting, even/odd striping, `onSelect(index, item)` stored by index in `LoadedUi::callbacks`, and dynamic updates from C++ (`setItems`, `appendItem`, `clearItems`, `setSelectedIndex`) and Lua (`ui.setItems`, `ui.appendItem`, `ui.clearItems`, `ui.setSelectedIndex`, `ui.getSelectedIndex`, plus matching `WidgetHandle` methods). Lua uses `1`-based indices; C++ uses `0`-based indices. Showcased live in `ui/main.lua` with 12 scrollable items, **Add Item**, and **Reset List**. Updated both doc tracks.
- **Deviations:** None.

---

### Priority 1 — Visual & Layout Parity for HPR's Core Views

#### P1.1 — Enhanced Box Layout (Alignment, Per-Side Padding, Size Constraints, Stretch, Visibility)
- **Status:** `done`
- **What was built:** Added `explicitWidth`/`explicitHeight`, `minWidth`/`minHeight`, `maxWidth`/`maxHeight`, `horizontalStretch`/`verticalStretch`, and `visible` to `Widget` (invisible widgets skipped in `measure`, `layout`, `paint`, `paintClipped`, and `hitTest`). Extended `VerticalBox` with `MainAxisAlignment` and per-side padding (`paddingLeft`/`Top`/`Right`/`Bottom`), and wired stretch distribution into both `VerticalBox` and `HorizontalBox`. Mapped all properties plus `ui.setVisible` / `handle:setVisible` in `UiRuntime`.
- **Deviations:** None.

#### P1.2 — Rounded Rectangles, Borders & Linear Gradients (`Panel` / `Card` Primitive)
- **Status:** `done`
- **What was built:** Added `fillRoundedRect` and `fillLinearGradient` to `IRenderBackend`, scalar `SoftwareRasterizer`, AVX-512BW `SimdRasterizer` (**12.61×** rounded rect, **6.78×** linear gradient, bit-exact parity), `CPUBackend`, and `RasterBench`. Implemented `src/widget/Panel.{hpp,cpp}` and added `borderRadius`/`borderWidth`/`borderColor` support to `Button`. Mapped `type = "Panel"` and `linearGradient = { angle, startColor, endColor }` in `UiRuntime`.
- **Deviations:** Matched scalar `fillLinearGradient` to multiply by `invSpan = 1.0f / span` for bit-exact parity with AVX-512BW.

#### P1.3 — Text Enhancements (Weights, Alignment, Wrapping, Ellipsis, Letter Spacing)
- **Status:** `done`
- **What was built:** Extended `GlyphCache` to cache multiple font weights keyed by `(codepoint, pixelHeight, fontWeight)` with nearest-weight fallback; `main.cpp` loads Windows system Segoe UI weights `400` (`segoeui.ttf`), `600` (`seguisb.ttf`), `700` (`segoeuib.ttf`), and `800` (`seguibl.ttf`). Added `TextStyle`, `measureTextStyled`, and `drawTextStyled` in `TextRenderer` supporting `fontWeight`, `letterSpacing`, word `wrap`, `overflow = "ellipsis"`, and `horizontalAlignment`/`verticalAlignment`. Wired through `TextWidget`, `Button`, and `UiRuntime`.
- **Deviations:** None (uses Windows system font files per user decision).

#### P1.4 — Generic `ScrollContainer`
- **Status:** `done`
- **What was built:** Implemented `src/widget/ScrollContainer.{hpp,cpp}` with `clipsChildren_ = true`, mouse wheel scrolling, draggable scrollbar thumb painted via the new `Widget::paintOverlay` hook (after popping child clip), clamped scroll offset, and paint-only child translation via `setOffset`. Mapped `type = "ScrollContainer"` in `UiRuntime`.
- **Deviations:** Added protected `Widget::paintOverlay` hook so scrollbar chrome always draws cleanly on top of scrolled children.

#### P1.5 — Animation Extensions (Color, Size, Delay, Repeat/Loop, Timers)
- **Status:** `done`
- **What was built:** Extended `AnimationManager` to support `width`, `backgroundColor`, `color`, `borderColor`, `delay`, `loop`, and `pingPong`. Added `TimerManager` (`schedule`, `cancel`, `update`, `clear`) inside `LoadedUi`, cleared before `callbacks.clear()`. Exposed `ui.setTimeout`, `ui.setInterval`, `ui.cancelTimer`, and extended `ui.animate` options table in Lua. Fixed a callback vector-reallocation hazard by copying `sol::protected_function` locally during invocation so callbacks can safely schedule timers.
- **Deviations:** None.

---

### Priority 2 — Interactive Controls & Secondary HPR Views

#### P2.1 — Keyboard Events, Focus Management & `TextInput` / `TextArea`
- **Status:** `done`
- **What was built:** Extended `PlatformWindow.hpp` with `KeyCode`, `EventType::KeyDown`/`KeyUp`/`TextInput`, `key`, and `text`; implemented `WM_KEYDOWN`, `WM_KEYUP`, and `WM_CHAR` (UTF-16 surrogate-pair decoding to UTF-8) in `Win32Window`. Added focus/keyboard/tick hooks (`isFocusable`, `onFocusGained`, `onFocusLost`, `onKeyDown`, `onTextInput`, `onTick`) on `Widget`. Implemented `src/widget/TextInput.{hpp,cpp}` and `src/widget/TextArea.{hpp,cpp}` with UTF-8 codepoint stepping, blinking caret (~0.53s paint-only), placeholder text, scroll clamping, `onEdited`, and `onAccepted`. Added single-focus tracking (click focuses, Escape/outside blurs, Tab cycles) in `main.cpp` and cleared `focusedWidget` in `BeforeTeardownCallback`.
- **Deviations:** None.

#### P2.2 — `ToggleSwitch` & `Slider`
- **Status:** `done`
- **What was built:** Implemented `src/widget/ToggleSwitch.{hpp,cpp}` (animated thumb lerp & track color transition via `onTick`, click/Enter toggle, `onChanged(bool)`) and `src/widget/Slider.{hpp,cpp}` (`min`/`max`/`step` snapping, pointer-capture drag, `onChanged(float)`). Both stay paint-only and map to `type = "ToggleSwitch"` and `type = "Slider"` with `ui.setChecked`/`getChecked`/`setValue`/`getValue`.
- **Deviations:** None.

#### P2.3 — `ResizeHandle` (Drag Splitter)
- **Status:** `done`
- **What was built:** Implemented `src/widget/ResizeHandle.{hpp,cpp}` with `CursorShape::RowResize`, pointer-capture drag emitting incremental `onDragMoved(deltaY)`, `onDragFinished()`, and `onDoubleClicked()`. Mapped `type = "ResizeHandle"` and added `ui.setWidth`/`ui.setHeight`.
- **Deviations:** `onDragMoved` emits incremental per-event `deltaY` so Lua handlers can write `height = height + deltaY` without storing drag-start state.

#### P2.4 — Absolute Positioning, `zIndex`, `Popup` & `Tooltip`
- **Status:** `done`
- **What was built:** Added `PositionMode::Flow`/`Absolute`, `setPosition(x, y)`, `setZIndex(int)`, and `setTooltip(std::string)` to `Widget`; updated `Widget`, `WindowWidget`, `VerticalBox`, `HorizontalBox`, and `Panel` layouts to skip absolute children from flow sizing and place them via `Widget::layoutAbsoluteChild`; updated `paint`/`paintClipped` to sort by `zIndex` (and reverse in `hitTest`); made visibility toggle paint-only for already-laid-out absolute widgets. Implemented `src/widget/Popup.{hpp,cpp}` (default hidden, absolute, `zIndex = 100`, dismiss on outside click or Escape, `onDismiss`). Added delayed (~0.35s) hover tooltip overlay tracked via `markPaintDirtyRect` in `main.cpp`.
- **Deviations:** None.

#### P2.5 — `ProgressBar` & `TimelineCanvas`
- **Status:** `done`
- **What was built:** Implemented `src/widget/ProgressBar.{hpp,cpp}` (solid or gradient rounded bar, paint-only `setRatio`, added `AnimatedProperty::Ratio` in `AnimationManager`) and `src/widget/TimelineCanvas.{hpp,cpp}` (scaled `TimelineBlock` rects and `TimelineMarker` labels with `zoomFactor`, hover highlight, and `onBlockHover(blockOrNil)`). Mapped `ui.setRatio`, `ui.setBlocks`, `ui.setMarkers`, and `ui.setZoomFactor`.
- **Deviations:** None.

#### P2.6 — `DatePicker`
- **Status:** `done`
- **What was built:** Created reusable pure-Lua module `ui/datePicker.lua` composing `Popup`, `VerticalBox`, `HorizontalBox`, `Button`, and `Text` into a calendar grid with month navigation (leap-year aware) and `onSelected(year, month, day)`. Configured `package.path` in `main.cpp` to resolve sibling Lua modules under `<uiDir>/?.lua`.
- **Deviations:** None (dogfoods Brute's widgets directly in Lua as recommended).

---

### Priority 3 — Desktop Integration & Optional Polish

#### P3.1 — Frameless Window, Dynamic Title & System Tray Menu
- **Status:** `done`
- **What was built:** Extended `WindowConfig` (`noFrame`, `minWidth`, `minHeight`, `resizeBorderWidth`, `titleBarHeight`), added `TrayMenuItem`, `EventType::TrayActivate`, `EventType::TrayMenuItem`, and `menuItemId` to `PlatformWindow.hpp`, and added `setTitle`, `setMinSize`, `setTitleBarHeight`, `showWindow`, `hideWindow`, `minimizeWindow`, `toggleMaximizeWindow`, `setTrayMenu`, and `removeTrayIcon` to `IPlatformWindow`. Implemented all in `Win32Window` (`WM_NCCALCSIZE`, 8-edge + caption `WM_NCHITTEST`, `WM_GETMINMAXINFO`, `Shell_NotifyIconW`, `TrackPopupMenu`, automatic tray cleanup on destruction) and linked `shell32` in `CMakeLists.txt`. Updated both doc tracks.
- **Deviations:** None.

#### P3.2 — Reactive Theme / Palette Reload Helper
- **Status:** `dropped`
- **Notes:** Dropped per user request (consumer apps manage their own Lua theming).

#### P3.3 — Optional Seasonal Effects (`christmas-overlay` / Confetti)
- **Status:** `dropped`
- **Notes:** Dropped per user request.

---

## 6. Recommended Execution Order

1. **Finish Brute v1 core first:** `P0.1` (`HorizontalBox`) → `P0.2` (clip stack) → `P0.3` (wheel/drag/cursor) → `P0.4` (`Image`) → `P0.5` (`List`).
2. **Add HPR visual/layout foundations:** `P1.1` (layout alignment/constraints/visibility) → `P1.2` (rounded rects/borders/gradients/`Panel`) → `P1.3` (text weights/wrap/ellipsis) → `P1.4` (`ScrollContainer`) → `P1.5` (extended animations & timers).
3. **Add interactive controls for HPR views:** `P2.1` (keyboard/`TextInput`/`TextArea`) → `P2.2` (`ToggleSwitch`/`Slider`) → `P2.3` (`ResizeHandle`) → `P2.4` (`zIndex`/`Popup`/tooltips) → `P2.5` (`ProgressBar`/`TimelineCanvas`) → `P2.6` (`DatePicker` in Lua).
4. **Desktop polish last:** `P3.1` (frameless window/tray menu) → `P3.2` (theme/palette module) → `P3.3` (optional overlays).

## 7. Open Decisions Before Implementing *(Resolved)*

1. **SVG strategy (`P0.4`):** **Approved — runtime SVG rasterizer (e.g. `nanosvg`)** for HPR's 74 `.svg` icons. Document this intentional addition to the previously locked dependency list (`sol2`, `Lua`, `stb_truetype`) in `docs/contributing/` when implementing `P0.4`.
2. **Font weight files (`P1.3`):** **Approved — map weights `400`–`800` to Windows system font files** (`segoeui.ttf`, `seguisb.ttf`, `segoeuib.ttf`, etc.) rather than bundling a font family.
3. **First target:** **Approved — `P0.1` (`HorizontalBox`) → `P0.5` (`List`) sequentially**, stopping after each sub-item for review.
