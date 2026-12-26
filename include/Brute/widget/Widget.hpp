#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PlatformWindow.hpp>
#include <Brute/render/Types.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace Brute {

class GlyphCache;
class IRenderBackend;

// Scales the alpha channel of a straight-alpha BGRA8888 color by opacity in [0, 1].
constexpr std::uint32_t applyOpacity(std::uint32_t bgraColor, float opacity) {
    const float clamped = opacity < 0.0f ? 0.0f : (opacity > 1.0f ? 1.0f : opacity);
    const std::uint32_t srcA = (bgraColor >> 24) & 0xFFu;
    const std::uint32_t scaledA = static_cast<std::uint32_t>(static_cast<float>(srcA) * clamped + 0.5f);
    return (scaledA << 24) | (bgraColor & 0x00FFFFFFu);
}

enum class PositionMode {
    Flow,
    Absolute,
};

// Base class for all retained-mode native C++ widgets.
// Ownership: each Widget uniquely owns its children via std::unique_ptr<Widget>.
class BRUTE_API Widget {
public:
    Widget() = default;
    virtual ~Widget() = default;

    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;

    Widget& addChild(std::unique_ptr<Widget> child);

    template <typename T, typename... Args>
    T& emplaceChild(Args&&... args) {
        static_assert(std::is_base_of_v<Widget, T>, "T must derive from Brute::Widget");
        auto widget = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *widget;
        addChild(std::move(widget));
        return ref;
    }

    const std::vector<std::unique_ptr<Widget>>& getChildren() const;
    Widget* getParent() const;

    const std::string& getId() const;
    void setId(std::string id);

    const Rect& getBounds() const;
    void setBounds(const Rect& bounds);

    // Visual bounds = layout bounds translated by accumulated (offsetX, offsetY)
    // including ancestor offsets (e.g. ScrollContainer).
    Rect getVisualBounds() const;

    // Bounds that must be invalidated when repainting/hiding this widget
    // (defaults to getVisualBounds(); Popup extends this for its drop shadow).
    virtual Rect getPaintDirtyBounds() const;

    // Sizing constraints & stretch (layout-dirty). 0 means unconstrained / unset.
    void setExplicitWidth(int width);
    void setExplicitHeight(int height);
    void setMinSize(int minWidth, int minHeight);
    void setMaxSize(int maxWidth, int maxHeight);
    void setHorizontalStretch(float stretch);
    void setVerticalStretch(float stretch);

    int getExplicitWidth() const;
    int getExplicitHeight() const;
    int getMinWidth() const;
    int getMinHeight() const;
    int getMaxWidth() const;
    int getMaxHeight() const;
    float getHorizontalStretch() const;
    float getVerticalStretch() const;

    // Visibility: invisible widgets are skipped during measure, layout, paint, and hitTest.
    void setVisible(bool visible);
    bool isVisible() const;

    // Positioning & layering (P2.4).
    void setPositionMode(PositionMode mode);
    PositionMode getPositionMode() const;
    void setPosition(int x, int y);
    int getPositionX() const;
    int getPositionY() const;
    void setZIndex(int zIndex);
    int getZIndex() const;
    void setClampToParent(bool clamp);
    bool shouldClampToParent() const;

    // Optional hover tooltip text.
    void setTooltip(std::string tooltip);
    const std::string& getTooltip() const;

    // Animated visual properties (paint-only invalidation; do not trigger re-layout).
    void setOpacity(float opacity);
    float getOpacity() const;

    void setOffset(float offsetX, float offsetY);
    float getOffsetX() const;
    float getOffsetY() const;

    // When true, child painting is clipped to this widget's visual bounds via the
    // backend clip-rect stack.
    void setClipsChildren(bool clips);
    bool getClipsChildren() const;

    int getMeasuredWidth() const;
    int getMeasuredHeight() const;

    bool containsPoint(int x, int y) const;

    // Two-tier invalidation:
    // - Layout-dirty: size/position/tree structure changed; propagates upward to root.
    // - Paint-dirty: visual change within existing bounds; does NOT trigger re-layout.
    void markLayoutDirty();
    bool isLayoutDirty() const;
    void clearLayoutDirtyRecursive();

    void markPaintDirty();
    void markPaintDirtyRect(const Rect& rect);
    bool isPaintDirty() const;
    bool hasPaintDirtyInSubtree() const;

    // Collects all dirty rectangles across the subtree, clears paint-dirty flags,
    // and prunes empty or subsumed rectangles.
    void collectPaintDirtyRects(std::vector<Rect>& outDirtyRects);

    // Collects IDs of all widgets in the subtree (useful for diagnostic logging).
    void collectAllIds(std::vector<std::string>& outIds) const;

    virtual void measure(GlyphCache& glyphCache);
    virtual void layout(const Rect& availableBounds, GlyphCache& glyphCache);

    // Full recursive paint (ignores dirty rects).
    virtual void paint(IRenderBackend& renderer, GlyphCache& glyphCache) const;

    // Partial paint clipped to clipRect; skips subtrees that do not intersect clipRect.
    void paintClipped(
        IRenderBackend& renderer,
        GlyphCache& glyphCache,
        const Rect& clipRect,
        std::vector<std::string>* outPaintedIds = nullptr) const;

    // Returns the deepest visible widget whose visual bounds contain (x, y).
    virtual Widget* hitTest(int x, int y);

    virtual bool onMouseDown(int x, int y, MouseButton button);
    virtual bool onMouseUp(int x, int y, MouseButton button);
    virtual void onMouseMove(int x, int y);
    virtual bool onDoubleClick(int x, int y, MouseButton button);
    virtual bool onMouseWheel(int x, int y, float scrollDeltaY);
    virtual void onMouseEnter();
    virtual void onMouseLeave();
    virtual CursorShape getCursor() const;

    // Focus & keyboard input (P2.1).
    virtual bool isFocusable() const;
    virtual void onFocusGained();
    virtual void onFocusLost();
    virtual bool onKeyDown(KeyCode key);
    virtual bool onTextInput(std::string_view utf8Text);
    virtual void onTick(float deltaSeconds);

protected:
    // Paints only this widget (before children). Subclasses override this.
    virtual void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const;

    // Optional overlay painted after children (and after popping child clip rect).
    virtual void paintOverlay(IRenderBackend& renderer, GlyphCache& glyphCache) const;

    // Updates bounds_ during layout and records both old and new rects as paint-dirty if changed.
    void applyBounds(const Rect& newBounds);

    // Stores measured size clamped to explicit/min/max constraints.
    void setMeasuredSize(int width, int height);

    // Places an absolute-positioned child relative to containerBounds.
    static void layoutAbsoluteChild(Widget& child, const Rect& containerBounds, GlyphCache& glyphCache);

    std::string id_;
    Rect bounds_;
    int measuredWidth_ = 0;
    int measuredHeight_ = 0;

    int explicitWidth_ = 0;
    int explicitHeight_ = 0;
    int minWidth_ = 0;
    int minHeight_ = 0;
    int maxWidth_ = 0;
    int maxHeight_ = 0;
    float horizontalStretch_ = 0.0f;
    float verticalStretch_ = 0.0f;
    bool visible_ = true;
    PositionMode positionMode_ = PositionMode::Flow;
    int posX_ = 0;
    int posY_ = 0;
    int zIndex_ = 0;
    bool clampToParent_ = false;
    std::string tooltip_;

    float opacity_ = 1.0f;
    float offsetX_ = 0.0f;
    float offsetY_ = 0.0f;
    bool clipsChildren_ = false;
    bool isLayoutDirty_ = true;
    bool isPaintDirty_ = true;
    std::vector<Rect> pendingDirtyRects_;

    Widget* parent_ = nullptr;
    std::vector<std::unique_ptr<Widget>> children_;
};

} // namespace Brute
