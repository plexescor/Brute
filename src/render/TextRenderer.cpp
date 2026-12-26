#include <Brute/render/TextRenderer.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace Brute {

namespace {

struct MeasuredLine {
    std::string text;
    int width = 0;
};

int measureLineWidth(GlyphCache& cache, std::string_view line, int fontSize, int fontWeight, float letterSpacing) {
    if (line.empty()) {
        return 0;
    }
    float width = 0.0f;
    std::size_t index = 0;
    std::size_t glyphCount = 0;
    while (index < line.size()) {
        const std::uint32_t codepoint = decodeNextUtf8(line, index);
        if (codepoint == '\r') {
            continue;
        }
        const GlyphBitmap* glyph = cache.getGlyph(codepoint, fontSize, fontWeight);
        if (glyph) {
            if (glyphCount > 0) {
                width += letterSpacing;
            }
            width += static_cast<float>(glyph->advanceX);
            ++glyphCount;
        }
    }
    return static_cast<int>(std::ceil(std::max(0.0f, width)));
}

std::string elideLine(
    GlyphCache& cache,
    std::string_view line,
    int maxWidth,
    int fontSize,
    int fontWeight,
    float letterSpacing) {
    const int fullWidth = measureLineWidth(cache, line, fontSize, fontWeight, letterSpacing);
    if (maxWidth <= 0 || fullWidth <= maxWidth) {
        return std::string(line);
    }

    const std::string ellipsis = "...";
    const int ellipsisWidth = measureLineWidth(cache, ellipsis, fontSize, fontWeight, letterSpacing);
    if (ellipsisWidth >= maxWidth) {
        return ellipsis;
    }

    std::size_t index = 0;
    std::size_t lastGoodEnd = 0;
    float currentWidth = 0.0f;
    std::size_t glyphCount = 0;

    while (index < line.size()) {
        const std::size_t nextStart = index;
        const std::uint32_t codepoint = decodeNextUtf8(line, index);
        if (codepoint == '\r') {
            continue;
        }
        const GlyphBitmap* glyph = cache.getGlyph(codepoint, fontSize, fontWeight);
        const float advance = glyph ? static_cast<float>(glyph->advanceX) : 0.0f;
        const float extra = glyphCount > 0 ? letterSpacing : 0.0f;
        if (static_cast<int>(std::ceil(currentWidth + extra + advance)) + ellipsisWidth > maxWidth) {
            lastGoodEnd = nextStart;
            break;
        }
        currentWidth += extra + advance;
        ++glyphCount;
        lastGoodEnd = index;
    }

    return std::string(line.substr(0, lastGoodEnd)) + ellipsis;
}

std::vector<MeasuredLine> buildLines(GlyphCache& cache, std::string_view utf8Text, const TextStyle& style, int wrapWidth) {
    std::vector<MeasuredLine> lines;
    if (utf8Text.empty()) {
        lines.push_back({"", 0});
        return lines;
    }

    std::size_t pos = 0;
    while (pos <= utf8Text.size()) {
        const std::size_t newlinePos = utf8Text.find('\n', pos);
        const std::size_t end = (newlinePos == std::string_view::npos) ? utf8Text.size() : newlinePos;
        std::string_view rawLine = utf8Text.substr(pos, end - pos);
        if (!rawLine.empty() && rawLine.back() == '\r') {
            rawLine.remove_suffix(1);
        }

        if (style.wrap && wrapWidth > 0 && !rawLine.empty()) {
            // Word wrap by spaces; fall back to placing an oversized word on its own line.
            std::string currentLine;
            std::size_t i = 0;
            while (i < rawLine.size()) {
                while (i < rawLine.size() && rawLine[i] == ' ') {
                    ++i;
                }
                if (i >= rawLine.size()) {
                    break;
                }
                const std::size_t wordStart = i;
                while (i < rawLine.size() && rawLine[i] != ' ') {
                    ++i;
                }
                const std::string_view word = rawLine.substr(wordStart, i - wordStart);
                const std::string candidate = currentLine.empty() ? std::string(word) : (currentLine + " " + std::string(word));
                const int candidateWidth = measureLineWidth(cache, candidate, style.fontSize, style.fontWeight, style.letterSpacing);
                if (!currentLine.empty() && candidateWidth > wrapWidth) {
                    const int w = measureLineWidth(cache, currentLine, style.fontSize, style.fontWeight, style.letterSpacing);
                    lines.push_back({std::move(currentLine), w});
                    currentLine = std::string(word);
                } else {
                    currentLine = candidate;
                }
            }
            const int w = measureLineWidth(cache, currentLine, style.fontSize, style.fontWeight, style.letterSpacing);
            lines.push_back({std::move(currentLine), w});
        } else {
            std::string finalLine = (style.overflow == TextOverflow::Ellipsis && wrapWidth > 0)
                                        ? elideLine(cache, rawLine, wrapWidth, style.fontSize, style.fontWeight, style.letterSpacing)
                                        : std::string(rawLine);
            const int w = measureLineWidth(cache, finalLine, style.fontSize, style.fontWeight, style.letterSpacing);
            lines.push_back({std::move(finalLine), w});
        }

        if (newlinePos == std::string_view::npos) {
            break;
        }
        pos = newlinePos + 1;
    }

    return lines;
}

} // namespace

TextSize measureText(GlyphCache& cache, std::string_view utf8Text, int pixelHeight, int fontWeight) {
    TextStyle style;
    style.fontSize = pixelHeight;
    style.fontWeight = fontWeight;
    return measureTextStyled(cache, utf8Text, style);
}

TextSize measureTextStyled(GlyphCache& cache, std::string_view utf8Text, const TextStyle& style) {
    if (!cache.isLoaded() || style.fontSize <= 0) {
        return {};
    }

    const FontMetrics metrics = cache.getMetrics(style.fontSize, style.fontWeight);
    const std::vector<MeasuredLine> lines = buildLines(cache, utf8Text, style, style.maxWidth);

    int maxWidth = 0;
    for (const MeasuredLine& line : lines) {
        maxWidth = std::max(maxWidth, line.width);
    }

    return {maxWidth, static_cast<int>(lines.size()) * metrics.lineHeight};
}

void drawText(
    IRenderBackend& backend,
    GlyphCache& cache,
    std::string_view utf8Text,
    int x,
    int y,
    int pixelHeight,
    std::uint32_t srcBgra,
    int fontWeight) {
    TextStyle style;
    style.fontSize = pixelHeight;
    style.fontWeight = fontWeight;
    drawTextStyled(backend, cache, utf8Text, {x, y, 0, 0}, srcBgra, style);
}

void drawTextStyled(
    IRenderBackend& backend,
    GlyphCache& cache,
    std::string_view utf8Text,
    const Rect& bounds,
    std::uint32_t srcBgra,
    const TextStyle& style) {
    if (!cache.isLoaded() || utf8Text.empty() || style.fontSize <= 0) {
        return;
    }

    const FontMetrics metrics = cache.getMetrics(style.fontSize, style.fontWeight);
    const int effectiveWidth = style.maxWidth > 0
                                   ? (bounds.width > 0 ? std::min(bounds.width, style.maxWidth) : style.maxWidth)
                                   : bounds.width;

    const std::vector<MeasuredLine> lines = buildLines(cache, utf8Text, style, effectiveWidth);
    const int totalHeight = static_cast<int>(lines.size()) * metrics.lineHeight;

    int startY = bounds.y;
    if (bounds.height > 0) {
        if (style.verticalAlignment == TextAlignment::Center) {
            startY = bounds.y + (bounds.height - totalHeight) / 2;
        } else if (style.verticalAlignment == TextAlignment::End) {
            startY = bounds.y + bounds.height - totalHeight;
        }
    }

    int baselineY = startY + metrics.ascent;
    for (const MeasuredLine& line : lines) {
        float penX = static_cast<float>(bounds.x);
        if (bounds.width > 0) {
            if (style.horizontalAlignment == TextAlignment::Center) {
                penX = static_cast<float>(bounds.x + (bounds.width - line.width) / 2);
            } else if (style.horizontalAlignment == TextAlignment::End) {
                penX = static_cast<float>(bounds.x + bounds.width - line.width);
            }
        }

        std::size_t index = 0;
        std::size_t glyphCount = 0;
        while (index < line.text.size()) {
            const std::uint32_t codepoint = decodeNextUtf8(line.text, index);
            if (codepoint == '\r') {
                continue;
            }
            const GlyphBitmap* glyph = cache.getGlyph(codepoint, style.fontSize, style.fontWeight);
            if (!glyph) {
                continue;
            }
            if (glyphCount > 0) {
                penX += style.letterSpacing;
            }
            backend.blitGlyph(
                static_cast<int>(std::lround(penX)) + glyph->offsetX,
                baselineY + glyph->offsetY,
                *glyph,
                srcBgra);
            penX += static_cast<float>(glyph->advanceX);
            ++glyphCount;
        }

        baselineY += metrics.lineHeight;
    }
}

} // namespace Brute
