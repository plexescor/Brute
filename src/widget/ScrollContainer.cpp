#include <Brute/widget/ScrollContainer.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

ScrollContainer::ScrollContainer() {
    clipsChildren_ = true;
}

void ScrollContainer::setScrollOffset(float offsetY) {
    const float prev = scrollOffsetY_;
    scrollOffsetY_ = offsetY;
    clampScrollOffset();
    if (std::fabs(prev - scrollOffsetY_) >= 0.5f) {
        applyScrollToChildren();
        markPaintDirty();
    }
}

float ScrollContainer::getScrollOffset() const {
    return scrollOffsetY_;
}

void ScrollContainer::setBackgroundColor(std::uint32_t bgraColor) {
    if (backgroundColor_ == bgraColor) {
        return;
    }
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

std::uint32_t ScrollContainer::getBackgroundColor() const {
    return backgroundColor_;
}

void ScrollContainer::setScrollStep(float pixelsPerWheelNotch) {
    scrollStep_ = std::max(8.0f, pixelsPerWheelNotch);
}

void ScrollContainer::measure(GlyphCache& glyphCache) {
    int maxW = 0;
    int totalH = 0;
    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        child->measure(glyphCache);
        maxW = std::max(maxW, child->getMeasuredWidth());
        totalH += child->getMeasuredHeight();
    }
    contentHeight_ = totalH;
    setMeasuredSize(maxW, totalH);
}

void ScrollContainer::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
    applyBounds(availableBounds);

    int totalH = 0;
    for (const auto& child : children_) {
        if (child->isVisible()) {
            totalH += child->getMeasuredHeight();
        }
    }
    contentHeight_ = totalH;
    clampScrollOffset();

    const int contentWidth = hasScrollbar() ? std::max(0, bounds_.width - scrollbarWidth_) : bounds_.width;
    int cursorY = bounds_.y;
    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        const int childH = child->getMeasuredHeight();
        child->layout({bounds_.x, cursorY, contentWidth, childH}, glyphCache);
        cursorY += childH;
    }

    applyScrollToChildren();
}

float ScrollContainer::getMaxScrollOffset() const {
    return static_cast<float>(std::max(0, contentHeight_ - bounds_.height));
}

bool ScrollContainer::hasScrollbar() const {
    return getMaxScrollOffset() > 0.0f && bounds_.width > scrollbarWidth_ * 2;
}

Rect ScrollContainer::getScrollbarTrackRect() const {
    if (!hasScrollbar()) {
        return {};
    }
    const Rect visual = getVisualBounds();
    return {visual.x + visual.width - scrollbarWidth_, visual.y, scrollbarWidth_, visual.height};
}

Rect ScrollContainer::getScrollbarThumbRect() const {
    const Rect track = getScrollbarTrackRect();
    if (track.isEmpty()) {
        return {};
    }
    const float viewH = static_cast<float>(track.height);
    const float contentH = static_cast<float>(std::max(1, contentHeight_));
    const float thumbH = std::clamp((viewH * viewH) / contentH, 24.0f, viewH);
    const float maxScroll = getMaxScrollOffset();
    const float ratio = maxScroll > 0.0f ? (scrollOffsetY_ / maxScroll) : 0.0f;
    const int thumbY = track.y + static_cast<int>(std::lround(ratio * (viewH - thumbH)));
    return {track.x, thumbY, track.width, static_cast<int>(std::lround(thumbH))};
}

void ScrollContainer::clampScrollOffset() {
    scrollOffsetY_ = std::clamp(scrollOffsetY_, 0.0f, getMaxScrollOffset());
}

void ScrollContainer::applyScrollToChildren() {
    for (auto& child : children_) {
        child->setOffset(child->getOffsetX(), -scrollOffsetY_);
    }
}

void ScrollContainer::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    const std::uint32_t effectiveBg = applyOpacity(backgroundColor_, opacity_);
    if (((effectiveBg >> 24) & 0xFFu) > 0u) {
        renderer.fillRect(visual, effectiveBg);
    }
}

void ScrollContainer::paintOverlay(IRenderBackend& renderer, GlyphCache&) const {
    if (!hasScrollbar()) {
        return;
    }
    renderer.fillRect(getScrollbarTrackRect(), applyOpacity(scrollbarTrackColor_, opacity_));
    renderer.fillRect(getScrollbarThumbRect(), applyOpacity(scrollbarThumbColor_, opacity_));
}

bool ScrollContainer::onMouseDown(int x, int y, MouseButton button) {
    if (button != MouseButton::Left || !containsPoint(x, y) || !hasScrollbar()) {
        return false;
    }
    const Rect thumb = getScrollbarThumbRect();
    if (x >= thumb.x && x < thumb.x + thumb.width && y >= thumb.y && y < thumb.y + thumb.height) {
        isDraggingThumb_ = true;
        dragStartMouseY_ = y;
        dragStartScrollOffset_ = scrollOffsetY_;
        return true;
    }
    return false;
}

bool ScrollContainer::onMouseUp(int, int, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    const bool wasDragging = isDraggingThumb_;
    isDraggingThumb_ = false;
    return wasDragging;
}

void ScrollContainer::onMouseMove(int, int y) {
    if (!isDraggingThumb_) {
        return;
    }
    const Rect track = getScrollbarTrackRect();
    const Rect thumb = getScrollbarThumbRect();
    const float travel = static_cast<float>(std::max(1, track.height - thumb.height));
    const float maxScroll = getMaxScrollOffset();
    setScrollOffset(dragStartScrollOffset_ + (static_cast<float>(y - dragStartMouseY_) / travel) * maxScroll);
}

bool ScrollContainer::onMouseWheel(int, int, float scrollDeltaY) {
    if (getMaxScrollOffset() <= 0.0f) {
        return false;
    }
    setScrollOffset(scrollOffsetY_ - scrollDeltaY * scrollStep_);
    return true;
}

} // namespace Brute
