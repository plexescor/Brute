#include <Brute/widget/Widget.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

namespace {

bool rectContains(const Rect& outer, const Rect& inner) {
    return inner.x >= outer.x &&
           inner.y >= outer.y &&
           static_cast<std::int64_t>(inner.x) + inner.width <=
               static_cast<std::int64_t>(outer.x) + outer.width &&
           static_cast<std::int64_t>(inner.y) + inner.height <=
               static_cast<std::int64_t>(outer.y) + outer.height;
}

void addUniqueDirtyRect(std::vector<Rect>& outRects, const Rect& rect) {
    if (rect.isEmpty()) {
        return;
    }

    for (std::size_t i = 0; i < outRects.size();) {
        if (rectContains(outRects[i], rect)) {
            return;
        }
        if (rectContains(rect, outRects[i])) {
            outRects.erase(outRects.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        ++i;
    }

    outRects.push_back(rect);
}

int clampConstraint(int value, int explicitVal, int minVal, int maxVal) {
    int result = explicitVal > 0 ? explicitVal : value;
    if (minVal > 0) {
        result = std::max(result, minVal);
    }
    if (maxVal > 0) {
        result = std::min(result, maxVal);
    }
    return std::max(0, result);
}

void collectSubtreeDirtyBounds(const Widget& widget, std::vector<Rect>& outRects) {
    const Rect dirty = widget.getPaintDirtyBounds();
    if (!dirty.isEmpty()) {
        outRects.push_back(dirty);
    }
    for (const auto& child : widget.getChildren()) {
        if (child->isVisible()) {
            collectSubtreeDirtyBounds(*child, outRects);
        }
    }
}

} // namespace

Widget& Widget::addChild(std::unique_ptr<Widget> child) {
    Widget& ref = *child;
    child->parent_ = this;
    children_.push_back(std::move(child));
    markLayoutDirty();
    return ref;
}

const std::vector<std::unique_ptr<Widget>>& Widget::getChildren() const {
    return children_;
}

Widget* Widget::getParent() const {
    return parent_;
}

const std::string& Widget::getId() const {
    return id_;
}

void Widget::setId(std::string id) {
    id_ = std::move(id);
}

const Rect& Widget::getBounds() const {
    return bounds_;
}

void Widget::setBounds(const Rect& bounds) {
    applyBounds(bounds);
}

Rect Widget::getVisualBounds() const {
    int totalOffX = static_cast<int>(std::lround(offsetX_));
    int totalOffY = static_cast<int>(std::lround(offsetY_));
    for (const Widget* ancestor = parent_; ancestor != nullptr; ancestor = ancestor->parent_) {
        totalOffX += static_cast<int>(std::lround(ancestor->offsetX_));
        totalOffY += static_cast<int>(std::lround(ancestor->offsetY_));
    }
    return {
        bounds_.x + totalOffX,
        bounds_.y + totalOffY,
        bounds_.width,
        bounds_.height,
    };
}

Rect Widget::getPaintDirtyBounds() const {
    return getVisualBounds();
}

void Widget::setExplicitWidth(int width) {
    const int clamped = std::max(0, width);
    if (explicitWidth_ == clamped) {
        return;
    }
    explicitWidth_ = clamped;
    markLayoutDirty();
}

void Widget::setExplicitHeight(int height) {
    const int clamped = std::max(0, height);
    if (explicitHeight_ == clamped) {
        return;
    }
    explicitHeight_ = clamped;
    markLayoutDirty();
}

void Widget::setMinSize(int minWidth, int minHeight) {
    const int cw = std::max(0, minWidth);
    const int ch = std::max(0, minHeight);
    if (minWidth_ == cw && minHeight_ == ch) {
        return;
    }
    minWidth_ = cw;
    minHeight_ = ch;
    markLayoutDirty();
}

void Widget::setMaxSize(int maxWidth, int maxHeight) {
    const int cw = std::max(0, maxWidth);
    const int ch = std::max(0, maxHeight);
    if (maxWidth_ == cw && maxHeight_ == ch) {
        return;
    }
    maxWidth_ = cw;
    maxHeight_ = ch;
    markLayoutDirty();
}

void Widget::setHorizontalStretch(float stretch) {
    const float clamped = std::max(0.0f, stretch);
    if (std::fabs(horizontalStretch_ - clamped) < 0.0005f) {
        return;
    }
    horizontalStretch_ = clamped;
    markLayoutDirty();
}

void Widget::setVerticalStretch(float stretch) {
    const float clamped = std::max(0.0f, stretch);
    if (std::fabs(verticalStretch_ - clamped) < 0.0005f) {
        return;
    }
    verticalStretch_ = clamped;
    markLayoutDirty();
}

int Widget::getExplicitWidth() const { return explicitWidth_; }
int Widget::getExplicitHeight() const { return explicitHeight_; }
int Widget::getMinWidth() const { return minWidth_; }
int Widget::getMinHeight() const { return minHeight_; }
int Widget::getMaxWidth() const { return maxWidth_; }
int Widget::getMaxHeight() const { return maxHeight_; }
float Widget::getHorizontalStretch() const { return horizontalStretch_; }
float Widget::getVerticalStretch() const { return verticalStretch_; }

void Widget::setVisible(bool visible) {
    if (visible_ == visible) {
        return;
    }
    if (!visible) {
        collectSubtreeDirtyBounds(*this, pendingDirtyRects_);
    }
    visible_ = visible;
    if (visible) {
        const Rect newDirty = getPaintDirtyBounds();
        if (!newDirty.isEmpty()) {
            pendingDirtyRects_.push_back(newDirty);
        }
    }
    if (positionMode_ == PositionMode::Absolute && !bounds_.isEmpty() && !isLayoutDirty_) {
        isPaintDirty_ = true;
    } else {
        markLayoutDirty();
        isPaintDirty_ = true;
    }
}

bool Widget::isVisible() const {
    return visible_;
}

void Widget::setPositionMode(PositionMode mode) {
    if (positionMode_ == mode) {
        return;
    }
    positionMode_ = mode;
    markLayoutDirty();
}

PositionMode Widget::getPositionMode() const {
    return positionMode_;
}

void Widget::setPosition(int x, int y) {
    if (positionMode_ == PositionMode::Absolute && posX_ == x && posY_ == y) {
        return;
    }
    positionMode_ = PositionMode::Absolute;
    posX_ = x;
    posY_ = y;
    markLayoutDirty();
}

int Widget::getPositionX() const {
    return posX_;
}

int Widget::getPositionY() const {
    return posY_;
}

void Widget::setZIndex(int zIndex) {
    if (zIndex_ == zIndex) {
        return;
    }
    zIndex_ = zIndex;
    markPaintDirty();
}

int Widget::getZIndex() const {
    return zIndex_;
}

void Widget::setClampToParent(bool clamp) {
    clampToParent_ = clamp;
}

bool Widget::shouldClampToParent() const {
    return clampToParent_;
}

void Widget::setTooltip(std::string tooltip) {
    tooltip_ = std::move(tooltip);
}

const std::string& Widget::getTooltip() const {
    return tooltip_;
}

void Widget::setOpacity(float opacity) {
    const float clamped = std::clamp(opacity, 0.0f, 1.0f);
    if (std::fabs(opacity_ - clamped) < 0.0005f) {
        return;
    }
    opacity_ = clamped;
    markPaintDirty();
}

float Widget::getOpacity() const {
    return opacity_;
}

void Widget::setOffset(float offsetX, float offsetY) {
    if (std::fabs(offsetX_ - offsetX) < 0.0005f && std::fabs(offsetY_ - offsetY) < 0.0005f) {
        return;
    }
    const Rect oldVisual = getVisualBounds();
    offsetX_ = offsetX;
    offsetY_ = offsetY;
    const Rect newVisual = getVisualBounds();

    if (!oldVisual.isEmpty()) {
        pendingDirtyRects_.push_back(oldVisual);
    }
    if (!newVisual.isEmpty()) {
        pendingDirtyRects_.push_back(newVisual);
    }
    isPaintDirty_ = true;
}

float Widget::getOffsetX() const {
    return offsetX_;
}

float Widget::getOffsetY() const {
    return offsetY_;
}

void Widget::setClipsChildren(bool clips) {
    if (clipsChildren_ == clips) {
        return;
    }
    clipsChildren_ = clips;
    markPaintDirty();
}

bool Widget::getClipsChildren() const {
    return clipsChildren_;
}

int Widget::getMeasuredWidth() const {
    return measuredWidth_;
}

int Widget::getMeasuredHeight() const {
    return measuredHeight_;
}

bool Widget::containsPoint(int x, int y) const {
    if (!visible_) {
        return false;
    }
    const Rect visual = getVisualBounds();
    return x >= visual.x && x < visual.x + visual.width &&
           y >= visual.y && y < visual.y + visual.height;
}

void Widget::markLayoutDirty() {
    Widget* current = this;
    while (current) {
        if (current->isLayoutDirty_) {
            break;
        }
        current->isLayoutDirty_ = true;
        current = current->parent_;
    }
}

bool Widget::isLayoutDirty() const {
    return isLayoutDirty_;
}

void Widget::clearLayoutDirtyRecursive() {
    isLayoutDirty_ = false;
    for (auto& child : children_) {
        child->clearLayoutDirtyRecursive();
    }
}

void Widget::markPaintDirty() {
    isPaintDirty_ = true;
}

void Widget::markPaintDirtyRect(const Rect& rect) {
    if (rect.isEmpty()) {
        return;
    }
    isPaintDirty_ = true;
    pendingDirtyRects_.push_back(rect);
}

bool Widget::isPaintDirty() const {
    return isPaintDirty_;
}

bool Widget::hasPaintDirtyInSubtree() const {
    if (isPaintDirty_ || !pendingDirtyRects_.empty()) {
        return true;
    }
    for (const auto& child : children_) {
        if (child->hasPaintDirtyInSubtree()) {
            return true;
        }
    }
    return false;
}

void Widget::collectPaintDirtyRects(std::vector<Rect>& outDirtyRects) {
    if (isPaintDirty_) {
        addUniqueDirtyRect(outDirtyRects, getPaintDirtyBounds());
        isPaintDirty_ = false;
    }
    for (const Rect& rect : pendingDirtyRects_) {
        addUniqueDirtyRect(outDirtyRects, rect);
    }
    pendingDirtyRects_.clear();

    for (auto& child : children_) {
        child->collectPaintDirtyRects(outDirtyRects);
    }
}

void Widget::collectAllIds(std::vector<std::string>& outIds) const {
    if (!id_.empty()) {
        outIds.push_back(id_);
    }
    for (const auto& child : children_) {
        child->collectAllIds(outIds);
    }
}

void Widget::measure(GlyphCache& glyphCache) {
    int maxChildWidth = 0;
    int maxChildHeight = 0;
    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        child->measure(glyphCache);
        if (child->getPositionMode() == PositionMode::Absolute) {
            continue;
        }
        maxChildWidth = std::max(maxChildWidth, child->getMeasuredWidth());
        maxChildHeight = std::max(maxChildHeight, child->getMeasuredHeight());
    }
    setMeasuredSize(maxChildWidth, maxChildHeight);
}

void Widget::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
    applyBounds(availableBounds);
    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        if (child->getPositionMode() == PositionMode::Absolute) {
            layoutAbsoluteChild(*child, bounds_, glyphCache);
            continue;
        }
        child->layout(availableBounds, glyphCache);
    }
}

void Widget::paint(IRenderBackend& renderer, GlyphCache& glyphCache) const {
    if (!visible_) {
        return;
    }

    if (opacity_ > 0.0f) {
        paintSelf(renderer, glyphCache);
    }

    auto collectOrdered = [&]() {
        bool hasCustomZ = false;
        for (const auto& child : children_) {
            if (child->getZIndex() != 0) {
                hasCustomZ = true;
                break;
            }
        }
        std::vector<const Widget*> ordered;
        ordered.reserve(children_.size());
        for (const auto& child : children_) {
            ordered.push_back(child.get());
        }
        if (hasCustomZ) {
            std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* a, const Widget* b) {
                return a->getZIndex() < b->getZIndex();
            });
        }
        return ordered;
    };

    const std::vector<const Widget*> ordered = collectOrdered();

    if (clipsChildren_) {
        const Rect visual = getVisualBounds();
        renderer.pushClipRect(visual);
        for (const Widget* child : ordered) {
            child->paint(renderer, glyphCache);
        }
        renderer.popClipRect();
    } else {
        for (const Widget* child : ordered) {
            child->paint(renderer, glyphCache);
        }
    }

    if (opacity_ > 0.0f) {
        paintOverlay(renderer, glyphCache);
    }
}

void Widget::paintClipped(
    IRenderBackend& renderer,
    GlyphCache& glyphCache,
    const Rect& clipRect,
    std::vector<std::string>* outPaintedIds) const {
    if (!visible_) {
        return;
    }

    const Rect visual = getVisualBounds();
    if (!visual.intersects(clipRect)) {
        return;
    }

    if (opacity_ > 0.0f) {
        paintSelf(renderer, glyphCache);
        if (outPaintedIds && !id_.empty()) {
            outPaintedIds->push_back(id_);
        }
    }

    bool hasCustomZ = false;
    for (const auto& child : children_) {
        if (child->getZIndex() != 0) {
            hasCustomZ = true;
            break;
        }
    }
    std::vector<const Widget*> ordered;
    ordered.reserve(children_.size());
    for (const auto& child : children_) {
        ordered.push_back(child.get());
    }
    if (hasCustomZ) {
        std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* a, const Widget* b) {
            return a->getZIndex() < b->getZIndex();
        });
    }

    if (clipsChildren_) {
        const Rect childClip = intersectRect(clipRect, visual);
        if (!childClip.isEmpty()) {
            renderer.pushClipRect(visual);
            for (const Widget* child : ordered) {
                child->paintClipped(renderer, glyphCache, childClip, outPaintedIds);
            }
            renderer.popClipRect();
        }
    } else {
        for (const Widget* child : ordered) {
            child->paintClipped(renderer, glyphCache, clipRect, outPaintedIds);
        }
    }

    if (opacity_ > 0.0f) {
        paintOverlay(renderer, glyphCache);
    }
}

Widget* Widget::hitTest(int x, int y) {
    if (!visible_ || !containsPoint(x, y)) {
        return nullptr;
    }

    bool hasCustomZ = false;
    for (const auto& child : children_) {
        if (child->getZIndex() != 0) {
            hasCustomZ = true;
            break;
        }
    }

    if (!hasCustomZ) {
        for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
            if (Widget* hit = (*it)->hitTest(x, y)) {
                return hit;
            }
        }
        return this;
    }

    std::vector<Widget*> ordered;
    ordered.reserve(children_.size());
    for (const auto& child : children_) {
        ordered.push_back(child.get());
    }
    std::stable_sort(ordered.begin(), ordered.end(), [](const Widget* a, const Widget* b) {
        return a->getZIndex() < b->getZIndex();
    });
    for (auto it = ordered.rbegin(); it != ordered.rend(); ++it) {
        if (Widget* hit = (*it)->hitTest(x, y)) {
            return hit;
        }
    }

    return this;
}

bool Widget::onMouseDown(int, int, MouseButton) {
    return false;
}

bool Widget::onMouseUp(int, int, MouseButton) {
    return false;
}

void Widget::onMouseMove(int, int) {}

bool Widget::onDoubleClick(int, int, MouseButton) {
    return false;
}

bool Widget::onMouseWheel(int, int, float) {
    return false;
}

void Widget::onMouseEnter() {}

void Widget::onMouseLeave() {}

CursorShape Widget::getCursor() const {
    return CursorShape::Default;
}

bool Widget::isFocusable() const {
    return false;
}

void Widget::onFocusGained() {}

void Widget::onFocusLost() {}

bool Widget::onKeyDown(KeyCode) {
    return false;
}

bool Widget::onTextInput(std::string_view) {
    return false;
}

void Widget::onTick(float) {}

void Widget::paintSelf(IRenderBackend&, GlyphCache&) const {}

void Widget::paintOverlay(IRenderBackend&, GlyphCache&) const {}

void Widget::applyBounds(const Rect& newBounds) {
    if (newBounds != bounds_) {
        const Rect oldDirty = getPaintDirtyBounds();
        if (!oldDirty.isEmpty()) {
            pendingDirtyRects_.push_back(oldDirty);
        }
        bounds_ = newBounds;
        isPaintDirty_ = true;
    }
}

void Widget::setMeasuredSize(int width, int height) {
    measuredWidth_ = clampConstraint(width, explicitWidth_, minWidth_, maxWidth_);
    measuredHeight_ = clampConstraint(height, explicitHeight_, minHeight_, maxHeight_);
}

void Widget::layoutAbsoluteChild(Widget& child, const Rect& containerBounds, GlyphCache& glyphCache) {
    const int childW = child.getExplicitWidth() > 0 ? child.getExplicitWidth() : child.getMeasuredWidth();
    const int childH = child.getExplicitHeight() > 0 ? child.getExplicitHeight() : child.getMeasuredHeight();
    int childX = containerBounds.x + child.getPositionX();
    int childY = containerBounds.y + child.getPositionY();
    if (child.shouldClampToParent()) {
        const int maxX = std::max(containerBounds.x, containerBounds.x + containerBounds.width - childW);
        const int maxY = std::max(containerBounds.y, containerBounds.y + containerBounds.height - childH);
        childX = std::clamp(childX, containerBounds.x, maxX);
        childY = std::clamp(childY, containerBounds.y, maxY);
    }
    const Rect childBounds{
        childX,
        childY,
        std::max(0, childW),
        std::max(0, childH),
    };
    child.layout(childBounds, glyphCache);
}

} // namespace Brute
