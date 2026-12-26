# Lua UI Scripting Guide

This guide is for UI authors writing `.lua` files for Brute. You do not need to write C++ to use this guide.

All Brute APIs — both C++ and Lua — use **`camelCase`** for functions and properties, and **`PascalCase`** for widget type names.

If you are hosting Brute from C++ (creating the window, loading `.lua`, registering custom `app.*` functions, and wiring hot reload), see the [C++ Embedding Guide](cpp-embedding.md).

## How UI Scripts Work

A Brute UI file is a `.lua` script that **returns a root widget table**. Brute reads that table **once** at load (or hot-reload) time and builds native C++ widgets from it — the table is not re-evaluated every frame. To update the UI dynamically, respond to callbacks (like `onClick`) using `ui.*` functions or handles from `ui.getWidget(id)`.

During development, saving the `.lua` file triggers **hot reload** automatically: Brute rebuilds the UI tree in place, or logs the error and keeps the last-good UI tree on failure.

## Color Format

Colors can be written as:
- Hex strings: `"#RRGGBB"` (opaque) or `"#RRGGBBAA"` (straight alpha), e.g., `"#1E293B"`, `"#0D9488CC"`.
- Values returned by `ui.rgb(r, g, b)` or `ui.rgba(r, g, b, a)` (0–255 integers).

## Built-in `ui.*` API

| Function | Returns | Description |
| --- | --- | --- |
| `ui.setText(id, text)` | `boolean` | Updates a `Text`, `TextInput`, or `TextArea` widget's text. |
| `ui.getText(id)` | `string` or `nil` | Reads a `Text`, `TextInput`, `TextArea` text or a `Button`'s label. |
| `ui.setLabel(id, label)` | `boolean` | Updates a `Button` widget's label. |
| `ui.setColor(id, color)` | `boolean` | Updates text/foreground color on `Text` or `Button`. |
| `ui.setBackgroundColor(id, color)` | `boolean` | Updates `backgroundColor` on `Window`, `Panel`, `VerticalBox`, `HorizontalBox`, `ScrollContainer`, `Popup`, `TextInput`, `TextArea`, or `TimelineCanvas`. |
| `ui.setWidth(id, width)` / `ui.setHeight(id, height)` | `boolean` | Updates explicit widget width/height in pixels (layout-dirty). |
| `ui.setChecked(id, checked)` / `ui.getChecked(id)` | `boolean` / `boolean` or `nil` | Gets/sets a `ToggleSwitch` state. |
| `ui.setValue(id, value)` / `ui.getValue(id)` | `boolean` / `number` or `nil` | Gets/sets a `Slider` numeric value. |
| `ui.setRatio(id, ratio)` | `boolean` | Updates a `ProgressBar` ratio in `[0, 1]` (paint-only). |
| `ui.setBlocks(id, blocks)` / `ui.setMarkers(id, markers)` | `boolean` | Updates `TimelineCanvas` blocks or markers (paint-only). |
| `ui.setZoomFactor(id, zoom)` | `boolean` | Updates `TimelineCanvas` horizontal zoom factor (paint-only). |
| `ui.openPopup(id)` / `ui.closePopup(id)` | `boolean` | Opens or closes a `Popup` overlay. |
| `ui.setOpacity(id, opacity)` | `boolean` | Sets widget opacity in `[0, 1]` (paint-only). |
| `ui.setOffset(id, offsetX, offsetY)` | `boolean` | Sets visual translation offset in pixels (paint-only). |
| `ui.setVisible(id, visible)` | `boolean` | Shows/hides any widget (hidden widgets are skipped in layout, paint, and hit-test). |
| `ui.animate(id, property, from, to, durationSeconds [, easing [, options]])` | `boolean` | Animates `"opacity"`, `"offsetX"`, `"offsetY"`, `"width"`, `"ratio"`, `"backgroundColor"`, `"color"`, or `"borderColor"`. Optional `options = { delay = 0, loop = false, pingPong = false }`. |
| `ui.setTimeout(delaySeconds, fn)` | `integer` or `nil` | Schedules a one-shot Lua timer callback and returns its `timerId`. |
| `ui.setInterval(intervalSeconds, fn)` | `integer` or `nil` | Schedules a repeating Lua timer callback and returns its `timerId`. |
| `ui.cancelTimer(timerId)` | `boolean` | Cancels a previously scheduled timer. |
| `ui.setImageSource(id, path)` | `boolean` | Changes an `Image` widget's `.png` or `.svg` file path. |
| `ui.setItems(id, itemsTable)` | `boolean` | Replaces all items in a `List` widget (array of strings). |
| `ui.appendItem(id, item)` | `boolean` | Appends a single string item to a `List` widget. |
| `ui.clearItems(id)` | `boolean` | Clears all items from a `List` widget. |
| `ui.setSelectedIndex(id, index)` | `boolean` | Sets the selected row (`1`-based Lua index; `<= 0` clears selection). |
| `ui.getSelectedIndex(id)` | `integer` or `nil` | Returns the selected row (`1`-based Lua index), or `nil` if none selected. |
| `ui.getWidget(id)` | `WidgetHandle` or `nil` | Looks up a widget by `id`. Logs an error and returns `nil` if not found. |
| `ui.rgb(r, g, b)` | integer | Packs an opaque color value for widget properties. |
| `ui.rgba(r, g, b, a)` | integer | Packs a straight-alpha color value for widget properties. |
| `ui.log(message)` | — | Prints `[Lua] <message>` to stdout. |

### `WidgetHandle` Methods

Returned by `ui.getWidget(id)`:

- `handle:getId()` → `string`
- `handle:setText(text)` → `boolean`
- `handle:getText()` → `string` or `nil`
- `handle:setLabel(label)` → `boolean`
- `handle:setColor(color)` → `boolean`
- `handle:setBackgroundColor(color)` → `boolean`
- `handle:setOpacity(opacity)` → `boolean`
- `handle:setOffset(offsetX, offsetY)` → `boolean`
- `handle:animate(property, from, to, durationSeconds [, easing])` → `boolean`
- `handle:setImageSource(path)` → `boolean`
- `handle:setItems(itemsTable)` → `boolean`
- `handle:appendItem(item)` → `boolean`
- `handle:clearItems()` → `boolean`
- `handle:setSelectedIndex(index)` → `boolean` (`1`-based)
- `handle:getSelectedIndex()` → `integer` or `nil` (`1`-based)
- `handle:setWidth(width)` / `handle:setHeight(height)` → `boolean`
- `handle:setChecked(checked)` / `handle:getChecked()`
- `handle:setValue(value)` / `handle:getValue()`
- `handle:setRatio(ratio)` → `boolean`
- `handle:setBlocks(blocks)` / `handle:setMarkers(markers)` / `handle:setZoomFactor(zoom)` → `boolean`
- `handle:openPopup()` / `handle:closePopup()` → `boolean`

Supported easing names: `"linear"`, `"easeInQuad"`, `"easeOutQuad"`, `"easeInOutQuad"`, `"easeOutCubic"`, `"easeInOutCubic"`.

All widget types also accept optional layout, positioning & visual properties at load time: `width`, `height`, `minWidth`, `maxWidth`, `minHeight`, `maxHeight`, `horizontalStretch`, `verticalStretch`, `visible` (default `true`), `position` (`"flow"` or `"absolute"`), `x`, `y`, `zIndex` (default `0`), `tooltip` (hover string), `opacity` (`0.0`–`1.0`, default `1.0`), `offsetX` (default `0`), `offsetY` (default `0`), and `clip` (`boolean`, default `false`).

### Additional Containers & Styling

- **`Panel`** — generic container/card/divider supporting `backgroundColor`, `linearGradient = { angle = 150, startColor = "#...", endColor = "#..." }`, `borderRadius`, `borderWidth`, `borderColor`, `padding` / `paddingLeft`/`Top`/`Right`/`Bottom`, and `clip`.
- **`ScrollContainer`** — vertically scrollable container wrapping arbitrary children (`backgroundColor`, `scrollStep`). Scrolls paint-only with mouse wheel or draggable scrollbar thumb.
- **`Text` additions** — `fontWeight` (`400`/`600`/`700`/`800`, mapped to Windows system fonts), `letterSpacing`, `wrap` (`true`/`false`), `overflow` (`"clip"`/`"ellipsis"`), `horizontalAlignment`, `verticalAlignment` (`"start"`/`"center"`/`"end"`).
- **`Button` additions** — `fontWeight`, `borderRadius` (default `6`), `borderWidth`, `borderColor`.
- **`VerticalBox` additions** — `alignment` (`"start"`, `"center"`, `"end"`, `"spaceBetween"`, `"spaceAround"`), per-side padding, and child `verticalStretch`.

## Error Handling

- Calling `ui.setText("missing", ...)` or `ui.getWidget("missing")` logs an error to stderr and returns `false` / `nil` instead of crashing.
- Throwing an error inside a callback (e.g., `onClick`) logs the error to stderr and leaves the app running.
- Syntax errors, missing `type`, unknown widget `type`, duplicate `id`, or failing to return a table abort that load/reload cleanly with an error logged to stderr. On hot reload, the previous working UI remains on screen.

## Supported Widget Types

Available widgets: **`Window`**, **`Panel`**, **`ScrollContainer`**, **`VerticalBox`**, **`HorizontalBox`**, **`Text`**, **`Button`**, **`Image`**, **`List`**, **`TextInput`**, **`TextArea`**, **`ToggleSwitch`**, **`Slider`**, **`ResizeHandle`**, **`Popup`**, **`ProgressBar`**, and **`TimelineCanvas`**.

### `Window`

Root container representing the window client area.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `backgroundColor` | color | `"#1E293B"` | Client-area fill color. |
| `padding` | `integer` | `24` | Inner padding in pixels. |
| `children` | `table` | `{}` | Array of child widget tables. |

**Worked Example:**

```lua
return {
    type = "Window",
    id = "root",
    backgroundColor = "#0F172A",
    padding = 40,
    children = {
        { type = "Text", text = "Inside a Window", fontSize = 28, color = "#F8FAFC" },
    },
}
```

### `VerticalBox`

Stacks children vertically from top to bottom and stretches child widths to fit the inner width.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `backgroundColor` | color | transparent | Optional fill color. |
| `padding` | `integer` | `20` | Inner padding in pixels. |
| `spacing` | `integer` | `16` | Vertical gap between children in pixels. |
| `children` | `table` | `{}` | Array of child widget tables. |

**Worked Example:**

```lua
return {
    type = "Window",
    padding = 24,
    children = {
        {
            type = "VerticalBox",
            id = "stack",
            backgroundColor = "#111827",
            padding = 24,
            spacing = 12,
            children = {
                { type = "Text", text = "First line", fontSize = 22 },
                { type = "Text", text = "Second line", fontSize = 18, color = "#94A3B8" },
            },
        },
    },
}
```

### `HorizontalBox`

Arranges children left-to-right with configurable spacing, per-side padding, and main-axis alignment. Children are vertically centered inside the container's inner height.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `backgroundColor` | color | transparent | Optional fill color. |
| `padding` | `integer` | `0` | Uniform inner padding (sets all four sides). |
| `paddingLeft` / `paddingTop` / `paddingRight` / `paddingBottom` | `integer` | `0` | Optional per-side padding overrides. |
| `spacing` | `integer` | `16` | Horizontal gap between children in pixels. |
| `alignment` | `string` | `"start"` | Main-axis alignment: `"start"`, `"center"`, `"end"`, `"spaceBetween"`, or `"spaceAround"`. |
| `children` | `table` | `{}` | Array of child widget tables. |

**Worked Example:**

```lua
return {
    type = "Window",
    padding = 24,
    children = {
        {
            type = "HorizontalBox",
            id = "toolbar",
            backgroundColor = "#1E293B",
            padding = 12,
            spacing = 16,
            alignment = "spaceBetween",
            children = {
                { type = "Text", text = "Brute", fontSize = 24, color = "#F8FAFC" },
                { type = "Button", label = "Action", fontSize = 18 },
            },
        },
    },
}
```

### `Text`

Displays single- or multi-line UTF-8 text (`\n` starts a new line).

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `text` | `string` | `""` | UTF-8 string to display. |
| `fontSize` | `integer` | `20` | Pixel height passed to the glyph cache. |
| `color` | color | `"#F8FAFC"` | Text color. |

**Worked Example:**

```lua
return {
    type = "Window",
    padding = 32,
    children = {
        {
            type = "Text",
            id = "greeting",
            text = "Hello from Lua!\nSecond line supported.",
            fontSize = 26,
            color = "#38BDF8",
        },
    },
}
```

### `Button`

Clickable button with hover and pressed colors. `onClick` fires when the left mouse button is pressed and released inside the button.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `label` | `string` | `"Button"` | Centered button text. |
| `fontSize` | `integer` | `18` | Label pixel height. |
| `paddingX` | `integer` | `24` | Horizontal padding inside the button. |
| `paddingY` | `integer` | `12` | Vertical padding inside the button. |
| `normalColor` | color | `"#0D9488"` | Resting background color. |
| `hoverColor` | color | `"#14B8A6"` | Background color on hover. |
| `pressedColor` | color | `"#0F766E"` | Background color while pressed. |
| `textColor` | color | `"#FFFFFF"` | Label text color. |
| `onClick` | `function` | `nil` | Called with no arguments on click. |

**Worked Example:**

```lua
local toggled = false

return {
    type = "Window",
    padding = 32,
    children = {
        {
            type = "Button",
            id = "toggleBtn",
            label = "Off",
            fontSize = 20,
            paddingX = 28,
            paddingY = 14,
            normalColor = "#334155",
            hoverColor = "#475569",
            pressedColor = "#1E293B",
            textColor = "#F8FAFC",
            onClick = function()
                toggled = not toggled
                ui.setLabel("toggleBtn", toggled and "On" or "Off")
                ui.setColor("toggleBtn", toggled and "#4ADE80" or "#F8FAFC")
            end,
        },
    },
}
```

### `Image`

Displays a cached `.png`/raster image (`stb_image`) or runtime-rasterized `.svg` vector image (`nanosvg`).

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `source` | `string` | `""` | File path to a `.png` (or other raster) or `.svg` image. |
| `fit` | `string` | `"contain"` | Scaling mode: `"contain"`, `"cover"` (clipped), or `"stretch"`. |
| `width` | `integer` | natural | Optional explicit width in pixels (`0` uses natural size). |
| `height` | `integer` | natural | Optional explicit height in pixels (`0` uses natural size). |
| `opacity` | `number` | `1.0` | Opacity in `[0.0, 1.0]`. |

**Worked Example:**

```lua
return {
    type = "Window",
    padding = 32,
    children = {
        {
            type = "Image",
            id = "logo",
            source = app.getAssetPath("brute-logo.svg"),
            fit = "contain",
            width = 64,
            height = 64,
        },
    },
}
```

### `List`

Scrollable vertical item list with mouse wheel scrolling, draggable scrollbar thumb, hover/selection highlighting, `onSelect(index, item)`, and dynamic item updates after construction. **Indices in Lua are `1`-based** (matching Lua arrays); C++ `ListWidget` uses `0`-based indices.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `id` | `string` | `""` | Optional unique identifier. |
| `items` | `table` | `{}` | Array table of strings. |
| `width` | `integer` | fill | Optional preferred width (`0` fills container). |
| `height` | `integer` | `220` | Viewport height in pixels. |
| `itemHeight` | `integer` | `38` | Row height in pixels. |
| `fontSize` | `integer` | `16` | Label pixel height. |
| `selectedIndex` | `integer` | none | Initial selected item (`1`-based). |
| `backgroundColor` | color | `"#0B1120"` | List background color. |
| `rowColorEven` / `rowColorOdd` | color | alternating | Row stripe colors. |
| `rowHoverColor` | color | `"#1E293B"` | Hovered row background color. |
| `rowSelectedColor` | color | `"#0D9488"` | Selected row background color. |
| `textColor` | color | `"#F8FAFC"` | Row text color. |
| `onSelect` | `function` | `nil` | Called as `onSelect(index, item)` when a row is clicked (`1`-based `index`). |

**Worked Example:**

```lua
return {
    type = "Window",
    padding = 28,
    children = {
        {
            type = "VerticalBox",
            spacing = 12,
            children = {
                { type = "Text", id = "picked", text = "Nothing selected", fontSize = 18 },
                {
                    type = "List",
                    id = "files",
                    height = 180,
                    items = { "Alpha", "Beta", "Gamma", "Delta", "Epsilon", "Zeta" },
                    selectedIndex = 1,
                    onSelect = function(index, item)
                        ui.setText("picked", "Selected #" .. tostring(index) .. ": " .. item)
                    end,
                },
                {
                    type = "Button",
                    label = "Add Item",
                    onClick = function()
                        ui.appendItem("files", "New Entry")
                    end,
                },
            },
        },
    },
}
```

## Interactive Controls, Overlays & Data Visualization

### `TextInput` & `TextArea`

Single-line (`TextInput`) and multi-line (`TextArea`) editable text controls with UTF-8 codepoint stepping, blinking caret (~0.53s, paint-only), placeholder text, focus border highlight, and `TextBeam` cursor.

| Property | Type | Default | Description |
| --- | --- | --- | --- |
| `text` | `string` | `""` | Initial text content. |
| `placeholder` | `string` | `""` | Hint text shown when empty. |
| `fontSize` / `fontWeight` | `integer` | `16` (`15` for `TextArea`) / `400` | Text size and weight. |
| `textColor`, `backgroundColor`, `borderColor`, `focusBorderColor` | color | dark theme | Control palette. |
| `borderWidth`, `borderRadius`, `paddingX`, `paddingY` | number | `1`, `6`, `10`, `8` | Border and inner padding. |
| `onEdited` | `function(text)` | `nil` | Fired after edits (typing, backspace, delete, newline). |
| `onAccepted` | `function(text)` | `nil` | `TextInput` only: fired when `Enter` is pressed. |

```lua
{
    type = "TextInput",
    id = "search",
    placeholder = "Search...",
    onEdited = function(text) ui.log("Typing: " .. text) end,
    onAccepted = function(text) ui.log("Submitted: " .. text) end,
}
```

### `ToggleSwitch`

Boolean switch with smoothly gliding thumb (paint-only) and `Pointer` cursor.

Properties: `checked` (`false`), `offColor`, `onColor`, `thumbColor`, `onChanged(checked)`.

### `Slider`

Horizontal range slider supporting pointer-capture dragging and optional `step` snapping (paint-only).

Properties: `min` (`0`), `max` (`100`), `step` (`0`), `value` (`min`), `trackColor`, `fillColor`, `thumbColor`, `onChanged(value)`.

### `ResizeHandle`

Horizontal splitter bar with `RowResize` cursor. Drag callbacks emit incremental `deltaY` pixel steps so handlers can adjust a sibling's height with `ui.setHeight`.

Properties: `barColor`, `hoverColor`, `onDragMoved(deltaY)`, `onDragFinished()`, `onDoubleClicked()`.

### `Popup`

Floating overlay card defaulting to `visible = false`, `position = "absolute"`, `zIndex = 100`. Automatically dismisses on outside click (`dismissOnOutsideClick = true`) or `Escape`.

Properties: `x`, `y`, `width`, `height`, `zIndex`, `padding`, `backgroundColor`, `linearGradient`, `borderRadius`, `borderWidth`, `borderColor`, `dismissOnOutsideClick`, `onDismiss()`. Control visibility via `ui.openPopup(id)` / `ui.closePopup(id)`.

### `ProgressBar`

Rounded horizontal progress bar (`ratio` in `[0.0, 1.0]`, paint-only updates; animatable via `ui.animate(id, "ratio", ...)`).

Properties: `ratio`, `borderRadius` (`4`), `trackColor`, `fillColor`, `fillGradient`.

### `TimelineCanvas`

Draws positioned `blocks` and vertical time `markers` scaled by `zoomFactor`, reporting hover changes via `onBlockHover(blockOrNil)` (paint-only).

- Block fields: `{ x, width, color, appName, duration, timeRange }`
- Marker fields: `{ x, label }`
- Runtime updates: `ui.setBlocks(id, blocks)`, `ui.setMarkers(id, markers)`, `ui.setZoomFactor(id, zoom)`.

### Reusable `DatePicker` Example (Lua Composition)

Complex controls like a calendar picker can be composed directly in Lua from `Popup`, `VerticalBox`, `HorizontalBox`, `Button`, and `Text` (see `ui/datePicker.lua` for a full reference implementation):

```lua
local datePicker = require("datePicker")
local picker = datePicker.create({
    id = "myDatePicker",
    x = 260,
    y = 160,
    year = 2026,
    month = 12,
    day = 25,
    onSelected = function(year, month, day)
        ui.log(string.format("Selected %04d-%02d-%02d", year, month, day))
    end,
})
-- Include `picker` in Window children, then call `ui.openPopup("myDatePicker")`.
```

## Editor Autocomplete & Type Checking (LuaLS)

Brute ships a `---@meta` definition file at `share/brute/types/brute.lua` in the installed SDK (and `types/brute.lua` in the source repo) for `lua-language-server` (VS Code, Neovim, Zed, Cursor, etc.).

Create a `.luarc.json` in your UI project root:

```json
{
  "runtime.version": "Lua 5.4",
  "workspace.library": [
    "C:/path/to/Brute/dist-static/share/brute/types"
  ],
  "diagnostics.globals": ["ui", "app"]
}
```

Add `---@type BruteWidgetNode` above your returned table for full widget `type`, property, and callback autocomplete:

```lua
---@type BruteWidgetNode
return {
    type = "Window",
    children = {
        { type = "Button", label = "Save", onClick = function() end },
    },
}
```

If your host app enables `typeStubsOutputPath` (or calls `writeLuaTypeStubs()`), LuaLS automatically picks up generated `app.*` and custom table stubs from your workspace too.

## Calling Custom Host Application Functions (`app.*`)

When a C++ host registers custom tables/functions into Lua (for example `app.getAppTitle()` or `app.formatClickStatus(count)`), your UI script calls them just like any other Lua function. See the complete two-sided Counter example in [C++ Embedding Guide](cpp-embedding.md#worked-example-counter-app-c--lua).
