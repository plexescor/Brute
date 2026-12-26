# Text Rendering & Glyph Cache

Text rendering is implemented with **`stb_truetype`**, isolated in `src/render/GlyphCache.{hpp,cpp}` so the rest of the codebase never includes `stb_truetype.h` directly.

## Build Integration

`CMakeLists.txt` defines an `INTERFACE` target `stb_truetype` using `SYSTEM` includes so third-party warnings do not pollute Brute's strict `/W4` / `-Wall -Wextra -Wpedantic` build:

- If `third_party/stb/stb_truetype.h` exists locally, it is used directly (fast offline builds).
- Otherwise CMake falls back to `FetchContent` to pull `nothings/stb`.
- `STB_TRUETYPE_IMPLEMENTATION` is compiled once inside `GlyphCache.cpp` with warning suppression scoped strictly around the `#include`.

## `Brute::GlyphCache`

Glyphs are rasterized **on demand** and cached in an `std::unordered_map<GlyphKey, GlyphBitmap, GlyphKeyHash>` keyed by `(codepoint, pixelHeight, fontWeight)` with nearest-loaded-weight fallback.

- **Cache miss**: calls `stbtt_GetCodepointHMetrics`, `stbtt_GetCodepointBitmapBox`, and `stbtt_MakeCodepointBitmap` to produce an 8-bit grayscale coverage bitmap (`GlyphBitmap::coverage`), bearings (`offsetX`, `offsetY`), and rounded `advanceX`.
- **Cache hit**: returns a pointer directly into the `unordered_map` entry with zero rasterization work. Because `std::unordered_map` is node-based, returned `const GlyphBitmap*` pointers remain valid across subsequent insertions until `clearCache()` or a new font load.
- **Diagnostics**: `getCachedGlyphCount()`, `getCacheHits()`, and `getCacheMisses()` allow verifying that subsequent frames hit the cache without re-rasterizing.

## UTF-8 Decoding

`Brute::decodeNextUtf8` decodes 1–4 byte UTF-8 sequences into Unicode codepoints and yields `U+FFFD` on malformed sequences without throwing or reading past the end of the `std::string_view`.

## Scalar Glyph Blitting

`Brute::blitGlyph` clips the coverage bitmap against the `PixelBuffer` bounds (using `std::int64_t` for right/bottom edges), skips zero-coverage pixels, scales the caller's color alpha by `coverage`:

```text
effectiveAlpha = (srcA * coverage + 127) / 255
```

and composites onto the destination `BGRA8888` pixel via `Brute::blendPixel`.

`Brute::drawText` (`src/render/TextRenderer.{hpp,cpp}`) renders through `Brute::IRenderBackend::blitGlyph`, treats `(x, y)` as the **top-left** of the text block (`baselineY = y + metrics.ascent`), advances lines on `\n` by `metrics.lineHeight`, skips `\r`, and blits each cached glyph at `(penX + offsetX, baselineY + offsetY)`.

`CPUBackend::blitGlyph` dispatches to the AVX-512BW `blitGlyphSimd` fast path in `SimdRasterizer.{hpp,cpp}`.
