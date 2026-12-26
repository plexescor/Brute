#include <Brute/widget/Panel.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void Panel::setBackgroundColor(std::uint32_t bgraColor) {
    if (!hasGradient_ && backgroundColor_ == bgraColor) {
        return;
    }
    hasGradient_ = false;
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

std::uint32_t Panel::getBackgroundColor() const {
    return backgroundColor_;
}

void Panel::setLinearGradient(float angleDegrees, std::uint32_t startBgra, std::uint32_t endBgra) {
    hasGradient_ = true;
    gradientAngle_ = angleDegrees;
    gradientStart_ = startBgra;
    gradientEnd_ = endBgra;
    markPaintDirty();
}

void Panel::clearLinearGradient() {
    if (!hasGradient_) {
        return;
    }
    hasGradient_ = false;
    markPaintDirty();
}

void Panel::setBorderRadius(float radius) {
    const float clamped = std::max(0.0f, radius);
    if (std::fabs(borderRadius_ - clamped) < 0.001f) {
        return;
    }
    borderRadius_ = clamped;
    markPaintDirty();
}

float Panel::getBorderRadius() const {
    return borderRadius_;
}

void Panel::setBorder(float width, std::uint32_t colorBgra) {
    const float clamped = std::max(0.0f, width);
    if (std::fabs(borderWidth_ - clamped) < 0.001f && borderColor_ == colorBgra) {
        return;
    }
    borderWidth_ = clamped;
    borderColor_ = colorBgra;
    markPaintDirty();
}

void Panel::setBorderColor(std::uint32_t colorBgra) {
    if (borderColor_ == colorBgra) {
        return;
    }
    borderColor_ = colorBgra;
    markPaintDirty();
}

float Panel::getBorderWidth() const {
    return borderWidth_;
}

std::uint32_t Panel::getBorderColor() const {
    return borderColor_;
}

void Panel::setPadding(int padding) {
    setPadding(padding, padding, padding, padding);
}

void Panel::setPadding(int left, int top, int right, int bottom) {
    const int cL = std::max(0, left);
    const int cT = std::max(0, top);
    const int cR = std::max(0, right);
    const int cB = std::max(0, bottom);
    if (paddingLeft_ == cL && paddingTop_ == cT && paddingRight_ == cR && paddingBottom_ == cB) {
        return;
    }
    paddingLeft_ = cL;
    paddingTop_ = cT;
    paddingRight_ = cR;
    paddingBottom_ = cB;
    markLayoutDirty();
}

void Panel::measure(GlyphCache& glyphCache) {
    int maxW = 0;
    int maxH = 0;
    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        child->measure(glyphCache);
        if (child->getPositionMode() == PositionMode::Absolute) {
            continue;
        }
        maxW = std::max(maxW, child->getMeasuredWidth());
        maxH = std::max(maxH, child->getMeasuredHeight());
    }
    setMeasuredSize(maxW + paddingLeft_ + paddingRight_, maxH + paddingTop_ + paddingBottom_);
}

void Panel::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
    applyBounds(availableBounds);

    const Rect innerBounds{
        bounds_.x + paddingLeft_,
        bounds_.y + paddingTop_,
        std::max(0, bounds_.width - paddingLeft_ - paddingRight_),
        std::max(0, bounds_.height - paddingTop_ - paddingBottom_),
    };

    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        if (child->getPositionMode() == PositionMode::Absolute) {
            layoutAbsoluteChild(*child, bounds_, glyphCache);
            continue;
        }
        child->layout(innerBounds, glyphCache);
    }
}

void Panel::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    const std::uint32_t effectiveBorder = applyOpacity(borderColor_, opacity_);
    if (hasGradient_) {
        renderer.fillLinearGradient(
            visual,
            borderRadius_,
            gradientAngle_,
            applyOpacity(gradientStart_, opacity_),
            applyOpacity(gradientEnd_, opacity_),
            borderWidth_,
            effectiveBorder);
    } else {
        const std::uint32_t effectiveFill = applyOpacity(backgroundColor_, opacity_);
        if ((((effectiveFill >> 24) & 0xFFu) > 0u) ||
            (borderWidth_ > 0.0f && ((effectiveBorder >> 24) & 0xFFu) > 0u)) {
            renderer.fillRoundedRect(visual, borderRadius_, effectiveFill, borderWidth_, effectiveBorder);
        }
    }
}

} // namespace Brute
