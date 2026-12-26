#include <Brute/widget/HorizontalBox.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void HorizontalBox::setSpacing(int spacing) {
    const int clamped = std::max(0, spacing);
    if (spacing_ == clamped) {
        return;
    }
    spacing_ = clamped;
    markLayoutDirty();
}

int HorizontalBox::getSpacing() const {
    return spacing_;
}

void HorizontalBox::setPadding(int padding) {
    setPadding(padding, padding, padding, padding);
}

void HorizontalBox::setPadding(int left, int top, int right, int bottom) {
    const int cLeft = std::max(0, left);
    const int cTop = std::max(0, top);
    const int cRight = std::max(0, right);
    const int cBottom = std::max(0, bottom);
    if (paddingLeft_ == cLeft && paddingTop_ == cTop &&
        paddingRight_ == cRight && paddingBottom_ == cBottom) {
        return;
    }
    paddingLeft_ = cLeft;
    paddingTop_ = cTop;
    paddingRight_ = cRight;
    paddingBottom_ = cBottom;
    markLayoutDirty();
}

int HorizontalBox::getPaddingLeft() const {
    return paddingLeft_;
}

int HorizontalBox::getPaddingTop() const {
    return paddingTop_;
}

int HorizontalBox::getPaddingRight() const {
    return paddingRight_;
}

int HorizontalBox::getPaddingBottom() const {
    return paddingBottom_;
}

void HorizontalBox::setAlignment(MainAxisAlignment alignment) {
    if (alignment_ == alignment) {
        return;
    }
    alignment_ = alignment;
    markLayoutDirty();
}

MainAxisAlignment HorizontalBox::getAlignment() const {
    return alignment_;
}

void HorizontalBox::setBackgroundColor(std::uint32_t bgraColor) {
    if (backgroundColor_ == bgraColor) {
        return;
    }
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

std::uint32_t HorizontalBox::getBackgroundColor() const {
    return backgroundColor_;
}

void HorizontalBox::measure(GlyphCache& glyphCache) {
    int totalWidth = 0;
    int maxHeight = 0;
    std::size_t visibleCount = 0;

    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        child->measure(glyphCache);
        if (child->getPositionMode() == PositionMode::Absolute) {
            continue;
        }
        totalWidth += child->getMeasuredWidth();
        maxHeight = std::max(maxHeight, child->getMeasuredHeight());
        ++visibleCount;
    }
    if (visibleCount > 1) {
        totalWidth += spacing_ * static_cast<int>(visibleCount - 1);
    }

    setMeasuredSize(
        totalWidth + paddingLeft_ + paddingRight_,
        maxHeight + paddingTop_ + paddingBottom_);
}

void HorizontalBox::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
    applyBounds(availableBounds);

    std::vector<Widget*> visibleChildren;
    visibleChildren.reserve(children_.size());
    int totalChildWidth = 0;
    float totalStretch = 0.0f;

    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        if (child->getPositionMode() == PositionMode::Absolute) {
            layoutAbsoluteChild(*child, bounds_, glyphCache);
            continue;
        }
        visibleChildren.push_back(child.get());
        totalChildWidth += child->getMeasuredWidth();
        totalStretch += child->getHorizontalStretch();
    }

    const std::size_t count = visibleChildren.size();
    if (count == 0) {
        return;
    }

    const int innerX = bounds_.x + paddingLeft_;
    const int innerY = bounds_.y + paddingTop_;
    const int innerWidth = std::max(0, bounds_.width - paddingLeft_ - paddingRight_);
    const int innerHeight = std::max(0, bounds_.height - paddingTop_ - paddingBottom_);

    const int baseSpacing = spacing_ * static_cast<int>(count > 1 ? count - 1 : 0);
    const int freeSpace = std::max(0, innerWidth - totalChildWidth - baseSpacing);
    const bool distributeStretch = totalStretch > 0.0f;

    double cursorX = static_cast<double>(innerX);
    double gap = static_cast<double>(spacing_);

    if (!distributeStretch) {
        switch (alignment_) {
        case MainAxisAlignment::Start:
            break;
        case MainAxisAlignment::Center:
            cursorX += static_cast<double>(freeSpace) * 0.5;
            break;
        case MainAxisAlignment::End:
            cursorX += static_cast<double>(freeSpace);
            break;
        case MainAxisAlignment::SpaceBetween:
            if (count > 1) {
                gap += static_cast<double>(freeSpace) / static_cast<double>(count - 1);
            }
            break;
        case MainAxisAlignment::SpaceAround: {
            const double extraPerChild = static_cast<double>(freeSpace) / static_cast<double>(count);
            cursorX += extraPerChild * 0.5;
            gap += extraPerChild;
            break;
        }
        }
    }

    for (Widget* child : visibleChildren) {
        int childWidth = child->getMeasuredWidth();
        if (distributeStretch && child->getHorizontalStretch() > 0.0f) {
            childWidth += static_cast<int>(std::lround(
                static_cast<double>(freeSpace) * (child->getHorizontalStretch() / totalStretch)));
        }
        const int measuredH = child->getMeasuredHeight();
        const int childHeight = measuredH > 0 ? measuredH : innerHeight;
        const int childY = innerY + (innerHeight - childHeight) / 2;

        const Rect childBounds{
            static_cast<int>(std::lround(cursorX)),
            childY,
            std::max(0, childWidth),
            childHeight,
        };
        child->layout(childBounds, glyphCache);
        cursorX += static_cast<double>(childBounds.width) + gap;
    }
}

void HorizontalBox::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const std::uint32_t effectiveColor = applyOpacity(backgroundColor_, opacity_);
    if (((effectiveColor >> 24) & 0xFFu) > 0u) {
        renderer.fillRect(getVisualBounds(), effectiveColor);
    }
}

} // namespace Brute
