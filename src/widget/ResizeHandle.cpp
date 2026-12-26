#include <Brute/widget/ResizeHandle.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>

namespace Brute {

void ResizeHandle::setBarColor(std::uint32_t idleColor, std::uint32_t hoverColor) {
    idleColor_ = idleColor;
    hoverColor_ = hoverColor;
    markPaintDirty();
}

void ResizeHandle::setOnDragMoved(DragMoveCallback callback) {
    onDragMoved_ = std::move(callback);
}

void ResizeHandle::setOnDragFinished(SimpleCallback callback) {
    onDragFinished_ = std::move(callback);
}

void ResizeHandle::setOnDoubleClicked(SimpleCallback callback) {
    onDoubleClicked_ = std::move(callback);
}

void ResizeHandle::measure(GlyphCache&) {
    setMeasuredSize(120, 8);
}

bool ResizeHandle::onMouseDown(int, int y, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    isDragging_ = true;
    lastDragY_ = y;
    markPaintDirty();
    return true;
}

void ResizeHandle::onMouseMove(int, int y) {
    if (!isDragging_) {
        return;
    }
    const int deltaY = y - lastDragY_;
    lastDragY_ = y;
    if (deltaY != 0 && onDragMoved_) {
        onDragMoved_(deltaY);
    }
}

bool ResizeHandle::onMouseUp(int, int, MouseButton button) {
    if (button != MouseButton::Left || !isDragging_) {
        return false;
    }
    isDragging_ = false;
    markPaintDirty();
    if (onDragFinished_) {
        onDragFinished_();
    }
    return true;
}

bool ResizeHandle::onDoubleClick(int, int, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    if (onDoubleClicked_) {
        onDoubleClicked_();
    }
    return true;
}

void ResizeHandle::onMouseEnter() {
    isHovered_ = true;
    markPaintDirty();
}

void ResizeHandle::onMouseLeave() {
    isHovered_ = false;
    markPaintDirty();
}

CursorShape ResizeHandle::getCursor() const {
    return CursorShape::RowResize;
}

void ResizeHandle::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    const int pillW = std::min(48, std::max(16, visual.width / 5));
    const int pillH = (isDragging_ || isHovered_) ? 4 : 3;
    const int pillX = visual.x + (visual.width - pillW) / 2;
    const int pillY = visual.y + (visual.height - pillH) / 2;
    const std::uint32_t color = (isDragging_ || isHovered_) ? hoverColor_ : idleColor_;

    renderer.fillRoundedRect(
        {pillX, pillY, pillW, pillH},
        static_cast<float>(pillH) * 0.5f,
        applyOpacity(color, opacity_));
}

} // namespace Brute
