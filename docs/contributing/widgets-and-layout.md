# Widgets & Layout

This document describes Brute's retained-mode native C++ widget tree, layout system, event dispatch, layering, focus management, and resize-triggered reflow.

## Ownership Model

Each `Brute::Widget` uniquely owns its child widgets via `std::vector<std::unique_ptr<Widget>> children_` and stores a non-owning `Widget* parent_` back-pointer. Deleting the root `WindowWidget` deterministically tears down the entire widget tree. See [Lua↔C++ Ownership & Error Handling](lua-ownership.md) for how Lua callbacks and handles layer on top of this ownership model.

## Two-Pass Layout (`measure` → `layout`)

1. **`measure(glyphCache)`** walks bottom-up so containers (`VerticalBox`, `HorizontalBox`) know each child's natural size before positioning. `TextWidget` and `Button` measure their labels through `Brute::measureText`.
2. **`layout(availableBounds, glyphCache)`** walks top-down assigning each widget's `bounds_` rectangle:
   - `WindowWidget` fills `availableBounds`, shrinks by `padding_`, and hands that inner rect to its children.
   - `VerticalBox` stacks children vertically inside its padded rect, stretching each child to the inner width and using its `measuredHeight_`.
   - `HorizontalBox` arranges children left-to-right using `MainAxisAlignment` (`Start`, `Center`, `End`, `SpaceBetween`, `SpaceAround` from `LayoutTypes.hpp`), per-side padding (`paddingLeft`/`Top`/`Right`/`Bottom`), and vertical centering along the cross axis.

## Hit-Testing & Event Dispatch

`IPlatformWindow::pollEvents()` drains OS events queued during `Win32Window::handleMessage` and invokes the registered `EventCallback` **outside** `windowProc`. This ensures exceptions and re-entrant state updates never cross a Win32 callback boundary.

- **`MouseMove`**: forwards `onMouseMove(x, y)` to `pressedWidget` during pointer capture (for dragging), updates hover state via `hitTest`, and syncs the window cursor via `getCursor()` (`Button` returns `CursorShape::Pointer`).
- **`MouseDown`**: stores `pressedWidget` from `hitTest` and invokes `onMouseDown`. On Win32, `WM_LBUTTONDOWN`/`WM_RBUTTONDOWN` ref-count `SetCapture` so mouse-up is still delivered if the pointer leaves the window.
- **`MouseUp`**: invokes `onMouseUp(x, y, button)` on `pressedWidget`. `Button` only invokes `onClick` if the button was pressed **and** released within its bounds.
- **`DoubleClick`**: invokes `onDoubleClick(x, y, button)` on the hit widget.
- **`MouseWheel`**: bubbles from `hitTest(x, y)` up through `getParent()` calling `onMouseWheel(x, y, scrollDeltaY)` until a widget consumes it.

## Absolute Positioning, Resize Clamping & `zIndex` Layering

Widgets default to `PositionMode::Flow` and participate in parent `measure`/`layout`. Setting `PositionMode::Absolute` (via `setPosition(x, y)` or Lua `position = "absolute", x = ..., y = ...`) excludes the child from flow sizing while still measuring it and placing it at `(container.bounds.x + x, container.bounds.y + y)` via `Widget::layoutAbsoluteChild`.

`Popup` sets `clampToParent_ = true` so `layoutAbsoluteChild` clamps its origin inside the container bounds when the window shrinks. `Popup` also overrides `Widget::getPaintDirtyBounds()` to include its `(2, 4)` drop shadow, and `Widget::setVisible(false)` collects dirty bounds across the hidden subtree so dismissing a popup leaves zero pixel artifacts.

`Widget::getVisualBounds()` accumulates `offsetX_`/`offsetY_` from all ancestor widgets so paint-only container translation (such as `ScrollContainer`) shifts descendant visuals and `hitTest` coordinates together.

`Widget::paint`, `paintClipped`, and `hitTest` check whether any child has a non-zero `zIndex_`. Only when custom `zIndex` values exist do they run `std::stable_sort` (ascending for paint, reversed for `hitTest`). Opening/closing an already-laid-out `Absolute` widget (such as `Popup`) records its visual rect as paint-dirty without forcing a parent layout reflow.

## Focus, Keyboard, Tick & Tooltip Dispatch

The host loop (`src/main.cpp`) tracks a single non-owning `Widget* focusedWidget` (cleared alongside `hoveredWidget` and `pressedWidget` in `BeforeTeardownCallback`):

- Left-click focuses the hit widget if `isFocusable()` returns `true`; otherwise blurs the previous focus target.
- Clicking outside a visible `Popup` with `getDismissOnOutsideClick() == true` dismisses it and re-hit-tests underneath.
- `Escape` dismisses open `Popup` widgets first; otherwise blurs `focusedWidget`.
- `Tab` cycles through visible focusable widgets in tree order.
- `KeyDown` and `TextInput` events dispatch directly to `focusedWidget`.
- Each frame calls `tickSubtree(*root, deltaSeconds)` (`Widget::onTick`) so `TextInput`/`TextArea` carets blink (~0.53s) and `ToggleSwitch` thumbs glide smoothly using paint-only updates.
- Hovering a widget with non-empty `getTooltip()` for ~0.35s displays a rounded tooltip pill overlay tracked via `markPaintDirtyRect` so partial repaints never leave stale pixels.

## Resize Reflow & Dirty Flag Foundation

On `EventType::Resize`, the app resizes `IRenderBackend` and calls `root->markLayoutDirty()`. On the next frame, `isLayoutDirty()` triggers a full `measure` + `layout` pass followed by `clearLayoutDirtyRecursive()`.

See [Dirty Tracking & Partial Repaints](dirty-tracking.md) for the **paint-dirty** tier and partial-region repainting.
