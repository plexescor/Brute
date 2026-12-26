#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>

namespace Brute {

// Horizontal drag splitter bar with RowResize cursor (equivalent to HPR's VerticalResizeHandle).
// Hover/press chrome is paint-only; drag callbacks emit incremental deltaY values.
class BRUTE_API ResizeHandle final : public Widget {
public:
    using DragMoveCallback = std::function<void(int)>;
    using SimpleCallback = std::function<void()>;

    ResizeHandle() = default;

    void setBarColor(std::uint32_t idleColor, std::uint32_t hoverColor);
    void setOnDragMoved(DragMoveCallback callback);
    void setOnDragFinished(SimpleCallback callback);
    void setOnDoubleClicked(SimpleCallback callback);

    void measure(GlyphCache& glyphCache) override;
    bool onMouseDown(int x, int y, MouseButton button) override;
    void onMouseMove(int x, int y) override;
    bool onMouseUp(int x, int y, MouseButton button) override;
    bool onDoubleClick(int x, int y, MouseButton button) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    CursorShape getCursor() const override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    bool isHovered_ = false;
    bool isDragging_ = false;
    int lastDragY_ = 0;

    std::uint32_t idleColor_ = 0xFF374151u;
    std::uint32_t hoverColor_ = 0xFF60A5FAu;

    DragMoveCallback onDragMoved_;
    SimpleCallback onDragFinished_;
    SimpleCallback onDoubleClicked_;
};

} // namespace Brute
