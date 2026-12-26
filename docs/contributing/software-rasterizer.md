# Software Rasterizer

The scalar software rasterizer lives in `src/render/SoftwareRasterizer.{hpp,cpp}` and writes directly into a `Brute::PixelBuffer` (`BGRA8888`, top-left origin). It serves two purposes:

1. Implement the CPU primitives (`fillRect`, `blendPixel`, `blitGlyph`, `blendBuffer`) delegated to by `Brute::CPUBackend` (see [Render Backend](render-backend.md)).
2. Act as the reference scalar baseline when benchmarking the AVX-512BW SIMD hot paths in `SimdRasterizer.{hpp,cpp}`.

## Geometry: `Brute::Rect`

`Rect` stores signed integer coordinates `(x, y)` and dimensions `(width, height)`. Negative coordinates are legal so callers can pass partially off-screen primitives without pre-clipping.

## Clipping

`fillRect` clips against `[0, target.width) × [0, target.height)` using `std::int64_t` for `x + width` and `y + height` to prevent signed integer overflow. Empty targets, empty rectangles, and fully clipped rectangles return immediately.

## Alpha Blending: `Brute::blendPixel`

Brute uses **straight (non-premultiplied) alpha** `BGRA8888` inputs and standard Porter-Duff source-over compositing:

- Fast path `srcA == 0`: return `dstBgra` unchanged (in `fillRect`, return immediately before looping).
- Fast path `srcA == 255`: direct store via `std::fill` per row (no multiply/divide).
- General path (`1 <= srcA <= 254`):
  - `invA = 255 - srcA`
  - For each color channel `c ∈ {R, G, B}`: `outC = (srcC * srcA + dstC * invA + 127) / 255`
  - For alpha: `outA = srcA + (dstA * invA + 127) / 255`

The `+ 127` bias performs round-to-nearest integer division by `255`.

`blendPixel` is `constexpr` in the header so compilers inline it cleanly inside `fillRect`, ensuring the scalar baseline is representative when compared against SIMD.
