#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>

#include <cstdint>

namespace Brute {

struct GlyphBitmap;
struct Rect;

// Scalar source-over alpha blend for straight-alpha BGRA8888 pixels.
// Byte layout on little-endian: byte 0 = B, byte 1 = G, byte 2 = R, byte 3 = A.
constexpr std::uint32_t blendPixel(std::uint32_t dstBgra, std::uint32_t srcBgra) {
    const std::uint32_t srcA = (srcBgra >> 24) & 0xFFu;
    if (srcA == 0u) {
        return dstBgra;
    }
    if (srcA == 255u) {
        return srcBgra;
    }

    const std::uint32_t invA = 255u - srcA;

    const std::uint32_t srcB = srcBgra & 0xFFu;
    const std::uint32_t srcG = (srcBgra >> 8) & 0xFFu;
    const std::uint32_t srcR = (srcBgra >> 16) & 0xFFu;

    const std::uint32_t dstB = dstBgra & 0xFFu;
    const std::uint32_t dstG = (dstBgra >> 8) & 0xFFu;
    const std::uint32_t dstR = (dstBgra >> 16) & 0xFFu;
    const std::uint32_t dstA = (dstBgra >> 24) & 0xFFu;

    const std::uint32_t outB = (srcB * srcA + dstB * invA + 127u) / 255u;
    const std::uint32_t outG = (srcG * srcA + dstG * invA + 127u) / 255u;
    const std::uint32_t outR = (srcR * srcA + dstR * invA + 127u) / 255u;
    const std::uint32_t outA = srcA + (dstA * invA + 127u) / 255u;

    return (outA << 24) | (outR << 16) | (outG << 8) | outB;
}

// Scalar software rectangle fill with bounds clipping and source-over alpha blending.
BRUTE_API void fillRect(PixelBuffer& target, const Rect& rect, std::uint32_t srcBgra, const Rect* clipRect = nullptr);

// Scalar anti-aliased rounded rectangle fill with optional border stroke.
BRUTE_API void fillRoundedRect(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    std::uint32_t fillBgra,
    float borderWidth = 0.0f,
    std::uint32_t borderBgra = 0,
    const Rect* clipRect = nullptr);

// Scalar anti-aliased rounded linear gradient fill (CSS angleDegrees: 0=up, 90=right, 180=down).
BRUTE_API void fillLinearGradient(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    float angleDegrees,
    std::uint32_t startBgra,
    std::uint32_t endBgra,
    float borderWidth = 0.0f,
    std::uint32_t borderBgra = 0,
    const Rect* clipRect = nullptr);

// Scalar alpha-masked glyph blit using a cached 8-bit coverage bitmap.
BRUTE_API void blitGlyph(
    PixelBuffer& target,
    int destX,
    int destY,
    const GlyphBitmap& glyph,
    std::uint32_t srcBgra,
    const Rect* clipRect = nullptr);

// Scalar source-over alpha blend of a region of src onto target at dstRect.
BRUTE_API void blendBuffer(
    PixelBuffer& target,
    const Rect& dstRect,
    const PixelBuffer& src,
    int srcX = 0,
    int srcY = 0,
    const Rect* clipRect = nullptr);

} // namespace Brute
