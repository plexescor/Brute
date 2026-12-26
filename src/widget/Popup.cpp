#include <Brute/widget/Popup.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

Popup::Popup() {
    visible_ = false;
    positionMode_ = PositionMode::Absolute;
    zIndex_ = 100;
    clampToParent_ = true;
}

Rect Popup::getPaintDirtyBounds() const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return visual;
    }
    // Include the (2px right, 4px down) drop shadow so hiding/moving leaves zero artifacts.
    return {visual.x, visual.y, visual.width + 2, visual.height + 4};
}

void Popup::open() {
    setVisible(true);
}

void Popup::close() {
    setVisible(false);
}

void Popup::dismiss() {
    if (!visible_) {
        return;
    }
    setVisible(false);
    if (onDismiss_) {
        onDismiss_();
    }
}

void Popup::setDismissOnOutsideClick(bool enabled) {
    dismissOnOutsideClick_ = enabled;
}

bool Popup::getDismissOnOutsideClick() const {
    return dismissOnOutsideClick_;
}

void Popup::setOnDismiss(DismissCallback callback) {
    onDismiss_ = std::move(callback);
}

void Popup::setBackgroundColor(std::uint32_t bgraColor) {
    hasGradient_ = false;
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

void Popup::setLinearGradient(float angleDegrees, std::uint32_t startBgra, std::uint32_t endBgra) {
    hasGradient_ = true;
    gradientAngle_ = angleDegrees;
    gradientStart_ = startBgra;
    gradientEnd_ = endBgra;
    markPaintDirty();
}

void Popup::setBorderRadius(float radius) {
    borderRadius_ = std::max(0.0f, radius);
    markPaintDirty();
}

void Popup::setBorder(float width, std::uint32_t colorBgra) {
    borderWidth_ = std::max(0.0f, width);
    borderColor_ = colorBgra;
    markPaintDirty();
}

void Popup::setPadding(int padding) {
    setPadding(padding, padding, padding, padding);
}

void Popup::setPadding(int left, int top, int right, int bottom) {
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

void Popup::measure(GlyphCache& glyphCache) {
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

void Popup::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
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

void Popup::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    // Subtle drop-shadow frame behind popup card (solid alpha rect, no blur).
    renderer.fillRoundedRect(
        {visual.x + 2, visual.y + 4, visual.width, visual.height},
        borderRadius_,
        applyOpacity(0x66000000u, opacity_));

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
        renderer.fillRoundedRect(
            visual,
            borderRadius_,
            applyOpacity(backgroundColor_, opacity_),
            borderWidth_,
            effectiveBorder);
    }
}

} // namespace Brute
