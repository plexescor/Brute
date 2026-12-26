# Lua↔C++ Ownership, Lifetime & Error Handling

Brute parses a `.lua` UI script **once** at load (or reload) time to construct a persistent native C++ widget tree. Because Lua callbacks survive past the initial script execution, the Lua↔C++ lifetime boundary is enforced explicitly in `Brute::UiRuntime` (`src/lua/UiRuntime.{hpp,cpp}`) rather than left to implicit GC ordering.

## Core Ownership Model

**C++ owns everything. Lua holds zero owning pointers and zero raw `Widget*` pointers.**

Inside `UiRuntime`, each loaded UI lives in an isolated `LoadedUi` bundle:

```cpp
struct UiRuntime::LoadedUi {
    sol::state lua;                                 // 1. Destroyed LAST
    std::vector<sol::protected_function> callbacks; // 2. Cleared while lua is alive
    std::unique_ptr<Widget> root;                   // 3. Destroyed before callbacks
    std::unordered_map<std::string, Widget*> widgetsById; // 4. Cleared first
};
```

| Resource | Owner | Lifetime |
| --- | --- | --- |
| Widget objects (`WindowWidget`, `VerticalBox`, `TextWidget`, `Button`) | `LoadedUi::root` (and parent `Widget::children_`) via `std::unique_ptr<Widget>` | From successful parse until `teardown()` |
| ID lookup table (`widgetsById`) | `LoadedUi::widgetsById` (non-owning raw `Widget*`) | Always a subset of `root`'s live subtree; cleared before `root.reset()` |
| Lua callback refs (`onClick`, etc.) | `LoadedUi::callbacks` (`std::vector<sol::protected_function>`) | Released explicitly **before** `lua_close()` |
| Widget C++ callback closure | `Button::onClick_` (`std::function<void()>`) | Captures `(LoadedUi* uiPtr, std::size_t callbackIndex)` — never a pointer into `callbacks` vector storage (immune to vector reallocation) |
| Lua handles returned by `ui.getWidget(id)` | `WidgetHandle` userdata (`LoadedUi* owner, std::string id`) | Never stores a raw `Widget*`; every call resolves `id` through `owner->widgetsById` |
| Lua VM (`lua_State*`) | `LoadedUi::lua` (`sol::state`) | Opened before parsing; closed **last** after all widget/callback refs are gone |

## Why `callbackIndex` and `WidgetHandle`?

- **Why index into `callbacks` instead of capturing `sol::protected_function` directly inside `Button::onClick_`?**  
  Centralizing every Lua registry reference in `LoadedUi::callbacks` makes it easy to guarantee all `sol::protected_function` references are released before `lua_close()`, even if a widget were somehow held elsewhere. Storing the numeric index avoids dangling pointers if `std::vector` reallocates while parsing sibling widgets.
- **Why does `WidgetHandle` store `std::string id` instead of `Widget*`?**  
  If a Lua script caches `local w = ui.getWidget("status")`, calling `w:setText(...)` always looks up `"status"` inside `owner->widgetsById`. It cannot dereference freed widget memory even after tree teardown.

## Exact Teardown Order (Reload AND App Shutdown)

Both `commitCandidate()` (replacing the active UI during reload) and `unload()` / `~UiRuntime()` (normal shutdown) execute the **exact same 6-step sequence**:

1. **Host pointer reset**: Invoke `BeforeTeardownCallback` so the embedding app nulls any transient raw pointers (`hoveredWidget = nullptr; pressedWidget = nullptr; focusedWidget = nullptr;`).
2. **Stop timers & animations**: `timers.clear()` and `animations.clear()`.
3. **Clear ID index**: `widgetsById.clear()`.
4. **Destroy widget tree**: `root.reset()` frees every `Widget` and its `std::function<void()>` closures so no widget can ever fire a callback again.
5. **Release Lua callback refs**: `callbacks.clear()` destroys every `sol::protected_function` while `lua_State*` is still valid.
6. **Close Lua VM**: `LoadedUi` is destroyed, running `~sol::state()` (`lua_close()`).

> **Callback vector reallocation safety:** `invokeCallback`, `invokeSelectCallback`, `invokeTypedCallback`, and `invokeBlockHoverCallback` copy `sol::protected_function fn = callbacks[index]` onto the stack before invoking it, so a Lua callback calling `ui.setTimeout` / `ui.setInterval` (which appends to `callbacks`) can never invalidate its own active reference mid-call.

Because this order matches reverse member declaration order inside `LoadedUi`, even early destruction of a failed candidate `LoadedUi` runs the exact same safe teardown sequence.

## Transactional Loading & Rollback

`loadFile()` and `loadString()` execute the script inside a **fresh candidate `LoadedUi`**:

1. Open standard Lua libraries (`base`, `table`, `string`, `math`, `utf8`, `package`).
2. Bind built-in `ui.*` functions and `WidgetHandle`.
3. Bind all host-registered `registerFunction` / `registerValue` entries (under `app.*` or custom table names) and append any `addModulePath` directories to Lua's internal `package.path`.
4. Execute the script with `safe_script_file` / `safe_script(..., sol::script_pass_on_error)`.
5. Parse the returned table tree once into native C++ widgets.
6. **If anything fails**: log the error to `std::cerr`, let `candidate` destruct safely, return `false`, and leave `activeUi_` completely untouched.
7. **If everything succeeds**: tear down the old `activeUi_` (6 steps above) and move `candidate` into `activeUi_`, marking `root` layout-dirty and paint-dirty.

This gives hot reload automatic fallback to the last valid UI tree with zero extra lifetime complexity.

## Error Handling Guarantees

| Failure mode | Behavior |
| --- | --- |
| Missing `.lua` file or syntax/runtime error at initial load | Logged to `std::cerr`; `loadFile` returns `false`; `main()` exits cleanly with code `1`. |
| Syntax/runtime error, non-table return, unknown widget `type`, or duplicate `id` on subsequent load/reload | Logged to `std::cerr`; `loadFile` returns `false`; previous `activeUi_` stays alive untouched. |
| `ui.setText("missing", ...)` / `ui.getWidget("missing")` / wrong widget type / invalid color string | Logged to `std::cerr`; returns `false` (or `nil`); app keeps running. |
| Lua error thrown inside `onClick` callback | Caught by `sol::protected_function_result`; logged to `std::cerr`; app keeps running. |
