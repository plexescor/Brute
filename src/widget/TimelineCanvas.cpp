#include <Brute/widget/TimelineCanvas.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/TextRenderer.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void TimelineCanvas::setBlocks(std::vector<TimelineBlock> blocks) {
    blocks_ = std::move(blocks);
    hoveredBlockIndex_ = -1;
    markPaintDirty();
}

const std::vector<TimelineBlock>& TimelineCanvas::getBlocks() const {
    return blocks_;
}

void TimelineCanvas::setMarkers(std::vector<TimelineMarker> markers) {
    markers_ = std::move(markers);
    markPaintDirty();
}

const std::vector<TimelineMarker>& TimelineCanvas::getMarkers() const {
    return markers_;
}

void TimelineCanvas::setZoomFactor(float zoomFactor) {
    const float clamped = std::max(0.1f, zoomFactor);
    if (std::fabs(zoomFactor_ - clamped) < 0.001f) {
        return;
    }
    zoomFactor_ = clamped;
    markPaintDirty();
}

float TimelineCanvas::getZoomFactor() const {
    return zoomFactor_;
}

void TimelineCanvas::setBackgroundColor(std::uint32_t bgraColor) {
    backgroundColor_ = bgraColor;
    markPaintDirty();
}

void TimelineCanvas::setBorder(float width, std::uint32_t colorBgra) {
    borderWidth_ = std::max(0.0f, width);
    borderColor_ = colorBgra;
    markPaintDirty();
}

void TimelineCanvas::setBorderRadius(float radius) {
    borderRadius_ = std::max(0.0f, radius);
    markPaintDirty();
}

void TimelineCanvas::setMarkerColor(std::uint32_t bgraColor) {
    markerColor_ = bgraColor;
    markPaintDirty();
}

void TimelineCanvas::setOnBlockHover(BlockHoverCallback callback) {
    onBlockHover_ = std::move(callback);
}

int TimelineCanvas::getHoveredBlockIndex() const {
    return hoveredBlockIndex_;
}

void TimelineCanvas::measure(GlyphCache&) {
    setMeasuredSize(360, 72);
}

Rect TimelineCanvas::computeBlockRect(const Rect& visual, const TimelineBlock& block) const {
    const int labelAreaH = markers_.empty() ? 8 : 22;
    const int trackTop = visual.y + 8;
    const int trackH = std::max(10, visual.height - labelAreaH - 8);
    const int bx = visual.x + 8 + static_cast<int>(std::lround(block.x * zoomFactor_));
    const int bw = std::max(2, static_cast<int>(std::lround(block.width * zoomFactor_)));
    return {bx, trackTop, bw, trackH};
}

int TimelineCanvas::findBlockAt(int x, int y) const {
    const Rect visual = getVisualBounds();
    for (std::size_t i = blocks_.size(); i > 0; --i) {
        const Rect rect = computeBlockRect(visual, blocks_[i - 1]);
        if (x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height) {
            return static_cast<int>(i - 1);
        }
    }
    return -1;
}

void TimelineCanvas::onMouseMove(int x, int y) {
    const int nextIndex = findBlockAt(x, y);
    if (nextIndex == hoveredBlockIndex_) {
        return;
    }
    hoveredBlockIndex_ = nextIndex;
    markPaintDirty();
    if (onBlockHover_) {
        if (hoveredBlockIndex_ >= 0) {
            onBlockHover_(&blocks_[static_cast<std::size_t>(hoveredBlockIndex_)]);
        } else {
            onBlockHover_(nullptr);
        }
    }
}

void TimelineCanvas::onMouseLeave() {
    if (hoveredBlockIndex_ == -1) {
        return;
    }
    hoveredBlockIndex_ = -1;
    markPaintDirty();
    if (onBlockHover_) {
        onBlockHover_(nullptr);
    }
}

void TimelineCanvas::paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    renderer.fillRoundedRect(
        visual,
        borderRadius_,
        applyOpacity(backgroundColor_, opacity_),
        borderWidth_,
        applyOpacity(borderColor_, opacity_));

    renderer.pushClipRect(visual);

    const int markerY = visual.y + std::max(0, visual.height - 18);
    for (const TimelineMarker& marker : markers_) {
        const int mx = visual.x + 8 + static_cast<int>(std::lround(marker.x * zoomFactor_));
        renderer.fillRect({mx, visual.y + 6, 1, std::max(0, visual.height - 26)}, applyOpacity(0x40FFFFFFu, opacity_));
        if (!marker.label.empty()) {
            drawText(
                renderer,
                glyphCache,
                marker.label,
                mx + 2,
                markerY,
                11,
                applyOpacity(markerColor_, opacity_),
                400);
        }
    }

    for (std::size_t i = 0; i < blocks_.size(); ++i) {
        const Rect rect = computeBlockRect(visual, blocks_[i]);
        const bool isHovered = static_cast<int>(i) == hoveredBlockIndex_;
        renderer.fillRoundedRect(
            rect,
            4.0f,
            applyOpacity(blocks_[i].color, opacity_),
            isHovered ? 2.0f : 0.0f,
            isHovered ? applyOpacity(0xFFFFFFFFu, opacity_) : 0u);
    }

    renderer.popClipRect();
}

} // namespace Brute
