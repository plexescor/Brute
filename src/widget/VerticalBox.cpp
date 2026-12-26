#include <Brute/widget/VerticalBox.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void VerticalBox::setSpacing(int spacing) {
    const int clamped = std::max(0, spacing);
    if (spacing_ == clamped) {
        return;
    }
    spacing_ = clamped;
    markLayoutDirty();
}

int VerticalBox::getSpacing() const {
    return spacing_;
}

void VerticalBox::setPadding(int padding) {
    setPadding(padding, padding, padding, padding);
}

void VerticalBox::setPadding(int left, int top, int right, int bottom) {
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

int VerticalBox::getPaddingLeft() const { return paddingLeft_; }
int VerticalBox::getPaddingTop() const { return paddingTop_; }
int VerticalBox::getPaddingRight() const { return paddingRight_; }
int VerticalBox::getPaddingBottom() const { return paddingBottom_; }

void VerticalBox::setAlignment(MainAxisAlignment alignment) {
    if (alignment_ == alignment) {
        return;
    }
    alignment_ = alignment;
    markLayoutDirty();
}

MainAxisAlignment VerticalBox::getAlignment() const {
    return alignment_;
}

void VerticalBox::setBackgroundColor(std::uint32_t bgraColor) {
    if (backgroundColor_ == bgraColor) {
        return;
    }
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

std::uint32_t VerticalBox::getBackgroundColor() const {
    return backgroundColor_;
}

void VerticalBox::measure(GlyphCache& glyphCache) {
    int maxWidth = 0;
    int totalHeight = 0;
    std::size_t visibleCount = 0;

    for (auto& child : children_) {
        if (!child->isVisible()) {
            continue;
        }
        child->measure(glyphCache);
        if (child->getPositionMode() == PositionMode::Absolute) {
            continue;
        }
        maxWidth = std::max(maxWidth, child->getMeasuredWidth());
        totalHeight += child->getMeasuredHeight();
        ++visibleCount;
    }
    if (visibleCount > 1) {
        totalHeight += spacing_ * static_cast<int>(visibleCount - 1);
    }

    setMeasuredSize(maxWidth + paddingLeft_ + paddingRight_, totalHeight + paddingTop_ + paddingBottom_);
}

void VerticalBox::layout(const Rect& availableBounds, GlyphCache& glyphCache) {
    applyBounds(availableBounds);

    std::vector<Widget*> visibleChildren;
    visibleChildren.reserve(children_.size());
    int totalChildHeight = 0;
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
        totalChildHeight += child->getMeasuredHeight();
        totalStretch += child->getVerticalStretch();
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
    const int freeSpace = std::max(0, innerHeight - totalChildHeight - baseSpacing);
    const bool distributeStretch = totalStretch > 0.0f;

    double cursorY = static_cast<double>(innerY);
    double gap = static_cast<double>(spacing_);

    if (!distributeStretch) {
        switch (alignment_) {
        case MainAxisAlignment::Start:
            break;
        case MainAxisAlignment::Center:
            cursorY += static_cast<double>(freeSpace) * 0.5;
            break;
        case MainAxisAlignment::End:
            cursorY += static_cast<double>(freeSpace);
            break;
        case MainAxisAlignment::SpaceBetween:
            if (count > 1) {
                gap += static_cast<double>(freeSpace) / static_cast<double>(count - 1);
            }
            break;
        case MainAxisAlignment::SpaceAround: {
            const double extra = static_cast<double>(freeSpace) / static_cast<double>(count);
            cursorY += extra * 0.5;
            gap += extra;
            break;
        }
        }
    }

    for (Widget* child : visibleChildren) {
        int childHeight = child->getMeasuredHeight();
        if (distributeStretch && child->getVerticalStretch() > 0.0f) {
            childHeight += static_cast<int>(std::lround(
                static_cast<double>(freeSpace) * (child->getVerticalStretch() / totalStretch)));
        }
        int childWidth = innerWidth;
        if (child->getExplicitWidth() > 0) {
            childWidth = std::min(innerWidth, child->getExplicitWidth());
        } else if (child->getMaxWidth() > 0) {
            childWidth = std::min(childWidth, child->getMaxWidth());
        }

        const Rect childBounds{
            innerX,
            static_cast<int>(std::lround(cursorY)),
            childWidth,
            std::max(0, childHeight),
        };
        child->layout(childBounds, glyphCache);
        cursorY += static_cast<double>(childBounds.height) + gap;
    }
}

void VerticalBox::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const std::uint32_t effectiveColor = applyOpacity(backgroundColor_, opacity_);
    if (((effectiveColor >> 24) & 0xFFu) > 0u) {
        renderer.fillRect(getVisualBounds(), effectiveColor);
    }
}

} // namespace Brute
