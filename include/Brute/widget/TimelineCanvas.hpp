#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace Brute {

struct TimelineBlock {
    float x = 0.0f;
    float width = 0.0f;
    std::uint32_t color = 0xFF3B82F6u;
    std::string appName;
    std::string duration;
    std::string timeRange;
};

struct TimelineMarker {
    float x = 0.0f;
    std::string label;
};

// Renders positioned TimelineBlock rectangles and TimelineMarker labels with zoomFactor
// and hover detection (paint-only on block/marker/hover updates).
class BRUTE_API TimelineCanvas final : public Widget {
public:
    using BlockHoverCallback = std::function<void(const TimelineBlock*)>;

    TimelineCanvas() = default;

    void setBlocks(std::vector<TimelineBlock> blocks);
    const std::vector<TimelineBlock>& getBlocks() const;

    void setMarkers(std::vector<TimelineMarker> markers);
    const std::vector<TimelineMarker>& getMarkers() const;

    void setZoomFactor(float zoomFactor);
    float getZoomFactor() const;

    void setBackgroundColor(std::uint32_t bgraColor);
    void setBorder(float width, std::uint32_t colorBgra);
    void setBorderRadius(float radius);
    void setMarkerColor(std::uint32_t bgraColor);
    void setOnBlockHover(BlockHoverCallback callback);

    int getHoveredBlockIndex() const;

    void measure(GlyphCache& glyphCache) override;
    void onMouseMove(int x, int y) override;
    void onMouseLeave() override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    int findBlockAt(int x, int y) const;
    Rect computeBlockRect(const Rect& visual, const TimelineBlock& block) const;

    std::vector<TimelineBlock> blocks_;
    std::vector<TimelineMarker> markers_;
    float zoomFactor_ = 1.0f;
    int hoveredBlockIndex_ = -1;

    std::uint32_t backgroundColor_ = 0xFF181C23u;
    std::uint32_t borderColor_ = 0xFF2D3542u;
    std::uint32_t markerColor_ = 0xFF9CA3AFu;
    float borderWidth_ = 1.0f;
    float borderRadius_ = 8.0f;

    BlockHoverCallback onBlockHover_;
};

} // namespace Brute
