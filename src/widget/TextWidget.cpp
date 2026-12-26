#include <Brute/widget/TextWidget.hpp>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace Brute {

namespace {

std::size_t countLines(std::string_view text) {
    return 1 + static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n'));
}

} // namespace

TextWidget::TextWidget(std::string text) : text_(std::move(text)) {}

void TextWidget::setText(std::string text) {
    if (text_ == text) {
        return;
    }
    const bool lineCountChanged = countLines(text_) != countLines(text);
    text_ = std::move(text);
    if (lineCountChanged || style_.wrap) {
        markLayoutDirty();
    }
    markPaintDirty();
}

const std::string& TextWidget::getText() const {
    return text_;
}

void TextWidget::setFontSize(int pixelHeight) {
    const int clamped = std::max(1, pixelHeight);
    if (style_.fontSize == clamped) {
        return;
    }
    style_.fontSize = clamped;
    markLayoutDirty();
}

int TextWidget::getFontSize() const {
    return style_.fontSize;
}

void TextWidget::setFontWeight(int weight) {
    const int clamped = std::clamp(weight, 100, 900);
    if (style_.fontWeight == clamped) {
        return;
    }
    style_.fontWeight = clamped;
    markLayoutDirty();
}

int TextWidget::getFontWeight() const {
    return style_.fontWeight;
}

void TextWidget::setLetterSpacing(float spacing) {
    if (std::fabs(style_.letterSpacing - spacing) < 0.001f) {
        return;
    }
    style_.letterSpacing = spacing;
    markLayoutDirty();
}

float TextWidget::getLetterSpacing() const {
    return style_.letterSpacing;
}

void TextWidget::setWrap(bool wrap) {
    if (style_.wrap == wrap) {
        return;
    }
    style_.wrap = wrap;
    markLayoutDirty();
}

bool TextWidget::getWrap() const {
    return style_.wrap;
}

void TextWidget::setOverflow(TextOverflow overflow) {
    if (style_.overflow == overflow) {
        return;
    }
    style_.overflow = overflow;
    markPaintDirty();
}

TextOverflow TextWidget::getOverflow() const {
    return style_.overflow;
}

void TextWidget::setHorizontalAlignment(TextAlignment alignment) {
    if (style_.horizontalAlignment == alignment) {
        return;
    }
    style_.horizontalAlignment = alignment;
    markPaintDirty();
}

void TextWidget::setVerticalAlignment(TextAlignment alignment) {
    if (style_.verticalAlignment == alignment) {
        return;
    }
    style_.verticalAlignment = alignment;
    markPaintDirty();
}

void TextWidget::setColor(std::uint32_t bgraColor) {
    if (color_ == bgraColor) {
        return;
    }
    color_ = bgraColor;
    markPaintDirty();
}

std::uint32_t TextWidget::getColor() const {
    return color_;
}

void TextWidget::measure(GlyphCache& glyphCache) {
    TextStyle effective = style_;
    if (effective.maxWidth <= 0 && maxWidth_ > 0) {
        effective.maxWidth = maxWidth_;
    } else if (effective.maxWidth <= 0 && explicitWidth_ > 0) {
        effective.maxWidth = explicitWidth_;
    }
    const TextSize size = measureTextStyled(glyphCache, text_, effective);
    setMeasuredSize(size.width, size.height);
}

void TextWidget::paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const {
    TextStyle effective = style_;
    if (effective.maxWidth <= 0 && maxWidth_ > 0) {
        effective.maxWidth = maxWidth_;
    }
    drawTextStyled(renderer, glyphCache, text_, getVisualBounds(), applyOpacity(color_, opacity_), effective);
}

} // namespace Brute
