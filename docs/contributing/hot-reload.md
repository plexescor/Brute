# Hot Reload

Hot reload watches the active `.lua` UI file and rebuilds the native widget tree without restarting the application.

## Single-Threaded Polling (`Brute::FileWatcher`)

Because Brute is strictly single-threaded, `src/lua/FileWatcher.{hpp,cpp}` uses non-blocking `std::filesystem` polling instead of a background OS watcher thread:

- Checks `last_write_time` and `file_size` every `pollInterval_` (default `200 ms`).
- Uses `std::error_code` overloads so transient missing/locked files (common during atomic delete+rename saves in editors) do not throw or interrupt the app.
- Updates its recorded `(lastWriteTime_, lastFileSize_)` baseline immediately when returning `true` so a broken edit logs **once** instead of spamming every poll interval. Saving a fixed version triggers a fresh reload attempt immediately.
- Portable across Windows and future Linux (Wayland) builds with zero extra dependencies.

## Reload Lifecycle & Fallback Guarantee

When `watcher.pollChanged()` returns `true`, the host calls `uiRuntime.reload()` (which calls `loadFile(currentFilePath_)`):

1. A brand-new candidate `LoadedUi` VM is created, `ui.*` and `app.*` are registered, and the script is executed and parsed into a fresh C++ widget tree.
2. **If parsing or execution fails** (syntax error, runtime error, non-table return, unknown widget `type`, duplicate `id`, or mid-save truncated file):
   - The error is logged to `std::cerr`.
   - The candidate `LoadedUi` tears itself down cleanly.
   - `activeUi_` and `currentFilePath_` remain **untouched**, so the app continues running with the last-good UI tree and keeps watching for the next save.
3. **If parsing succeeds**:
   - The old `activeUi_` is torn down using the exact 6-step order documented in [Lua↔C++ Ownership & Error Handling](lua-ownership.md):
     1. `BeforeTeardownCallback` nulls transient host pointers (`hoveredWidget`, `pressedWidget`, `focusedWidget`).
     2. `timers.clear()` and `animations.clear()`.
     3. `widgetsById.clear()`.
     4. `root.reset()`.
     5. `callbacks.clear()` while `lua_State` is still alive.
     6. `lua_close()`.
   - `activeUi_` swaps to the candidate and marks the new root both layout-dirty and paint-dirty, triggering a full reflow and repaint on the next frame (preserving the current window dimensions).
