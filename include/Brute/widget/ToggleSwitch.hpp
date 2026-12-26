#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>

namespace Brute {

// Boolean toggle switch with animated thumb slide (paint-only updates).
// Replaces HPR's Switch / ToggleSetting chrome.
class BRUTE_API ToggleSwitch final : public Widget {
public:
    using ChangeCallback = std::function<void(bool)>;

    ToggleSwitch() = default;

    void setChecked(bool checked, bool notify = false);
    bool isChecked() const;

    void setTrackColors(std::uint32_t offColor, std::uint32_t onColor);
    void setThumbColor(std::uint32_t color);
    void setOnChanged(ChangeCallback callback);

    void measure(GlyphCache& glyphCache) override;
    bool onMouseDown(int x, int y, MouseButton button) override;
    bool onMouseUp(int x, int y, MouseButton button) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    CursorShape getCursor() const override;

    bool isFocusable() const override;
    bool onKeyDown(KeyCode key) override;
    void onTick(float deltaSeconds) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    bool checked_ = false;
    float thumbProgress_ = 0.0f; // 0 = off, 1 = on
    bool isHovered_ = false;
    bool isPressed_ = false;

    std::uint32_t offTrackColor_ = 0xFF374151u;
    std::uint32_t onTrackColor_ = 0xFF3B82F6u;
    std::uint32_t thumbColor_ = 0xFFFFFFFFu;
    ChangeCallback onChanged_;
};

} // namespace Brute
