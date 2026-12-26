#pragma once

#include <Brute/Export.hpp>

#include <Brute/render/Types.hpp>

#include <cstdint>
#include <string_view>

namespace Brute {

class GlyphCache;
class IRenderBackend;

struct TextSize {
    int width = 0;
    int height = 0;
};

enum class TextAlignment {
    Start,
    Center,
    End,
};

enum class TextOverflow {
    Clip,
    Ellipsis,
};

inline bool parseTextAlignment(std::string_view name, TextAlignment& outAlignment) {
    if (name == "start") {
        outAlignment = TextAlignment::Start;
        return true;
    }
    if (name == "center") {
        outAlignment = TextAlignment::Center;
        return true;
    }
    if (name == "end") {
        outAlignment = TextAlignment::End;
        return true;
    }
    return false;
}

inline bool parseTextOverflow(std::string_view name, TextOverflow& outOverflow) {
    if (name == "clip") {
        outOverflow = TextOverflow::Clip;
        return true;
    }
    if (name == "ellipsis") {
        outOverflow = TextOverflow::Ellipsis;
        return true;
    }
    return false;
}

struct TextStyle {
    int fontSize = 20;
    int fontWeight = 400;
    float letterSpacing = 0.0f;
    bool wrap = false;
    int maxWidth = 0; // 0 = unconstrained
    TextOverflow overflow = TextOverflow::Clip;
    TextAlignment horizontalAlignment = TextAlignment::Start;
    TextAlignment verticalAlignment = TextAlignment::Start;
};

// Measures the bounding width and height of a UTF-8 string using cached glyph metrics.
BRUTE_API TextSize measureText(GlyphCache& cache, std::string_view utf8Text, int pixelHeight, int fontWeight = 400);
BRUTE_API TextSize measureTextStyled(GlyphCache& cache, std::string_view utf8Text, const TextStyle& style);

// Renders a UTF-8 string through any IRenderBackend using cached glyphs.
// (x, y) specifies the top-left corner of the text block.
BRUTE_API void drawText(
    IRenderBackend& backend,
    GlyphCache& cache,
    std::string_view utf8Text,
    int x,
    int y,
    int pixelHeight,
    std::uint32_t srcBgra,
    int fontWeight = 400);

// Renders styled UTF-8 text inside bounds (supporting weights, letterSpacing, word wrap,
// ellipsis truncation, and horizontal/vertical alignment).
BRUTE_API void drawTextStyled(
    IRenderBackend& backend,
    GlyphCache& cache,
    std::string_view utf8Text,
    const Rect& bounds,
    std::uint32_t srcBgra,
    const TextStyle& style);

} // namespace Brute
