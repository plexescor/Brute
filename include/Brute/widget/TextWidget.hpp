#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/render/TextRenderer.hpp>
#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <string>

namespace Brute {

// Displays a single or multi-line UTF-8 text string with optional weight, letter spacing,
// word wrapping, ellipsis overflow, and horizontal/vertical alignment.
class BRUTE_API TextWidget final : public Widget {
public:
    explicit TextWidget(std::string text = "");

    void setText(std::string text);
    const std::string& getText() const;

    void setFontSize(int pixelHeight);
    int getFontSize() const;

    void setFontWeight(int weight);
    int getFontWeight() const;

    void setLetterSpacing(float spacing);
    float getLetterSpacing() const;

    void setWrap(bool wrap);
    bool getWrap() const;

    void setOverflow(TextOverflow overflow);
    TextOverflow getOverflow() const;

    void setHorizontalAlignment(TextAlignment alignment);
    void setVerticalAlignment(TextAlignment alignment);

    void setColor(std::uint32_t bgraColor);
    std::uint32_t getColor() const;

    void measure(GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    std::string text_;
    TextStyle style_;
    std::uint32_t color_ = packBgra(0xF8, 0xFA, 0xFC, 0xFF);
};

} // namespace Brute
