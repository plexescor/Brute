#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/LayoutTypes.hpp>
#include <Brute/widget/Widget.hpp>

#include <cstdint>

namespace Brute {

// Vertical stacking container that arranges children top-to-bottom.
class BRUTE_API VerticalBox final : public Widget {
public:
    VerticalBox() = default;

    void setSpacing(int spacing);
    int getSpacing() const;

    void setPadding(int padding);
    void setPadding(int left, int top, int right, int bottom);
    int getPaddingLeft() const;
    int getPaddingTop() const;
    int getPaddingRight() const;
    int getPaddingBottom() const;

    void setAlignment(MainAxisAlignment alignment);
    MainAxisAlignment getAlignment() const;

    void setBackgroundColor(std::uint32_t bgraColor);
    std::uint32_t getBackgroundColor() const;

    void measure(GlyphCache& glyphCache) override;
    void layout(const Rect& availableBounds, GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    int spacing_ = 16;
    int paddingLeft_ = 20;
    int paddingTop_ = 20;
    int paddingRight_ = 20;
    int paddingBottom_ = 20;
    MainAxisAlignment alignment_ = MainAxisAlignment::Start;
    std::uint32_t backgroundColor_ = 0; // Transparent by default.
};

} // namespace Brute
