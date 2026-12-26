#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/widget/Widget.hpp>

#include <cstdint>

namespace Brute {

// Root container widget representing the window client area.
class BRUTE_API WindowWidget final : public Widget {
public:
    WindowWidget() = default;

    void setBackgroundColor(std::uint32_t bgraColor);
    std::uint32_t getBackgroundColor() const;

    void setPadding(int padding);
    int getPadding() const;

    void layout(const Rect& availableBounds, GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    std::uint32_t backgroundColor_ = packBgra(0x1E, 0x29, 0x3B, 0xFF);
    int padding_ = 24;
};

} // namespace Brute
