#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/widget/Widget.hpp>

#include <cstdint>

namespace Brute {

// Generic vertically scrollable container wrapping arbitrary child widget trees.
// Uses nested pushClipRect/popClipRect and shifts children via visual offsetY so
// scrolling stays paint-only without re-laying out the child tree.
class BRUTE_API ScrollContainer final : public Widget {
public:
    ScrollContainer();

    void setScrollOffset(float offsetY);
    float getScrollOffset() const;

    void setBackgroundColor(std::uint32_t bgraColor);
    std::uint32_t getBackgroundColor() const;

    void setScrollStep(float pixelsPerWheelNotch);

    void measure(GlyphCache& glyphCache) override;
    void layout(const Rect& availableBounds, GlyphCache& glyphCache) override;

    bool onMouseDown(int x, int y, MouseButton button) override;
    bool onMouseUp(int x, int y, MouseButton button) override;
    void onMouseMove(int x, int y) override;
    bool onMouseWheel(int x, int y, float scrollDeltaY) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;
    void paintOverlay(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    float getMaxScrollOffset() const;
    bool hasScrollbar() const;
    Rect getScrollbarTrackRect() const;
    Rect getScrollbarThumbRect() const;
    void clampScrollOffset();
    void applyScrollToChildren();

    int contentHeight_ = 0;
    float scrollOffsetY_ = 0.0f;
    float scrollStep_ = 48.0f;
    int scrollbarWidth_ = 8;

    bool isDraggingThumb_ = false;
    int dragStartMouseY_ = 0;
    float dragStartScrollOffset_ = 0.0f;

    std::uint32_t backgroundColor_ = 0;
    std::uint32_t scrollbarTrackColor_ = packBgra(0x1E, 0x29, 0x3B, 0xCC);
    std::uint32_t scrollbarThumbColor_ = packBgra(0x64, 0x74, 0x8B, 0xFF);
};

} // namespace Brute
