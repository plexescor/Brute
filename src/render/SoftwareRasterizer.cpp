#include <Brute/render/SoftwareRasterizer.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/Types.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace Brute {

namespace {

Rect effectiveClip(const PixelBuffer& target, const Rect* clipRect) {
    const Rect targetBounds{0, 0, target.width, target.height};
    if (!clipRect) {
        return targetBounds;
    }
    return intersectRect(targetBounds, *clipRect);
}

float roundedRectSdf(float px, float py, float cx, float cy, float halfW, float halfH, float radius) {
    const float qx = std::fabs(px - cx) - (halfW - radius);
    const float qy = std::fabs(py - cy) - (halfH - radius);
    const float ox = std::max(qx, 0.0f);
    const float oy = std::max(qy, 0.0f);
    const float outsideDist = std::sqrt(ox * ox + oy * oy);
    const float insideDist = std::min(std::max(qx, qy), 0.0f);
    return outsideDist + insideDist - radius;
}

std::uint32_t scaleAlpha(std::uint32_t bgra, float coverage) {
    const std::uint32_t a = (bgra >> 24) & 0xFFu;
    const std::uint32_t scaledA = static_cast<std::uint32_t>(static_cast<float>(a) * coverage + 0.5f);
    return (scaledA << 24) | (bgra & 0x00FFFFFFu);
}

std::uint32_t lerpBgra(std::uint32_t a, std::uint32_t b, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    auto lerpChan = [&](int shift) -> std::uint8_t {
        const float ca = static_cast<float>((a >> shift) & 0xFFu);
        const float cb = static_cast<float>((b >> shift) & 0xFFu);
        return static_cast<std::uint8_t>(std::clamp(ca + (cb - ca) * clamped + 0.5f, 0.0f, 255.0f));
    };
    return packBgra(lerpChan(16), lerpChan(8), lerpChan(0), lerpChan(24));
}

std::uint32_t compositeRoundedPixel(
    std::uint32_t dst,
    float dist,
    std::uint32_t fillBgra,
    float borderWidth,
    std::uint32_t borderBgra) {
    const float outerCov = std::clamp(0.5f - dist, 0.0f, 1.0f);
    if (outerCov <= 0.0f) {
        return dst;
    }

    const bool hasBorder = borderWidth > 0.0f && (((borderBgra >> 24) & 0xFFu) > 0u);
    if (!hasBorder) {
        const std::uint32_t fillA = (fillBgra >> 24) & 0xFFu;
        if (fillA == 0u) {
            return dst;
        }
        return blendPixel(dst, scaleAlpha(fillBgra, outerCov));
    }

    const float innerCov = std::clamp(0.5f - (dist + borderWidth), 0.0f, 1.0f);
    std::uint32_t out = dst;
    if (innerCov > 0.0f && (((fillBgra >> 24) & 0xFFu) > 0u)) {
        out = blendPixel(out, scaleAlpha(fillBgra, innerCov));
    }
    const float borderCov = std::max(0.0f, outerCov - innerCov);
    if (borderCov > 0.0f) {
        out = blendPixel(out, scaleAlpha(borderBgra, borderCov));
    }
    return out;
}

} // namespace

void fillRect(PixelBuffer& target, const Rect& rect, std::uint32_t srcBgra, const Rect* clipRect) {
    if (target.isEmpty() || rect.isEmpty()) {
        return;
    }

    const std::uint32_t srcA = (srcBgra >> 24) & 0xFFu;
    if (srcA == 0u) {
        return;
    }

    const Rect clipped = intersectRect(rect, effectiveClip(target, clipRect));
    if (clipped.isEmpty()) {
        return;
    }

    const int left = clipped.x;
    const int top = clipped.y;
    const int right = clipped.x + clipped.width;
    const int bottom = clipped.y + clipped.height;

    if (srcA == 255u) {
        for (int y = top; y < bottom; ++y) {
            std::uint32_t* row = target.pixels.data() +
                                 static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
            std::fill(row + left, row + right, srcBgra);
        }
        return;
    }

    for (int y = top; y < bottom; ++y) {
        std::uint32_t* row = target.pixels.data() +
                             static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        for (int x = left; x < right; ++x) {
            row[x] = blendPixel(row[x], srcBgra);
        }
    }
}

void fillRoundedRect(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    std::uint32_t fillBgra,
    float borderWidth,
    std::uint32_t borderBgra,
    const Rect* clipRect) {
    if (target.isEmpty() || rect.isEmpty()) {
        return;
    }

    const bool hasFill = ((fillBgra >> 24) & 0xFFu) > 0u;
    const bool hasBorder = borderWidth > 0.0f && (((borderBgra >> 24) & 0xFFu) > 0u);
    if (!hasFill && !hasBorder) {
        return;
    }

    if (radius <= 0.0f && !hasBorder) {
        fillRect(target, rect, fillBgra, clipRect);
        return;
    }

    const Rect clipped = intersectRect(rect, effectiveClip(target, clipRect));
    if (clipped.isEmpty()) {
        return;
    }

    const float halfW = static_cast<float>(rect.width) * 0.5f;
    const float halfH = static_cast<float>(rect.height) * 0.5f;
    const float cx = static_cast<float>(rect.x) + halfW;
    const float cy = static_cast<float>(rect.y) + halfH;
    const float clampedRadius = std::clamp(radius, 0.0f, std::min(halfW, halfH));
    const float clampedBorder = std::max(0.0f, borderWidth);

    for (int y = clipped.y; y < clipped.y + clipped.height; ++y) {
        std::uint32_t* row = target.pixels.data() +
                             static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        const float py = static_cast<float>(y) + 0.5f;
        for (int x = clipped.x; x < clipped.x + clipped.width; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float dist = roundedRectSdf(px, py, cx, cy, halfW, halfH, clampedRadius);
            row[x] = compositeRoundedPixel(row[x], dist, fillBgra, clampedBorder, borderBgra);
        }
    }
}

void fillLinearGradient(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    float angleDegrees,
    std::uint32_t startBgra,
    std::uint32_t endBgra,
    float borderWidth,
    std::uint32_t borderBgra,
    const Rect* clipRect) {
    if (target.isEmpty() || rect.isEmpty()) {
        return;
    }

    const Rect clipped = intersectRect(rect, effectiveClip(target, clipRect));
    if (clipped.isEmpty()) {
        return;
    }

    const float halfW = static_cast<float>(rect.width) * 0.5f;
    const float halfH = static_cast<float>(rect.height) * 0.5f;
    const float cx = static_cast<float>(rect.x) + halfW;
    const float cy = static_cast<float>(rect.y) + halfH;
    const float clampedRadius = std::clamp(radius, 0.0f, std::min(halfW, halfH));
    const float clampedBorder = std::max(0.0f, borderWidth);

    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
    const float rad = angleDegrees * kDegToRad;
    const float dirX = std::sin(rad);
    const float dirY = -std::cos(rad);
    const float span = std::max(1.0f, std::fabs(dirX) * static_cast<float>(rect.width) +
                                          std::fabs(dirY) * static_cast<float>(rect.height));
    const float invSpan = 1.0f / span;

    for (int y = clipped.y; y < clipped.y + clipped.height; ++y) {
        std::uint32_t* row = target.pixels.data() +
                             static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        const float py = static_cast<float>(y) + 0.5f;
        const float yTerm = (py - cy) * dirY;
        for (int x = clipped.x; x < clipped.x + clipped.width; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float rx = px - cx;
            const float t = (rx * dirX + yTerm) * invSpan + 0.5f;
            const std::uint32_t gradColor = lerpBgra(startBgra, endBgra, t);

            if (clampedRadius <= 0.0f && clampedBorder <= 0.0f) {
                row[x] = blendPixel(row[x], gradColor);
            } else {
                const float dist = roundedRectSdf(px, py, cx, cy, halfW, halfH, clampedRadius);
                row[x] = compositeRoundedPixel(row[x], dist, gradColor, clampedBorder, borderBgra);
            }
        }
    }
}

void blitGlyph(
    PixelBuffer& target,
    int destX,
    int destY,
    const GlyphBitmap& glyph,
    std::uint32_t srcBgra,
    const Rect* clipRect) {
    if (target.isEmpty() || glyph.width <= 0 || glyph.height <= 0 || glyph.coverage.empty()) {
        return;
    }

    const std::uint32_t srcA = (srcBgra >> 24) & 0xFFu;
    if (srcA == 0u) {
        return;
    }

    const Rect glyphBounds{destX, destY, glyph.width, glyph.height};
    const Rect clipped = intersectRect(glyphBounds, effectiveClip(target, clipRect));
    if (clipped.isEmpty()) {
        return;
    }

    const int clipLeft = clipped.x;
    const int clipTop = clipped.y;
    const int clipRight = clipped.x + clipped.width;
    const int clipBottom = clipped.y + clipped.height;
    const std::uint32_t rgb = srcBgra & 0x00FFFFFFu;

    for (int y = clipTop; y < clipBottom; ++y) {
        std::uint32_t* dstRow = target.pixels.data() +
                                static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        const std::uint8_t* srcRow = glyph.coverage.data() +
                                     static_cast<std::size_t>(y - destY) * static_cast<std::size_t>(glyph.width);

        for (int x = clipLeft; x < clipRight; ++x) {
            const std::uint32_t coverage = srcRow[x - destX];
            if (coverage == 0u) {
                continue;
            }
            const std::uint32_t effectiveA = (srcA * coverage + 127u) / 255u;
            if (effectiveA == 0u) {
                continue;
            }
            dstRow[x] = blendPixel(dstRow[x], (effectiveA << 24) | rgb);
        }
    }
}

void blendBuffer(
    PixelBuffer& target,
    const Rect& dstRect,
    const PixelBuffer& src,
    int srcX,
    int srcY,
    const Rect* clipRect) {
    if (target.isEmpty() || dstRect.isEmpty() || src.isEmpty()) {
        return;
    }

    const Rect bounds = effectiveClip(target, clipRect);
    if (bounds.isEmpty()) {
        return;
    }

    const Rect clipped = intersectRect(dstRect, bounds);
    if (clipped.isEmpty()) {
        return;
    }

    std::int64_t copyLeft = clipped.x;
    std::int64_t copyTop = clipped.y;
    std::int64_t copyRight = static_cast<std::int64_t>(clipped.x) + static_cast<std::int64_t>(clipped.width);
    std::int64_t copyBottom = static_cast<std::int64_t>(clipped.y) + static_cast<std::int64_t>(clipped.height);

    std::int64_t startSrcX = static_cast<std::int64_t>(srcX) + (copyLeft - dstRect.x);
    std::int64_t startSrcY = static_cast<std::int64_t>(srcY) + (copyTop - dstRect.y);

    // Clip against source left/top edges, advancing destination origin accordingly.
    if (startSrcX < 0) {
        copyLeft -= startSrcX;
        startSrcX = 0;
    }
    if (startSrcY < 0) {
        copyTop -= startSrcY;
        startSrcY = 0;
    }

    const std::int64_t availableSrcWidth = static_cast<std::int64_t>(src.width) - startSrcX;
    const std::int64_t availableSrcHeight = static_cast<std::int64_t>(src.height) - startSrcY;
    if (availableSrcWidth <= 0 || availableSrcHeight <= 0) {
        return;
    }

    copyRight = std::min<std::int64_t>(copyRight, copyLeft + availableSrcWidth);
    copyBottom = std::min<std::int64_t>(copyBottom, copyTop + availableSrcHeight);

    if (copyLeft >= copyRight || copyTop >= copyBottom) {
        return;
    }

    const int width = static_cast<int>(copyRight - copyLeft);
    const int height = static_cast<int>(copyBottom - copyTop);
    const int dstX0 = static_cast<int>(copyLeft);
    const int dstY0 = static_cast<int>(copyTop);
    const int srcX0 = static_cast<int>(startSrcX);
    const int srcY0 = static_cast<int>(startSrcY);

    for (int row = 0; row < height; ++row) {
        std::uint32_t* dstRow = target.pixels.data() +
                                static_cast<std::size_t>(dstY0 + row) * static_cast<std::size_t>(target.width) +
                                static_cast<std::size_t>(dstX0);
        const std::uint32_t* srcRow = src.pixels.data() +
                                      static_cast<std::size_t>(srcY0 + row) * static_cast<std::size_t>(src.width) +
                                      static_cast<std::size_t>(srcX0);

        for (int col = 0; col < width; ++col) {
            dstRow[col] = blendPixel(dstRow[col], srcRow[col]);
        }
    }
}

} // namespace Brute
