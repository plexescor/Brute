#include <Brute/render/GlyphCache.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <limits>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace Brute {

namespace {

int normalizeFontWeight(int weight) {
    return std::clamp(weight, 100, 900);
}

} // namespace

GlyphCache::GlyphCache() = default;

GlyphCache::~GlyphCache() = default;

GlyphCache::GlyphCache(GlyphCache&&) noexcept = default;

GlyphCache& GlyphCache::operator=(GlyphCache&&) noexcept = default;

bool GlyphCache::loadFontFile(const std::string& filePath, int fontWeight) {
    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file) {
        return false;
    }

    const std::streamsize fileSize = file.tellg();
    if (fileSize <= 0) {
        return false;
    }

    file.seekg(0, std::ios::beg);
    std::vector<std::uint8_t> buffer(static_cast<std::size_t>(fileSize));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), fileSize)) {
        return false;
    }

    return loadFontMemory(std::move(buffer), fontWeight);
}

bool GlyphCache::loadFontMemory(std::vector<std::uint8_t> fontData, int fontWeight) {
    if (fontData.empty()) {
        return false;
    }

    auto newFontInfo = std::make_unique<stbtt_fontinfo>();
    const int fontOffset = stbtt_GetFontOffsetForIndex(fontData.data(), 0);
    if (fontOffset < 0) {
        return false;
    }

    if (!stbtt_InitFont(newFontInfo.get(), fontData.data(), fontOffset)) {
        return false;
    }

    const int normalizedWeight = normalizeFontWeight(fontWeight);
    FontEntry entry;
    entry.fontData = std::move(fontData);
    entry.fontInfo = std::move(newFontInfo);

    fonts_[normalizedWeight] = std::move(entry);
    clearCache();
    return true;
}

bool GlyphCache::isLoaded() const {
    return !fonts_.empty();
}

const GlyphCache::FontEntry* GlyphCache::resolveFont(int requestedWeight, int& outResolvedWeight) const {
    if (fonts_.empty()) {
        outResolvedWeight = 400;
        return nullptr;
    }

    const int target = normalizeFontWeight(requestedWeight);
    const auto exact = fonts_.find(target);
    if (exact != fonts_.end()) {
        outResolvedWeight = target;
        return &exact->second;
    }

    const FontEntry* best = nullptr;
    int bestDiff = std::numeric_limits<int>::max();
    int bestWeight = 400;
    for (const auto& [weight, entry] : fonts_) {
        const int diff = std::abs(weight - target);
        if (diff < bestDiff || (diff == bestDiff && weight < bestWeight)) {
            bestDiff = diff;
            bestWeight = weight;
            best = &entry;
        }
    }

    outResolvedWeight = bestWeight;
    return best;
}

FontMetrics GlyphCache::getMetrics(int pixelHeight, int fontWeight) const {
    FontMetrics metrics{};
    if (pixelHeight <= 0) {
        return metrics;
    }

    int resolvedWeight = 400;
    const FontEntry* entry = resolveFont(fontWeight, resolvedWeight);
    if (!entry || !entry->fontInfo) {
        return metrics;
    }

    const float scale = stbtt_ScaleForPixelHeight(entry->fontInfo.get(), static_cast<float>(pixelHeight));
    int rawAscent = 0;
    int rawDescent = 0;
    int rawLineGap = 0;
    stbtt_GetFontVMetrics(entry->fontInfo.get(), &rawAscent, &rawDescent, &rawLineGap);

    metrics.ascent = static_cast<int>(std::ceil(rawAscent * scale));
    metrics.descent = static_cast<int>(std::floor(rawDescent * scale));
    metrics.lineGap = static_cast<int>(std::round(rawLineGap * scale));
    metrics.lineHeight = metrics.ascent - metrics.descent + metrics.lineGap;
    return metrics;
}

const GlyphBitmap* GlyphCache::getGlyph(std::uint32_t codepoint, int pixelHeight, int fontWeight) {
    if (pixelHeight <= 0) {
        return nullptr;
    }

    int resolvedWeight = 400;
    const FontEntry* entry = resolveFont(fontWeight, resolvedWeight);
    if (!entry || !entry->fontInfo) {
        return nullptr;
    }

    const GlyphKey key{codepoint, pixelHeight, resolvedWeight};
    const auto existing = cache_.find(key);
    if (existing != cache_.end()) {
        ++cacheHits_;
        return &existing->second;
    }

    ++cacheMisses_;

    const float scale = stbtt_ScaleForPixelHeight(entry->fontInfo.get(), static_cast<float>(pixelHeight));
    int advanceWidth = 0;
    int leftSideBearing = 0;
    stbtt_GetCodepointHMetrics(entry->fontInfo.get(), static_cast<int>(codepoint), &advanceWidth, &leftSideBearing);

    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    stbtt_GetCodepointBitmapBox(
        entry->fontInfo.get(), static_cast<int>(codepoint), scale, scale, &x0, &y0, &x1, &y1);

    GlyphBitmap glyph;
    glyph.width = std::max(0, x1 - x0);
    glyph.height = std::max(0, y1 - y0);
    glyph.offsetX = x0;
    glyph.offsetY = y0;
    glyph.advanceX = static_cast<int>(std::round(advanceWidth * scale));

    if (glyph.width > 0 && glyph.height > 0) {
        glyph.coverage.resize(static_cast<std::size_t>(glyph.width) * static_cast<std::size_t>(glyph.height), 0);
        stbtt_MakeCodepointBitmap(
            entry->fontInfo.get(),
            glyph.coverage.data(),
            glyph.width,
            glyph.height,
            glyph.width,
            scale,
            scale,
            static_cast<int>(codepoint));
    }

    auto [inserted, wasInserted] = cache_.emplace(key, std::move(glyph));
    (void)wasInserted;
    return &inserted->second;
}

void GlyphCache::clearCache() {
    cache_.clear();
    cacheHits_ = 0;
    cacheMisses_ = 0;
}

std::size_t GlyphCache::getCachedGlyphCount() const {
    return cache_.size();
}

std::size_t GlyphCache::getCacheHits() const {
    return cacheHits_;
}

std::size_t GlyphCache::getCacheMisses() const {
    return cacheMisses_;
}

std::uint32_t decodeNextUtf8(std::string_view text, std::size_t& index) {
    if (index >= text.size()) {
        return 0;
    }

    const std::uint8_t b0 = static_cast<std::uint8_t>(text[index]);
    if (b0 < 0x80u) {
        ++index;
        return b0;
    }

    constexpr std::uint32_t kReplacementChar = 0xFFFDu;

    if ((b0 & 0xE0u) == 0xC0u && index + 1 < text.size()) {
        const std::uint8_t b1 = static_cast<std::uint8_t>(text[index + 1]);
        if ((b1 & 0xC0u) == 0x80u) {
            index += 2;
            return ((static_cast<std::uint32_t>(b0 & 0x1Fu) << 6) | (b1 & 0x3Fu));
        }
    } else if ((b0 & 0xF0u) == 0xE0u && index + 2 < text.size()) {
        const std::uint8_t b1 = static_cast<std::uint8_t>(text[index + 1]);
        const std::uint8_t b2 = static_cast<std::uint8_t>(text[index + 2]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
            index += 3;
            return (static_cast<std::uint32_t>(b0 & 0x0Fu) << 12) |
                   (static_cast<std::uint32_t>(b1 & 0x3Fu) << 6) |
                   (b2 & 0x3Fu);
        }
    } else if ((b0 & 0xF8u) == 0xF0u && index + 3 < text.size()) {
        const std::uint8_t b1 = static_cast<std::uint8_t>(text[index + 1]);
        const std::uint8_t b2 = static_cast<std::uint8_t>(text[index + 2]);
        const std::uint8_t b3 = static_cast<std::uint8_t>(text[index + 3]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
            index += 4;
            return (static_cast<std::uint32_t>(b0 & 0x07u) << 18) |
                   (static_cast<std::uint32_t>(b1 & 0x3Fu) << 12) |
                   (static_cast<std::uint32_t>(b2 & 0x3Fu) << 6) |
                   (b3 & 0x3Fu);
        }
    }

    ++index;
    return kReplacementChar;
}

} // namespace Brute
