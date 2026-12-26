#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>

namespace Brute {

// Horizontal range slider with pointer-capture dragging and optional step snapping.
// Value changes and thumb dragging are paint-only updates.
class BRUTE_API Slider final : public Widget {
public:
    using ChangeCallback = std::function<void(float)>;

    Slider() = default;

    void setRange(float minValue, float maxValue, float step = 0.0f);
    void setValue(float value, bool notify = false);

    float getValue() const;
    float getMinValue() const;
    float getMaxValue() const;
    float getStep() const;

    void setTrackColor(std::uint32_t color);
    void setFillColor(std::uint32_t color);
    void setThumbColor(std::uint32_t color);
    void setOnChanged(ChangeCallback callback);

    void measure(GlyphCache& glyphCache) override;
    bool onMouseDown(int x, int y, MouseButton button) override;
    void onMouseMove(int x, int y) override;
    bool onMouseUp(int x, int y, MouseButton button) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    CursorShape getCursor() const override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    float clampAndSnap(float raw) const;
    void updateFromMouseX(int x);

    float minValue_ = 0.0f;
    float maxValue_ = 100.0f;
    float step_ = 0.0f;
    float value_ = 0.0f;

    bool isDragging_ = false;
    bool isHovered_ = false;

    std::uint32_t trackColor_ = 0xFF374151u;
    std::uint32_t fillColor_ = 0xFF3B82F6u;
    std::uint32_t thumbColor_ = 0xFFFFFFFFu;
    ChangeCallback onChanged_;
};

} // namespace Brute
