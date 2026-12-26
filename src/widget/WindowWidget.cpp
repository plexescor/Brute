#include <Brute/widget/WindowWidget.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>

namespace Brute {

void WindowWidget::setBackgroundColor(std::uint32_t bgraColor) {
    if (backgroundColor_ == bgraColor) {
        return;
    }
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

std::uint32_t WindowWidget::getBackgroundColor() const {
    return backgroundColor_;
}

void WindowWidget::setPadding(int padding) {
    const int clamped = std::max(0, padding);
    if (padding_ == clamped) {
        return;
    }
    padding_ = clamped;
    markLayoutDirty();
}

int WindowWidget::getPadding() const {
    return padding_;
}

void WindowWidget::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
    applyBounds(availableBounds);
    const Rect innerBounds{
        bounds_.x + padding_,
        bounds_.y + padding_,
        std::max(0, bounds_.width - 2 * padding_),
        std::max(0, bounds_.height - 2 * padding_),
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

void WindowWidget::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    renderer.fillRect(getVisualBounds(), applyOpacity(backgroundColor_, opacity_));
}

} // namespace Brute
