#include <Brute/widget/Button.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/TextRenderer.hpp>

#include <algorithm>
#include <string_view>

namespace Brute {

namespace {

std::size_t countLines(std::string_view text) {
    return 1 + static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n'));
}

} // namespace

Button::Button(std::string label) : label_(std::move(label)) {}

void Button::setLabel(std::string label) {
    if (label_ == label) {
        return;
    }
    const bool lineCountChanged = countLines(label_) != countLines(label);
    label_ = std::move(label);
    if (lineCountChanged) {
        markLayoutDirty();
    }
    markPaintDirty();
}

const std::string& Button::getLabel() const {
    return label_;
}

void Button::setFontSize(int pixelHeight) {
    const int clamped = std::max(1, pixelHeight);
    if (fontSize_ == clamped) {
        return;
    }
    fontSize_ = clamped;
    markLayoutDirty();
}

int Button::getFontSize() const {
    return fontSize_;
}

void Button::setPadding(int paddingX, int paddingY) {
    paddingX_ = std::max(0, paddingX);
    paddingY_ = std::max(0, paddingY);
    markLayoutDirty();
}

void Button::setColors(std::uint32_t normalBgra, std::uint32_t hoverBgra, std::uint32_t pressedBgra) {
    if (normalColor_ == normalBgra && hoverColor_ == hoverBgra && pressedColor_ == pressedBgra) {
        return;
    }
    normalColor_ = normalBgra;
    hoverColor_ = hoverBgra;
    pressedColor_ = pressedBgra;
    markPaintDirty();
}

void Button::setNormalColor(std::uint32_t normalBgra) {
    if (normalColor_ == normalBgra) {
        return;
    }
    normalColor_ = normalBgra;
    markPaintDirty();
}

void Button::setTextColor(std::uint32_t bgraColor) {
    if (textColor_ == bgraColor) {
        return;
    }
    textColor_ = bgraColor;
    markPaintDirty();
}

void Button::setFontWeight(int weight) {
    const int clamped = std::clamp(weight, 100, 900);
    if (fontWeight_ == clamped) {
        return;
    }
    fontWeight_ = clamped;
    markLayoutDirty();
}

void Button::setBorderRadius(float radius) {
    const float clamped = std::max(0.0f, radius);
    if (borderRadius_ == clamped) {
        return;
    }
    borderRadius_ = clamped;
    markPaintDirty();
}

void Button::setBorder(float width, std::uint32_t colorBgra) {
    borderWidth_ = std::max(0.0f, width);
    borderColor_ = colorBgra;
    markPaintDirty();
}

void Button::setBorderColor(std::uint32_t colorBgra) {
    if (borderColor_ == colorBgra) {
        return;
    }
    borderColor_ = colorBgra;
    markPaintDirty();
}

void Button::setOnClick(std::function<void()> callback) {
    onClick_ = std::move(callback);
}

void Button::measure(GlyphCache& glyphCache) {
    const TextSize textSize = measureText(glyphCache, label_, fontSize_, fontWeight_);
    setMeasuredSize(textSize.width + 2 * paddingX_, textSize.height + 2 * paddingY_);
}

void Button::paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const {
    std::uint32_t fillColor = normalColor_;
    if (isPressed_) {
        fillColor = pressedColor_;
    } else if (isHovered_) {
        fillColor = hoverColor_;
    }

    const Rect visual = getVisualBounds();
    renderer.fillRoundedRect(
        visual,
        borderRadius_,
        applyOpacity(fillColor, opacity_),
        borderWidth_,
        applyOpacity(borderColor_, opacity_));

    const TextSize textSize = measureText(glyphCache, label_, fontSize_, fontWeight_);
    const int textX = visual.x + (visual.width - textSize.width) / 2;
    const int textY = visual.y + (visual.height - textSize.height) / 2;
    drawText(renderer, glyphCache, label_, textX, textY, fontSize_, applyOpacity(textColor_, opacity_), fontWeight_);
}

bool Button::onMouseDown(int x, int y, MouseButton button) {
    if (button != MouseButton::Left || !containsPoint(x, y)) {
        return false;
    }
    if (!isPressed_) {
        isPressed_ = true;
        markPaintDirty();
    }
    return true;
}

bool Button::onMouseUp(int x, int y, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }

    const bool wasPressed = isPressed_;
    if (isPressed_) {
        isPressed_ = false;
        markPaintDirty();
    }

    if (wasPressed && containsPoint(x, y) && onClick_) {
        onClick_();
        return true;
    }
    return wasPressed;
}

void Button::onMouseEnter() {
    if (!isHovered_) {
        isHovered_ = true;
        markPaintDirty();
    }
}

void Button::onMouseLeave() {
    if (isHovered_) {
        isHovered_ = false;
        markPaintDirty();
    }
}

CursorShape Button::getCursor() const {
    return CursorShape::Pointer;
}

} // namespace Brute
