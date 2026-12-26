#include <Brute/render/SimdRasterizer.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/SoftwareRasterizer.hpp>
#include <Brute/render/Types.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>

#if defined(__AVX512BW__) && defined(__AVX512F__)
#define BRUTE_USE_AVX512 1
#include <immintrin.h>
#else
#define BRUTE_USE_AVX512 0
#endif

namespace Brute {

namespace {

Rect effectiveClip(const PixelBuffer& target, const Rect* clipRect) {
    const Rect targetBounds{0, 0, target.width, target.height};
    if (!clipRect) {
        return targetBounds;
    }
    return intersectRect(targetBounds, *clipRect);
}

#if BRUTE_USE_AVX512

// Exact integer division by 255 with round-to-nearest for uint16 values in [0, 65025]:
//   (x + 128 + ((x + 128) >> 8)) >> 8  ==  (x + 127) / 255
inline __m512i div255RoundEpi16(__m512i x) {
    const __m512i bias = _mm512_set1_epi16(128);
    const __m512i sum = _mm512_add_epi16(x, bias);
    const __m512i shifted = _mm512_srli_epi16(sum, 8);
    return _mm512_srli_epi16(_mm512_add_epi16(sum, shifted), 8);
}

// Blends 8 unpacked uint16 BGRA pixels (32 lanes):
// src16 has B, G, R in [0, 255] and A forced to 255 so the exact same formula
// produces outA = srcA + div255(dstA * (255 - srcA)).
inline __m512i blend8Unpacked(__m512i dst16, __m512i src16, __m512i srcA16, __m512i invA16) {
    const __m512i srcProd = _mm512_mullo_epi16(src16, srcA16);
    const __m512i dstProd = _mm512_mullo_epi16(dst16, invA16);
    return div255RoundEpi16(_mm512_add_epi16(srcProd, dstProd));
}

// Broadcasts each pixel's 16-bit alpha lane (index 3 of each 4-lane group) to all 4 channels.
inline __m512i broadcastAlphaEpi16(__m512i pixels16) {
    const __m512i lo = _mm512_shufflelo_epi16(pixels16, _MM_SHUFFLE(3, 3, 3, 3));
    return _mm512_shufflehi_epi16(lo, _MM_SHUFFLE(3, 3, 3, 3));
}

#endif // BRUTE_USE_AVX512

} // namespace

const char* getRasterizerIsaName() {
#if BRUTE_USE_AVX512
    return "AVX-512BW";
#else
    return "Scalar (AVX-512 not enabled)";
#endif
}

void fillRectSimd(PixelBuffer& target, const Rect& rect, std::uint32_t srcBgra, const Rect* clipRect) {
#if !BRUTE_USE_AVX512
    fillRect(target, rect, srcBgra, clipRect);
#else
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
        const __m512i solidVec = _mm512_set1_epi32(static_cast<int>(srcBgra));
        for (int y = top; y < bottom; ++y) {
            std::uint32_t* row = target.pixels.data() +
                                 static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
            int x = left;
            for (; x + 16 <= right; x += 16) {
                _mm512_storeu_si512(reinterpret_cast<void*>(row + x), solidVec);
            }
            for (; x < right; ++x) {
                row[x] = srcBgra;
            }
        }
        return;
    }

    const std::uint32_t invA = 255u - srcA;
    const std::uint32_t srcB = srcBgra & 0xFFu;
    const std::uint32_t srcG = (srcBgra >> 8) & 0xFFu;
    const std::uint32_t srcR = (srcBgra >> 16) & 0xFFu;

    // Precompute src * srcA per channel (alpha lane uses 255 * srcA for source-over alpha).
    const __m512i srcTerm = _mm512_setr_epi16(
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA),
        static_cast<short>(srcB * srcA), static_cast<short>(srcG * srcA),
        static_cast<short>(srcR * srcA), static_cast<short>(255u * srcA));
    const __m512i invAVec = _mm512_set1_epi16(static_cast<short>(invA));
    const __m512i zero = _mm512_setzero_si512();

    for (int y = top; y < bottom; ++y) {
        std::uint32_t* row = target.pixels.data() +
                             static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        int x = left;
        for (; x + 16 <= right; x += 16) {
            const __m512i dst = _mm512_loadu_si512(reinterpret_cast<const void*>(row + x));
            const __m512i dstLo = _mm512_unpacklo_epi8(dst, zero);
            const __m512i dstHi = _mm512_unpackhi_epi8(dst, zero);

            const __m512i outLo = div255RoundEpi16(_mm512_add_epi16(srcTerm, _mm512_mullo_epi16(dstLo, invAVec)));
            const __m512i outHi = div255RoundEpi16(_mm512_add_epi16(srcTerm, _mm512_mullo_epi16(dstHi, invAVec)));

            const __m512i packed = _mm512_packus_epi16(outLo, outHi);
            _mm512_storeu_si512(reinterpret_cast<void*>(row + x), packed);
        }
        for (; x < right; ++x) {
            row[x] = blendPixel(row[x], srcBgra);
        }
    }
#endif
}

void fillRoundedRectSimd(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    std::uint32_t fillBgra,
    float borderWidth,
    std::uint32_t borderBgra,
    const Rect* clipRect) {
#if !BRUTE_USE_AVX512
    fillRoundedRect(target, rect, radius, fillBgra, borderWidth, borderBgra, clipRect);
#else
    if (target.isEmpty() || rect.isEmpty()) {
        return;
    }

    const bool hasFill = ((fillBgra >> 24) & 0xFFu) > 0u;
    const bool hasBorder = borderWidth > 0.0f && (((borderBgra >> 24) & 0xFFu) > 0u);
    if (!hasFill && !hasBorder) {
        return;
    }

    if (radius <= 0.0f && !hasBorder) {
        fillRectSimd(target, rect, fillBgra, clipRect);
        return;
    }

    const Rect clipped = intersectRect(rect, effectiveClip(target, clipRect));
    if (clipped.isEmpty()) {
        return;
    }

    const float halfW = static_cast<float>(rect.width) * 0.5f;
    const float halfH = static_cast<float>(rect.height) * 0.5f;
    const float clampedRadius = std::clamp(radius, 0.0f, std::min(halfW, halfH));
    const float clampedBorder = std::max(0.0f, borderWidth);

    // Fast interior region guaranteed to have outerCov == 1.0 && innerCov == 1.0:
    // blast directly with AVX-512 fillRectSimd, and only SDF-shade the perimeter bands.
    const int insetX = static_cast<int>(std::ceil(clampedRadius + clampedBorder + 1.0f));
    const int insetY = static_cast<int>(std::ceil(clampedBorder + 1.0f));
    const int innerLeft = rect.x + insetX;
    const int innerRight = rect.x + rect.width - insetX;
    const int innerTop = rect.y + insetY;
    const int innerBottom = rect.y + rect.height - insetY;

    const Rect interior = intersectRect(
        {innerLeft, innerTop, std::max(0, innerRight - innerLeft), std::max(0, innerBottom - innerTop)},
        clipped);

    if (interior.isEmpty() || !hasFill) {
        fillRoundedRect(target, rect, radius, fillBgra, borderWidth, borderBgra, clipRect);
        return;
    }

    fillRectSimd(target, interior, fillBgra, clipRect);

    // Top band (above interior)
    if (clipped.y < interior.y) {
        const Rect topBand{clipped.x, clipped.y, clipped.width, interior.y - clipped.y};
        fillRoundedRect(target, rect, radius, fillBgra, borderWidth, borderBgra, &topBand);
    }
    // Bottom band (below interior)
    const int clippedBottom = clipped.y + clipped.height;
    const int interiorBottom = interior.y + interior.height;
    if (clippedBottom > interiorBottom) {
        const Rect botBand{clipped.x, interiorBottom, clipped.width, clippedBottom - interiorBottom};
        fillRoundedRect(target, rect, radius, fillBgra, borderWidth, borderBgra, &botBand);
    }
    // Left band (beside interior)
    if (clipped.x < interior.x) {
        const Rect leftBand{clipped.x, interior.y, interior.x - clipped.x, interior.height};
        fillRoundedRect(target, rect, radius, fillBgra, borderWidth, borderBgra, &leftBand);
    }
    // Right band (beside interior)
    const int clippedRight = clipped.x + clipped.width;
    const int interiorRight = interior.x + interior.width;
    if (clippedRight > interiorRight) {
        const Rect rightBand{interiorRight, interior.y, clippedRight - interiorRight, interior.height};
        fillRoundedRect(target, rect, radius, fillBgra, borderWidth, borderBgra, &rightBand);
    }
#endif
}

void fillLinearGradientSimd(
    PixelBuffer& target,
    const Rect& rect,
    float radius,
    float angleDegrees,
    std::uint32_t startBgra,
    std::uint32_t endBgra,
    float borderWidth,
    std::uint32_t borderBgra,
    const Rect* clipRect) {
#if !BRUTE_USE_AVX512
    fillLinearGradient(target, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, clipRect);
#else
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

    // Solid interior fast path for unrounded/borderless gradient (or inner flat region).
    const int inset = (clampedRadius <= 0.0f && clampedBorder <= 0.0f)
                          ? 0
                          : static_cast<int>(std::ceil(clampedRadius + clampedBorder + 1.0f));
    const int innerLeft = rect.x + inset;
    const int innerRight = rect.x + rect.width - inset;
    const int innerTop = rect.y + ((clampedRadius <= 0.0f && clampedBorder <= 0.0f)
                                       ? 0
                                       : static_cast<int>(std::ceil(clampedBorder + 1.0f)));
    const int innerBottom = rect.y + rect.height -
                            ((clampedRadius <= 0.0f && clampedBorder <= 0.0f)
                                 ? 0
                                 : static_cast<int>(std::ceil(clampedBorder + 1.0f)));

    const Rect interior = intersectRect(
        {innerLeft, innerTop, std::max(0, innerRight - innerLeft), std::max(0, innerBottom - innerTop)},
        clipped);

    if (interior.isEmpty()) {
        fillLinearGradient(target, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, clipRect);
        return;
    }

    const __m512 sb = _mm512_set1_ps(static_cast<float>(startBgra & 0xFFu));
    const __m512 sg = _mm512_set1_ps(static_cast<float>((startBgra >> 8) & 0xFFu));
    const __m512 sr = _mm512_set1_ps(static_cast<float>((startBgra >> 16) & 0xFFu));
    const __m512 sa = _mm512_set1_ps(static_cast<float>((startBgra >> 24) & 0xFFu));

    const __m512 db = _mm512_sub_ps(_mm512_set1_ps(static_cast<float>(endBgra & 0xFFu)), sb);
    const __m512 dg = _mm512_sub_ps(_mm512_set1_ps(static_cast<float>((endBgra >> 8) & 0xFFu)), sg);
    const __m512 dr = _mm512_sub_ps(_mm512_set1_ps(static_cast<float>((endBgra >> 16) & 0xFFu)), sr);
    const __m512 da = _mm512_sub_ps(_mm512_set1_ps(static_cast<float>((endBgra >> 24) & 0xFFu)), sa);

    const __m512 vec0 = _mm512_setzero_ps();
    const __m512 vec1 = _mm512_set1_ps(1.0f);
    const __m512 vecHalf = _mm512_set1_ps(0.5f);
    const __m512 vec255 = _mm512_set1_ps(255.0f);
    const __m512 invSpan = _mm512_set1_ps(1.0f / span);
    const __m512 dxStep = _mm512_set1_ps(dirX);
    const __m512 laneOffsets = _mm512_setr_ps(
        0.5f, 1.5f, 2.5f, 3.5f, 4.5f, 5.5f, 6.5f, 7.5f,
        8.5f, 9.5f, 10.5f, 11.5f, 12.5f, 13.5f, 14.5f, 15.5f);

    const __m512i zeroI = _mm512_setzero_si512();
    const __m512i vec255I = _mm512_set1_epi16(255);
    const __m512i alphaForce255Mask = _mm512_set1_epi32(static_cast<int>(0xFF000000u));

    for (int y = interior.y; y < interior.y + interior.height; ++y) {
        std::uint32_t* row = target.pixels.data() +
                             static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        const float yTerm = ((static_cast<float>(y) + 0.5f) - cy) * dirY;

        int x = interior.x;
        for (; x + 16 <= interior.x + interior.width; x += 16) {
            const __m512 rx = _mm512_sub_ps(_mm512_add_ps(_mm512_set1_ps(static_cast<float>(x)), laneOffsets),
                                            _mm512_set1_ps(cx));
            const __m512 tRaw = _mm512_add_ps(
                _mm512_mul_ps(_mm512_add_ps(_mm512_mul_ps(rx, dxStep), _mm512_set1_ps(yTerm)), invSpan),
                vecHalf);
            const __m512 t = _mm512_min_ps(vec1, _mm512_max_ps(vec0, tRaw));

            const __m512 cb = _mm512_min_ps(vec255, _mm512_max_ps(vec0, _mm512_add_ps(_mm512_add_ps(sb, _mm512_mul_ps(db, t)), vecHalf)));
            const __m512 cg = _mm512_min_ps(vec255, _mm512_max_ps(vec0, _mm512_add_ps(_mm512_add_ps(sg, _mm512_mul_ps(dg, t)), vecHalf)));
            const __m512 cr = _mm512_min_ps(vec255, _mm512_max_ps(vec0, _mm512_add_ps(_mm512_add_ps(sr, _mm512_mul_ps(dr, t)), vecHalf)));
            const __m512 ca = _mm512_min_ps(vec255, _mm512_max_ps(vec0, _mm512_add_ps(_mm512_add_ps(sa, _mm512_mul_ps(da, t)), vecHalf)));

            const __m512i ib = _mm512_cvttps_epi32(cb);
            const __m512i ig = _mm512_slli_epi32(_mm512_cvttps_epi32(cg), 8);
            const __m512i ir = _mm512_slli_epi32(_mm512_cvttps_epi32(cr), 16);
            const __m512i ia = _mm512_slli_epi32(_mm512_cvttps_epi32(ca), 24);
            const __m512i srcVec = _mm512_or_si512(_mm512_or_si512(ib, ig), _mm512_or_si512(ir, ia));

            const __m512i dstVec = _mm512_loadu_si512(reinterpret_cast<const void*>(row + x));
            const __m512i srcForAlpha = _mm512_or_si512(srcVec, alphaForce255Mask);
            const __m512i srcLo = _mm512_unpacklo_epi8(srcVec, zeroI);
            const __m512i srcHi = _mm512_unpackhi_epi8(srcVec, zeroI);
            const __m512i srcLoRgbA255 = _mm512_unpacklo_epi8(srcForAlpha, zeroI);
            const __m512i srcHiRgbA255 = _mm512_unpackhi_epi8(srcForAlpha, zeroI);
            const __m512i dstLo = _mm512_unpacklo_epi8(dstVec, zeroI);
            const __m512i dstHi = _mm512_unpackhi_epi8(dstVec, zeroI);
            const __m512i srcALo = broadcastAlphaEpi16(srcLo);
            const __m512i srcAHi = broadcastAlphaEpi16(srcHi);
            const __m512i invALo = _mm512_sub_epi16(vec255I, srcALo);
            const __m512i invAHi = _mm512_sub_epi16(vec255I, srcAHi);

            const __m512i outLo = blend8Unpacked(dstLo, srcLoRgbA255, srcALo, invALo);
            const __m512i outHi = blend8Unpacked(dstHi, srcHiRgbA255, srcAHi, invAHi);
            _mm512_storeu_si512(reinterpret_cast<void*>(row + x), _mm512_packus_epi16(outLo, outHi));
        }

        if (x < interior.x + interior.width) {
            const Rect tail{x, y, interior.x + interior.width - x, 1};
            fillLinearGradient(target, rect, 0.0f, angleDegrees, startBgra, endBgra, 0.0f, 0, &tail);
        }
    }

    if (clampedRadius <= 0.0f && clampedBorder <= 0.0f) {
        return;
    }

    if (clipped.y < interior.y) {
        const Rect topBand{clipped.x, clipped.y, clipped.width, interior.y - clipped.y};
        fillLinearGradient(target, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, &topBand);
    }
    const int clippedBottom = clipped.y + clipped.height;
    const int interiorBottom = interior.y + interior.height;
    if (clippedBottom > interiorBottom) {
        const Rect botBand{clipped.x, interiorBottom, clipped.width, clippedBottom - interiorBottom};
        fillLinearGradient(target, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, &botBand);
    }
    if (clipped.x < interior.x) {
        const Rect leftBand{clipped.x, interior.y, interior.x - clipped.x, interior.height};
        fillLinearGradient(target, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, &leftBand);
    }
    const int clippedRight = clipped.x + clipped.width;
    const int interiorRight = interior.x + interior.width;
    if (clippedRight > interiorRight) {
        const Rect rightBand{interiorRight, interior.y, clippedRight - interiorRight, interior.height};
        fillLinearGradient(target, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, &rightBand);
    }
#endif
}

void blendBufferSimd(
    PixelBuffer& target,
    const Rect& dstRect,
    const PixelBuffer& src,
    int srcX,
    int srcY,
    const Rect* clipRect) {
#if !BRUTE_USE_AVX512
    blendBuffer(target, dstRect, src, srcX, srcY, clipRect);
#else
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

    const __m512i zero = _mm512_setzero_si512();
    const __m512i vec255 = _mm512_set1_epi16(255);
    const __m512i alphaForce255Mask = _mm512_set1_epi32(static_cast<int>(0xFF000000u));

    for (int row = 0; row < height; ++row) {
        std::uint32_t* dstRow = target.pixels.data() +
                                static_cast<std::size_t>(dstY0 + row) * static_cast<std::size_t>(target.width) +
                                static_cast<std::size_t>(dstX0);
        const std::uint32_t* srcRow = src.pixels.data() +
                                      static_cast<std::size_t>(srcY0 + row) * static_cast<std::size_t>(src.width) +
                                      static_cast<std::size_t>(srcX0);

        int col = 0;
        for (; col + 16 <= width; col += 16) {
            const __m512i srcVec = _mm512_loadu_si512(reinterpret_cast<const void*>(srcRow + col));
            const __m512i dstVec = _mm512_loadu_si512(reinterpret_cast<const void*>(dstRow + col));

            const __m512i srcForAlpha = _mm512_or_si512(srcVec, alphaForce255Mask);

            const __m512i srcLo = _mm512_unpacklo_epi8(srcVec, zero);
            const __m512i srcHi = _mm512_unpackhi_epi8(srcVec, zero);
            const __m512i srcLoRgbA255 = _mm512_unpacklo_epi8(srcForAlpha, zero);
            const __m512i srcHiRgbA255 = _mm512_unpackhi_epi8(srcForAlpha, zero);

            const __m512i dstLo = _mm512_unpacklo_epi8(dstVec, zero);
            const __m512i dstHi = _mm512_unpackhi_epi8(dstVec, zero);

            const __m512i srcALo = broadcastAlphaEpi16(srcLo);
            const __m512i srcAHi = broadcastAlphaEpi16(srcHi);
            const __m512i invALo = _mm512_sub_epi16(vec255, srcALo);
            const __m512i invAHi = _mm512_sub_epi16(vec255, srcAHi);

            const __m512i outLo = blend8Unpacked(dstLo, srcLoRgbA255, srcALo, invALo);
            const __m512i outHi = blend8Unpacked(dstHi, srcHiRgbA255, srcAHi, invAHi);

            const __m512i packed = _mm512_packus_epi16(outLo, outHi);
            _mm512_storeu_si512(reinterpret_cast<void*>(dstRow + col), packed);
        }
        for (; col < width; ++col) {
            dstRow[col] = blendPixel(dstRow[col], srcRow[col]);
        }
    }
#endif
}

void blitGlyphSimd(
    PixelBuffer& target,
    int destX,
    int destY,
    const GlyphBitmap& glyph,
    std::uint32_t srcBgra,
    const Rect* clipRect) {
#if !BRUTE_USE_AVX512
    blitGlyph(target, destX, destY, glyph, srcBgra, clipRect);
#else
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
    const std::uint32_t srcB = srcBgra & 0xFFu;
    const std::uint32_t srcG = (srcBgra >> 8) & 0xFFu;
    const std::uint32_t srcR = (srcBgra >> 16) & 0xFFu;

    const __m512i zero = _mm512_setzero_si512();
    const __m512i vec255 = _mm512_set1_epi16(255);
    const __m512i srcA16 = _mm512_set1_epi16(static_cast<short>(srcA));
    const __m512i srcPixel16 = _mm512_setr_epi16(
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255,
        static_cast<short>(srcB), static_cast<short>(srcG), static_cast<short>(srcR), 255);

    // Shuffle indices for _mm512_unpacklo_epi8 / unpackhi_epi8 lane order:
    // unpacklo_epi8 places bytes 0..3 and 8..11 in each 128-bit lane!
    // To replicate each pixel's coverage byte (0..15) across its 4 uint16 lanes,
    // use per-pixel permutation from the 16 widened uint16 coverage values:
    const __m512i covBroadcastLo = _mm512_setr_epi16(
        0, 0, 0, 0, 1, 1, 1, 1,
        4, 4, 4, 4, 5, 5, 5, 5,
        8, 8, 8, 8, 9, 9, 9, 9,
        12, 12, 12, 12, 13, 13, 13, 13);
    const __m512i covBroadcastHi = _mm512_setr_epi16(
        2, 2, 2, 2, 3, 3, 3, 3,
        6, 6, 6, 6, 7, 7, 7, 7,
        10, 10, 10, 10, 11, 11, 11, 11,
        14, 14, 14, 14, 15, 15, 15, 15);

    for (int y = clipTop; y < clipBottom; ++y) {
        std::uint32_t* dstRow = target.pixels.data() +
                                static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width);
        const std::uint8_t* srcRow = glyph.coverage.data() +
                                     static_cast<std::size_t>(y - destY) * static_cast<std::size_t>(glyph.width);

        int x = clipLeft;
        for (; x + 16 <= clipRight; x += 16) {
            const __m128i cov8 = _mm_loadu_si128(reinterpret_cast<const __m128i*>(srcRow + (x - destX)));
            if (_mm_testz_si128(cov8, cov8)) {
                continue;
            }

            // Expand 16 coverage bytes to 16 uint16 values in the lower 256 bits of __m512i.
            const __m256i cov16_256 = _mm256_cvtepu8_epi16(cov8);
            const __m512i cov16 = _mm512_castsi256_si512(cov16_256);

            // Compute effective alpha = div255(srcA * coverage) for all 16 pixels at once.
            const __m512i effA16 = div255RoundEpi16(_mm512_mullo_epi16(cov16, srcA16));

            // Match _mm512_unpacklo_epi8 / _mm512_unpackhi_epi8 lane order of dst.
            const __m512i effALo = _mm512_permutexvar_epi16(covBroadcastLo, effA16);
            const __m512i effAHi = _mm512_permutexvar_epi16(covBroadcastHi, effA16);
            const __m512i invALo = _mm512_sub_epi16(vec255, effALo);
            const __m512i invAHi = _mm512_sub_epi16(vec255, effAHi);

            const __m512i dstVec = _mm512_loadu_si512(reinterpret_cast<const void*>(dstRow + x));
            const __m512i dstLo = _mm512_unpacklo_epi8(dstVec, zero);
            const __m512i dstHi = _mm512_unpackhi_epi8(dstVec, zero);

            const __m512i outLo = blend8Unpacked(dstLo, srcPixel16, effALo, invALo);
            const __m512i outHi = blend8Unpacked(dstHi, srcPixel16, effAHi, invAHi);

            const __m512i packed = _mm512_packus_epi16(outLo, outHi);
            _mm512_storeu_si512(reinterpret_cast<void*>(dstRow + x), packed);
        }
        for (; x < clipRight; ++x) {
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
#endif
}

} // namespace Brute
