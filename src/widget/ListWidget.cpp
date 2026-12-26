#include <Brute/widget/ListWidget.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/TextRenderer.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void ListWidget::setItems(std::vector<std::string> items) {
    items_ = std::move(items);
    if (selectedIndex_ >= static_cast<int>(items_.size())) {
        selectedIndex_ = -1;
    }
    hoveredIndex_ = -1;
    clampScrollOffset();
    markPaintDirty();
}

void ListWidget::appendItem(std::string item) {
    items_.push_back(std::move(item));
    markPaintDirty();
}

void ListWidget::clearItems() {
    items_.clear();
    selectedIndex_ = -1;
    hoveredIndex_ = -1;
    scrollOffsetY_ = 0.0f;
    markPaintDirty();
}

const std::vector<std::string>& ListWidget::getItems() const {
    return items_;
}

void ListWidget::setSelectedIndex(int index) {
    const int clamped = (index >= 0 && index < static_cast<int>(items_.size())) ? index : -1;
    if (selectedIndex_ == clamped) {
        return;
    }
    selectedIndex_ = clamped;
    markPaintDirty();
}

int ListWidget::getSelectedIndex() const {
    return selectedIndex_;
}

void ListWidget::setItemHeight(int height) {
    const int clamped = std::max(16, height);
    if (itemHeight_ == clamped) {
        return;
    }
    itemHeight_ = clamped;
    clampScrollOffset();
    markPaintDirty();
}

int ListWidget::getItemHeight() const {
    return itemHeight_;
}

void ListWidget::setFontSize(int pixelHeight) {
    const int clamped = std::max(1, pixelHeight);
    if (fontSize_ == clamped) {
        return;
    }
    fontSize_ = clamped;
    markPaintDirty();
}

int ListWidget::getFontSize() const {
    return fontSize_;
}

void ListWidget::setPreferredSize(int width, int height) {
    const int clampedW = std::max(0, width);
    const int clampedH = std::max(24, height);
    if (preferredWidth_ == clampedW && preferredHeight_ == clampedH) {
        return;
    }
    preferredWidth_ = clampedW;
    preferredHeight_ = clampedH;
    markLayoutDirty();
}

void ListWidget::setScrollOffset(float offsetY) {
    const float prev = scrollOffsetY_;
    scrollOffsetY_ = offsetY;
    clampScrollOffset();
    if (std::fabs(prev - scrollOffsetY_) >= 0.5f) {
        markPaintDirty();
    }
}

float ListWidget::getScrollOffset() const {
    return scrollOffsetY_;
}

void ListWidget::setColors(
    std::uint32_t backgroundBgra,
    std::uint32_t rowEvenBgra,
    std::uint32_t rowOddBgra,
    std::uint32_t rowHoverBgra,
    std::uint32_t rowSelectedBgra,
    std::uint32_t textBgra) {
    backgroundColor_ = backgroundBgra;
    rowEvenColor_ = rowEvenBgra;
    rowOddColor_ = rowOddBgra;
    rowHoverColor_ = rowHoverBgra;
    rowSelectedColor_ = rowSelectedBgra;
    textColor_ = textBgra;
    markPaintDirty();
}

void ListWidget::setOnSelect(SelectCallback callback) {
    onSelect_ = std::move(callback);
}

void ListWidget::measure(GlyphCache&) {
    setMeasuredSize(preferredWidth_, preferredHeight_);
}

float ListWidget::getMaxScrollOffset() const {
    const int contentHeight = static_cast<int>(items_.size()) * itemHeight_;
    const int viewHeight = bounds_.height;
    return static_cast<float>(std::max(0, contentHeight - viewHeight));
}

bool ListWidget::hasScrollbar() const {
    return getMaxScrollOffset() > 0.0f && bounds_.width > scrollbarWidth_ * 2;
}

Rect ListWidget::getScrollbarTrackRect() const {
    if (!hasScrollbar()) {
        return {};
    }
    const Rect visual = getVisualBounds();
    return {
        visual.x + visual.width - scrollbarWidth_,
        visual.y,
        scrollbarWidth_,
        visual.height,
    };
}

Rect ListWidget::getScrollbarThumbRect() const {
    const Rect track = getScrollbarTrackRect();
    if (track.isEmpty()) {
        return {};
    }

    const float contentHeight = static_cast<float>(items_.size()) * static_cast<float>(itemHeight_);
    const float viewHeight = static_cast<float>(track.height);
    const float minThumb = 24.0f;
    const float thumbHeight = std::clamp((viewHeight * viewHeight) / contentHeight, minThumb, viewHeight);
    const float maxScroll = getMaxScrollOffset();
    const float ratio = maxScroll > 0.0f ? (scrollOffsetY_ / maxScroll) : 0.0f;
    const int thumbY = track.y + static_cast<int>(std::lround(ratio * (viewHeight - thumbHeight)));

    return {track.x, thumbY, track.width, static_cast<int>(std::lround(thumbHeight))};
}

int ListWidget::hitTestRowIndex(int x, int y) const {
    const Rect visual = getVisualBounds();
    const int contentRight = hasScrollbar() ? (visual.x + visual.width - scrollbarWidth_) : (visual.x + visual.width);
    if (x < visual.x || x >= contentRight || y < visual.y || y >= visual.y + visual.height) {
        return -1;
    }

    const int relativeY = y - visual.y + static_cast<int>(std::lround(scrollOffsetY_));
    if (relativeY < 0) {
        return -1;
    }
    const int index = relativeY / itemHeight_;
    if (index < 0 || index >= static_cast<int>(items_.size())) {
        return -1;
    }
    return index;
}

void ListWidget::clampScrollOffset() {
    scrollOffsetY_ = std::clamp(scrollOffsetY_, 0.0f, getMaxScrollOffset());
}

void ListWidget::paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    renderer.fillRect(visual, applyOpacity(backgroundColor_, opacity_));

    renderer.pushClipRect(visual);

    const bool showScrollbar = hasScrollbar();
    const int contentWidth = showScrollbar ? std::max(0, visual.width - scrollbarWidth_) : visual.width;

    if (!items_.empty()) {
        const int scrollPx = static_cast<int>(std::lround(scrollOffsetY_));
        const int firstVisible = std::max(0, scrollPx / itemHeight_);
        const int lastVisible = std::min(
            static_cast<int>(items_.size()) - 1,
            (scrollPx + visual.height) / itemHeight_);

        for (int i = firstVisible; i <= lastVisible; ++i) {
            const int rowY = visual.y + i * itemHeight_ - scrollPx;
            const Rect rowRect{visual.x, rowY, contentWidth, itemHeight_};

            std::uint32_t rowColor = (i % 2 == 0) ? rowEvenColor_ : rowOddColor_;
            if (i == selectedIndex_) {
                rowColor = rowSelectedColor_;
            } else if (i == hoveredIndex_) {
                rowColor = rowHoverColor_;
            }

            renderer.fillRect(rowRect, applyOpacity(rowColor, opacity_));

            const TextSize textSize = measureText(glyphCache, items_[static_cast<std::size_t>(i)], fontSize_);
            const int textY = rowY + (itemHeight_ - textSize.height) / 2;
            drawText(
                renderer,
                glyphCache,
                items_[static_cast<std::size_t>(i)],
                visual.x + paddingX_,
                textY,
                fontSize_,
                applyOpacity(textColor_, opacity_));
        }
    }

    if (showScrollbar) {
        const Rect track = getScrollbarTrackRect();
        const Rect thumb = getScrollbarThumbRect();
        renderer.fillRect(track, applyOpacity(scrollbarTrackColor_, opacity_));
        renderer.fillRect(thumb, applyOpacity(scrollbarThumbColor_, opacity_));
    }

    renderer.popClipRect();
}

bool ListWidget::onMouseDown(int x, int y, MouseButton button) {
    if (button != MouseButton::Left || !containsPoint(x, y)) {
        return false;
    }

    if (hasScrollbar()) {
        const Rect thumb = getScrollbarThumbRect();
        if (x >= thumb.x && x < thumb.x + thumb.width && y >= thumb.y && y < thumb.y + thumb.height) {
            isDraggingThumb_ = true;
            dragStartMouseY_ = y;
            dragStartScrollOffset_ = scrollOffsetY_;
            return true;
        }
    }

    const int index = hitTestRowIndex(x, y);
    if (index >= 0) {
        if (selectedIndex_ != index) {
            selectedIndex_ = index;
            markPaintDirty();
        }
        if (onSelect_) {
            onSelect_(index, items_[static_cast<std::size_t>(index)]);
        }
        return true;
    }

    return false;
}

bool ListWidget::onMouseUp(int, int, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    const bool wasDragging = isDraggingThumb_;
    isDraggingThumb_ = false;
    return wasDragging;
}

void ListWidget::onMouseMove(int x, int y) {
    if (isDraggingThumb_) {
        const Rect track = getScrollbarTrackRect();
        const Rect thumb = getScrollbarThumbRect();
        const float travel = static_cast<float>(std::max(1, track.height - thumb.height));
        const float maxScroll = getMaxScrollOffset();
        const float deltaY = static_cast<float>(y - dragStartMouseY_);
        setScrollOffset(dragStartScrollOffset_ + (deltaY / travel) * maxScroll);
        return;
    }

    const int newHover = hitTestRowIndex(x, y);
    if (newHover != hoveredIndex_) {
        hoveredIndex_ = newHover;
        markPaintDirty();
    }
}

bool ListWidget::onMouseWheel(int x, int y, float scrollDeltaY) {
    if (getMaxScrollOffset() <= 0.0f) {
        return false;
    }
    const float prev = scrollOffsetY_;
    setScrollOffset(scrollOffsetY_ - scrollDeltaY * static_cast<float>(itemHeight_));
    const int newHover = hitTestRowIndex(x, y);
    if (newHover != hoveredIndex_) {
        hoveredIndex_ = newHover;
        markPaintDirty();
    }
    return std::fabs(prev - scrollOffsetY_) >= 0.5f || scrollDeltaY != 0.0f;
}

void ListWidget::onMouseLeave() {
    if (hoveredIndex_ != -1) {
        hoveredIndex_ = -1;
        markPaintDirty();
    }
}

CursorShape ListWidget::getCursor() const {
    return CursorShape::Pointer;
}

} // namespace Brute
