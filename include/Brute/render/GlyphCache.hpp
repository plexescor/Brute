#pragma once

#include <Brute/Export.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

struct stbtt_fontinfo;

namespace Brute {

// Rasterized 8-bit grayscale coverage bitmap for a single glyph at a specific pixel height.
struct GlyphBitmap {
    int width = 0;
    int height = 0;
    int offsetX = 0;
    int offsetY = 0;
    int advanceX = 0;
    std::vector<std::uint8_t> coverage;
};

struct FontMetrics {
    int ascent = 0;
    int descent = 0;
    int lineGap = 0;
    int lineHeight = 0;
};

// On-demand glyph rasterizer and cache backed by stb_truetype.
// Supports multiple font weights (e.g. 400 regular, 600 semibold, 700 bold, 800 extrabold/black)
// mapped to system .ttf files, falling back to the nearest loaded weight if requested weight is absent.
// Glyphs are rasterized once per (codepoint, pixelHeight, fontWeight) and reused across frames.
class BRUTE_API GlyphCache {
public:
    GlyphCache();
    ~GlyphCache();

    GlyphCache(const GlyphCache&) = delete;
    GlyphCache& operator=(const GlyphCache&) = delete;
    GlyphCache(GlyphCache&&) noexcept;
    GlyphCache& operator=(GlyphCache&&) noexcept;

    bool loadFontFile(const std::string& filePath, int fontWeight = 400);
    bool loadFontMemory(std::vector<std::uint8_t> fontData, int fontWeight = 400);
    bool isLoaded() const;

    FontMetrics getMetrics(int pixelHeight, int fontWeight = 400) const;

    // Returns a pointer to the cached glyph bitmap, rasterizing it on first request.
    // Pointer remains valid until clearCache() or another font is loaded for that weight.
    const GlyphBitmap* getGlyph(std::uint32_t codepoint, int pixelHeight, int fontWeight = 400);

    void clearCache();

    std::size_t getCachedGlyphCount() const;
    std::size_t getCacheHits() const;
    std::size_t getCacheMisses() const;

private:
    struct FontEntry {
        std::vector<std::uint8_t> fontData;
        std::unique_ptr<stbtt_fontinfo> fontInfo;
    };

    struct GlyphKey {
        std::uint32_t codepoint = 0;
        int pixelHeight = 0;
        int fontWeight = 400;

        bool operator==(const GlyphKey& other) const {
            return codepoint == other.codepoint &&
                   pixelHeight == other.pixelHeight &&
                   fontWeight == other.fontWeight;
        }
    };

    struct GlyphKeyHash {
        std::size_t operator()(const GlyphKey& key) const {
            std::size_t h = std::hash<std::uint32_t>{}(key.codepoint);
            h ^= std::hash<int>{}(key.pixelHeight) + 0x9e3779b9u + (h << 6) + (h >> 2);
            h ^= std::hash<int>{}(key.fontWeight) + 0x9e3779b9u + (h << 6) + (h >> 2);
            return h;
        }
    };

    const FontEntry* resolveFont(int requestedWeight, int& outResolvedWeight) const;

    std::unordered_map<int, FontEntry> fonts_;
    std::unordered_map<GlyphKey, GlyphBitmap, GlyphKeyHash> cache_;
    std::size_t cacheHits_ = 0;
    std::size_t cacheMisses_ = 0;
};

// Decodes one UTF-8 codepoint from text[index..], advancing index.
// Returns U+FFFD for malformed byte sequences.
BRUTE_API std::uint32_t decodeNextUtf8(std::string_view text, std::size_t& index);

} // namespace Brute
