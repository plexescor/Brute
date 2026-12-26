#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>

#include <cstdint>

namespace Brute {

struct GlyphBitmap;
struct Rect;

// AVX-512BW SIMD software rasterizer hot paths (compiled with /arch:AVX512 on MSVC
// or -march=native on GCC/Clang; no runtime feature dispatch).
// Falls back to scalar SoftwareRasterizer only if built without AVX-512 support.
BRUTE_API void fillRectSimd(PixelBuffer& target, const Rect& rect, std::uint32_t srcBgra, const Rect* clipRect = nullptr);

BRUTE_API void fillRoundedRectSimd(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    std::uint32_t fillBgra,
    float borderWidth = 0.0f,
    std::uint32_t borderBgra = 0,
    const Rect* clipRect = nullptr);

BRUTE_API void fillLinearGradientSimd(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    float angleDegrees,
    std::uint32_t startBgra,
    std::uint32_t endBgra,
    float borderWidth = 0.0f,
    std::uint32_t borderBgra = 0,
    const Rect* clipRect = nullptr);

BRUTE_API void blitGlyphSimd(
    PixelBuffer& target,
    int destX,
    int destY,
    const GlyphBitmap& glyph,
    std::uint32_t srcBgra,
    const Rect* clipRect = nullptr);

BRUTE_API void blendBufferSimd(
    PixelBuffer& target,
    const Rect& dstRect,
    const PixelBuffer& src,
    int srcX = 0,
    int srcY = 0,
    const Rect* clipRect = nullptr);

// Returns the instruction set compiled into this binary (e.g. "AVX-512BW" or "Scalar").
BRUTE_API const char* getRasterizerIsaName();

} // namespace Brute
