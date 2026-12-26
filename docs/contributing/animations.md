# Animations, Easing & Timers

Brute's animation and timer systems (`src/widget/Animation.{hpp,cpp}`) provide single-threaded, time-based property interpolation and scheduled callbacks driven by `deltaSeconds` each frame.

## Supported Properties & Easing Curves

| Property (`AnimatedProperty`) | Lua Name | Effect | Invalidation Tier |
| --- | --- | --- | --- |
| `Opacity` | `"opacity"` | Scales alpha of widget fills/text via `applyOpacity(bgra, opacity)` | **Paint-only** |
| `OffsetX` | `"offsetX"` | Translates visual & hit-test bounds horizontally | **Paint-only** (marks old + new visual rects) |
| `OffsetY` | `"offsetY"` | Translates visual & hit-test bounds vertically | **Paint-only** (marks old + new visual rects) |
| `Width` | `"width"` | Interpolates `setExplicitWidth()` | **Layout-dirty** |
| `Ratio` | `"ratio"` | Interpolates `ProgressBar::setRatio()` | **Paint-only** |
| `BackgroundColor` | `"backgroundColor"` | Interpolates background fill color (`BGRA8888`) | **Paint-only** |
| `Color` | `"color"` | Interpolates text/foreground color (`BGRA8888`) | **Paint-only** |
| `BorderColor` | `"borderColor"` | Interpolates border stroke color (`BGRA8888`) | **Paint-only** |

`AnimationOptions` supports `delaySeconds`, `loop`, and `pingPong`.

Easing functions (`EasingType`):
- `"linear"`
- `"easeInQuad"`
- `"easeOutQuad"`
- `"easeInOutQuad"`
- `"easeOutCubic"` (default)
- `"easeInOutCubic"`

## Timers (`TimerManager`)

`TimerManager` provides single-threaded `schedule(intervalSeconds, repeating, callback)`, `cancel(timerId)`, `update(deltaSeconds)`, and `clear()`. Lua exposes these as `ui.setTimeout`, `ui.setInterval`, and `ui.cancelTimer`.

Due callbacks are copied into a local vector before invocation so a timer callback can safely schedule or cancel timers without invalidating iteration state.

## Lifetime & Ownership Safety

`AnimationManager` stores **no raw `Widget*` pointers**. Each `ActiveAnimation` stores the target `widgetId` string and resolves it on every tick via a caller-supplied `WidgetResolver`.

Inside `UiRuntime::LoadedUi`:
- `AnimationManager animations` and `TimerManager timers` live alongside `widgetsById` and `root`.
- `LoadedUi::teardown()` calls **`timers.clear()`** and **`animations.clear()`** first (right after the host's `BeforeTeardownCallback`), before clearing `widgetsById`, destroying `root`, releasing `callbacks`, and closing `lua`.
- If a target widget ID disappears or hot reload replaces the tree, animations are discarded cleanly with zero dangling references.

## Why Offset Animations Stay Paint-Only

Animating `bounds_` directly would mark the entire container tree layout-dirty every frame. Instead, `Widget` separates:
- **Layout bounds (`bounds_`)** — computed during `measure` / `layout`.
- **Visual bounds (`getVisualBounds()`)** — `bounds_` shifted by accumulated `(offsetX_, offsetY_)`.

When `setOffset` runs, it queues **both** `oldVisual` and `newVisual` into `pendingDirtyRects_` and sets `isPaintDirty_ = true` without touching `isLayoutDirty_`. When the animation completes, `rawProgress >= 1.0f` snaps to `toValue`, removes the animation, and the app immediately returns to idle frames.

`Widget::containsPoint` and `Widget::paintClipped` both use `getVisualBounds()` so hit-testing and clipped partial repaints always match what is drawn on screen.
