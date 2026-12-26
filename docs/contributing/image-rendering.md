# Image Rendering & Dependencies

`Brute::ImageCache` (`src/render/ImageCache.{hpp,cpp}`) and `Brute::ImageWidget` (`src/widget/ImageWidget.{hpp,cpp}`) provide raster (`.png`, etc.) and vector (`.svg`) image rendering on top of `IRenderBackend::blend`.

## Third-Party Libraries

Two single-header C libraries handle image decoding and vector rasterization. Both are compiled once inside `ImageCache.cpp` with warning suppression scoped around the `#include`s and `FetchContent` fallbacks in `CMakeLists.txt`:

| Dependency | Location | Purpose |
| --- | --- | --- |
| **`stb_image.h`** | `third_party/stb/stb_image.h` (same `nothings/stb` repo as `stb_truetype.h`) | Minimal single-header decoder for `.png` and other raster images into `BGRA8888` `PixelBuffer`s. |
| **`nanosvg.h` + `nanosvgrast.h`** | `third_party/nanosvg/` | Minimal single-header runtime SVG parser and CPU rasterizer so vector icons scale crisply at any size or DPI without build-time PNG pre-rasterization. |

## Caching & Pixel Format

- Both `stb_image` and `nanosvg` output straight-alpha `RGBA8888`. `convertRgbaToBgra` converts once at load/rasterize time into Brute's native `BGRA8888` layout so per-frame `blend` hits the AVX-512BW path directly with zero conversion.
- **Raster sources** are decoded once into `sourceCache_` and bilinearly resized on demand into `scaledCache_` keyed by `(path, width, height)`.
- **SVG sources** are parsed and rasterized directly at the requested `(targetWidth, targetHeight)` and cached in `scaledCache_` keyed by `(path, targetWidth, targetHeight)`.
- Missing or invalid paths are logged once to `std::cerr` and recorded in `failedPaths_` so subsequent frames never spam disk I/O or logs.

## Ownership

`UiRuntime` owns a single `std::unique_ptr<ImageCache>` declared **before** `activeUi_`, guaranteeing `ImageCache` outlives every `ImageWidget` across hot reloads and app shutdown. `ImageWidget` holds only a non-owning `ImageCache*`.
