# Dirty Tracking & Partial Repaints

Brute uses a two-tier invalidation model so visual updates only redraw affected screen regions and idle frames skip painting and presenting entirely.

## Two Invalidation Tiers

| Tier | Method | Propagates Up? | Triggers Re-layout? | Examples |
| --- | --- | --- | --- | --- |
| **Layout-dirty** | `markLayoutDirty()` | Yes (to root) | Yes | Window resize, adding a child, changing font size/padding/spacing, changing text line count |
| **Paint-dirty** | `markPaintDirty()` / `markPaintDirtyRect(r)` | No | No | `TextWidget::setText` (same line count), `Button::setLabel` (same line count), color changes, hover/pressed state |

## How Bounds Changes Stay Artifact-Free

Widgets update their layout rectangle through `Widget::applyBounds(newBounds)`:

- If `newBounds != bounds_`, the **old** `bounds_` is pushed into `pendingDirtyRects_`, `bounds_` is updated, and `isPaintDirty_` is set.
- Both the old and new regions are therefore repainted so moved or shrunk widgets never leave stale pixels behind.

## Frame Pipeline

1. **Optional Layout Pass**: If `root.isLayoutDirty()`, run `measure()` → `layout()` → `clearLayoutDirtyRecursive()`.
2. **Collect Dirty Rects**: `root.collectPaintDirtyRects(dirtyRects)` gathers all dirty regions across the tree, clears `isPaintDirty_` flags, and prunes empty or subsumed rectangles.
3. **Idle Early-Out**: If `dirtyRects` is empty, skip painting and `present()` completely.
4. **Clipped Repaint**: For each dirty rect `r` (clamped to the viewport):
   - Call `IRenderBackend::setClipRect(r)`.
   - Call `root.paintClipped(renderer, glyphCache, r)` — subtrees whose `bounds_` do not intersect `r` are skipped entirely, while intersecting ancestors (e.g., `WindowWidget`, `VerticalBox`) repaint their background strictly inside `r` to clear old pixels before the dirty child redraws.
   - Call `IRenderBackend::clearClipRect()` after all dirty rects are processed, then call `present(window)`.

## Backend Clipping & Nested Clip Stack

`IRenderBackend` defines a scissor clip-rect stack (`pushClipRect`, `popClipRect`) alongside `setClipRect`, `clearClipRect`, `hasClipRect`, and `getClipRect`. `CPUBackend` stores `std::vector<Rect> clipStack_` and intersects every pushed rect with both the viewport and its parent clip rect.

When `Widget::setClipsChildren(true)` is enabled (Lua: `clip = true`), both `Widget::paint` and `Widget::paintClipped` push the widget's visual bounds before painting children and pop on exit, guaranteeing nested containers (`List`, `ScrollContainer`, rounded cards) never draw outside their own bounds or corrupt their parent's clip rect.

`CPUBackend` passes the active top-of-stack clip rect into `fillRectSimd`, `blitGlyphSimd`, and `blendBufferSimd` so zero pixels are written outside it.
