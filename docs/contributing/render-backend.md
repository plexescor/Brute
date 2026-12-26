# Render Backend Abstraction

Brute separates rendering callers (widgets, layout, text) from the software rasterizer behind `Brute::IRenderBackend`.

## `Brute::IRenderBackend` (`src/render/IRenderBackend.hpp`)

Callers above the rendering layer interact solely with this interface:

| Method | Purpose |
| --- | --- |
| `resize(width, height)` | Resizes the backend's backing render target. |
| `getWidth()` / `getHeight()` | Current render target dimensions in pixels. |
| `pushClipRect(rect)` / `popClipRect()` | Pushes a clip rect intersected with the current top of stack and viewport bounds; `popClipRect()` restores the parent clip safely (no-op on empty stack). |
| `setClipRect(rect)` / `clearClipRect()` | Replaces or clears the clip stack (kept for single-region passes). |
| `hasClipRect()` / `getClipRect()` | Queries whether a clip rect is active and retrieves the effective top of stack. |
| `clear(bgraColor)` | Fills the entire render target (or active clip rect) with a solid `BGRA8888` color. |
| `fillRect(rect, srcBgra)` | Clips and fills an axis-aligned rectangle (with source-over alpha). |
| `blitGlyph(destX, destY, glyph, srcBgra)` | Blits a cached 8-bit glyph coverage bitmap modulated by `srcBgra`. |
| `blend(dstRect, src, srcX, srcY)` | Source-over alpha blends a region of `src` (`PixelBuffer`) onto `dstRect`. |
| `present(window)` | Sends the completed frame to `IPlatformWindow`. |

## `Brute::CPUBackend` (`src/render/CPUBackend.{hpp,cpp}`)

`CPUBackend` owns the CPU-side `PixelBuffer` (`backBuffer_`) and implements `IRenderBackend` by delegating to `SimdRasterizer.{hpp,cpp}` (`fillRectSimd`, `fillRoundedRectSimd`, `fillLinearGradientSimd`, `blitGlyphSimd`, `blendBufferSimd`) and `IPlatformWindow::presentBuffer`.

## Why `TextRenderer` Lives Outside `SoftwareRasterizer`

`Brute::drawText` and `Brute::drawTextStyled` (`src/render/TextRenderer.{hpp,cpp}`) depend only on `IRenderBackend` and `GlyphCache`. Any future GPU backend gets full UTF-8 cached text rendering simply by implementing `IRenderBackend::blitGlyph`.

## Keeping Scalar Primitives Separate

The raw scalar pixel functions (`blendPixel`, `fillRect`, `fillRoundedRect`, `fillLinearGradient`, `blitGlyph`, `blendBuffer`) remain standalone in `SoftwareRasterizer.{hpp,cpp}` so they can be benchmarked directly against `SimdRasterizer` without virtual-call overhead interfering with measurements.
