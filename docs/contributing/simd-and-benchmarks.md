# AVX-512 SIMD Hot Paths & Benchmarks

Brute implements AVX-512BW intrinsics (`src/render/SimdRasterizer.{hpp,cpp}`) for its hot rasterizer paths:

1. `fillRectSimd` (opaque solid fill & straight-alpha source-over fill)
2. `blendBufferSimd` (full `BGRA8888` buffer-over-buffer source-over alpha blend)
3. `blitGlyphSimd` (8-bit coverage-masked glyph alpha blit)

`Brute::CPUBackend` delegates directly to these SIMD functions. There is **no runtime feature dispatch** — `CMakeLists.txt` compiles `SimdRasterizer.cpp` with `/arch:AVX512` on MSVC (or `-march=native` on GCC/Clang) for the target machine, while leaving `SoftwareRasterizer.cpp` without SIMD flags so the scalar baseline stays honest for benchmarking.

## Exact Integer Math (Bit-Exact Parity)

Both scalar and AVX-512 paths compute straight-alpha source-over compositing in `uint16_t` lanes using:

```text
div255Round(x) = (x + 128 + ((x + 128) >> 8)) >> 8
```

For every `x = src * a + dst * (255 - a)` with inputs in `[0, 255]`, `x + 128 <= 65153` fits cleanly in unsigned 16-bit and matches the scalar `(x + 127) / 255` formula **bit-for-bit**.

By forcing the source alpha lane to `255` before multiplying, the exact same 4-channel SIMD formula computes `B`, `G`, `R`, **and** `outA = srcA + div255(dstA * (255 - srcA))` simultaneously with zero extra masking.

## Sparse Glyph Early-Out

`blitGlyphSimd` loads 16 coverage bytes at a time with `_mm_loadu_si128` and skips the entire 16-pixel chunk instantly when `_mm_testz_si128(cov8, cov8)` is true. For non-empty chunks, it expands all 16 bytes to 16-bit lanes, computes `effectiveAlpha`, permutes to match `_mm512_unpacklo_epi8` / `_mm512_unpackhi_epi8` lane ordering, and blends 16 pixels per iteration.

## Release Benchmark Results (`brute_bench.exe`)

Measured on this machine (`AVX2=1 AVX512F=1 AVX512DQ=1 AVX512BW=1 AVX512VL=1`) in Release mode (`/O2`, `SimdRasterizer.cpp` with `/arch:AVX512`):

| Workload | Scalar | AVX-512BW | Speedup | Parity |
| --- | ---: | ---: | ---: | --- |
| `fillRect` opaque (100× 1080p) | 6.37 ms | 6.36 ms | 1.00× *(memory-bandwidth bound; `std::fill` already vectorizes)* | Bit-exact |
| `fillRect` alpha (60× 1080p) | 389.54 ms | 14.80 ms | **26.32×** | Bit-exact |
| `blendBuffer` (60× 720p) | 177.07 ms | 11.68 ms | **15.16×** | Bit-exact |
| `blitGlyph` 64px (5000×) | 16.91 ms | 5.34 ms | **3.17×** | Bit-exact |
| `fillRoundedRect` (60× 800×400) | 206.00 ms | 16.33 ms | **12.61×** | Bit-exact |
| `fillLinearGradient` (40× 800×400) | 183.22 ms | 27.04 ms | **6.78×** | Bit-exact |

`fillRoundedRectSimd` blasts the guaranteed-solid inner span with `fillRectSimd` and SDF-shades only the perimeter corner/border bands. `fillLinearGradientSimd` computes 16 pixels per iteration in 512-bit float lanes (with matching `invSpan = 1.0f / span` in scalar for bit-exact parity).

## Running the Benchmark

```powershell
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
.\build-release\brute_bench.exe
```

## Frame Pacing

`Win32Window::waitForNextFrame` uses a high-resolution waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`) to sleep only the **remainder** of the `16.667 ms` frame budget (~60 FPS), avoiding Windows's default `15.625 ms` scheduler tick (where `std::this_thread::sleep_for(16ms)` sleeps ~31 ms / ~32 FPS). Active animation ticks also throttle console logging to avoid flush stalls.
