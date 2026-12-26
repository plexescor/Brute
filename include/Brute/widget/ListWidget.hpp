#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Brute {

// Scrollable item list widget supporting mouse wheel scrolling, scrollbar dragging,
// per-item hover/selection highlights, onSelect(index, item), and dynamic item updates.
// Note: C++ indices are 0-based; Lua bindings convert to/from 1-based indices.
class BRUTE_API ListWidget final : public Widget {
public:
    using SelectCallback = std::function<void(int index, const std::string& item)>;

    ListWidget() = default;

    void setItems(std::vector<std::string> items);
    void appendItem(std::string item);
    void clearItems();
    const std::vector<std::string>& getItems() const;

    void setSelectedIndex(int index);
    int getSelectedIndex() const;

    void setItemHeight(int height);
    int getItemHeight() const;

    void setFontSize(int pixelHeight);
    int getFontSize() const;

    void setPreferredSize(int width, int height);
    void setScrollOffset(float offsetY);
    float getScrollOffset() const;

    void setColors(
        std::uint32_t backgroundBgra,
        std::uint32_t rowEvenBgra,
        std::uint32_t rowOddBgra,
        std::uint32_t rowHoverBgra,
        std::uint32_t rowSelectedBgra,
        std::uint32_t textBgra);

    void setOnSelect(SelectCallback callback);

    void measure(GlyphCache& glyphCache) override;

    bool onMouseDown(int x, int y, MouseButton button) override;
    bool onMouseUp(int x, int y, MouseButton button) override;
    void onMouseMove(int x, int y) override;
    bool onMouseWheel(int x, int y, float scrollDeltaY) override;
    void onMouseLeave() override;
    CursorShape getCursor() const override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    float getMaxScrollOffset() const;
    bool hasScrollbar() const;
    Rect getScrollbarTrackRect() const;
    Rect getScrollbarThumbRect() const;
    int hitTestRowIndex(int x, int y) const;
    void clampScrollOffset();

    std::vector<std::string> items_;
    int selectedIndex_ = -1;
    int hoveredIndex_ = -1;

    int itemHeight_ = 38;
    int fontSize_ = 16;
    int paddingX_ = 14;
    int scrollbarWidth_ = 8;
    int preferredWidth_ = 0;
    int preferredHeight_ = 220;

    float scrollOffsetY_ = 0.0f;
    bool isDraggingThumb_ = false;
    int dragStartMouseY_ = 0;
    float dragStartScrollOffset_ = 0.0f;

    std::uint32_t backgroundColor_ = packBgra(0x0B, 0x11, 0x20, 0xFF);
    std::uint32_t rowEvenColor_ = packBgra(0x11, 0x18, 0x27, 0xFF);
    std::uint32_t rowOddColor_ = packBgra(0x0F, 0x17, 0x2A, 0xFF);
    std::uint32_t rowHoverColor_ = packBgra(0x1E, 0x29, 0x3B, 0xFF);
    std::uint32_t rowSelectedColor_ = packBgra(0x0D, 0x94, 0x88, 0xFF);
    std::uint32_t textColor_ = packBgra(0xF8, 0xFA, 0xFC, 0xFF);
    std::uint32_t scrollbarTrackColor_ = packBgra(0x1E, 0x29, 0x3B, 0xFF);
    std::uint32_t scrollbarThumbColor_ = packBgra(0x64, 0x74, 0x8B, 0xFF);

    SelectCallback onSelect_;
};

} // namespace Brute
