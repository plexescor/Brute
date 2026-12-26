#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>

namespace Brute {

// Generic rectangular container supporting solid fills, linear gradients,
// rounded corners, borders, per-side padding, and optional child clipping.
// Replaces HPR's Rectangle, Card, Divider, and decorative badge primitives.
class BRUTE_API Panel final : public Widget {
public:
    Panel() = default;

    void setBackgroundColor(std::uint32_t bgraColor);
    std::uint32_t getBackgroundColor() const;

    void setLinearGradient(float angleDegrees, std::uint32_t startBgra, std::uint32_t endBgra);
    void clearLinearGradient();

    void setBorderRadius(float radius);
    float getBorderRadius() const;

    void setBorder(float width, std::uint32_t colorBgra);
    void setBorderColor(std::uint32_t colorBgra);
    float getBorderWidth() const;
    std::uint32_t getBorderColor() const;

    void setPadding(int padding);
    void setPadding(int left, int top, int right, int bottom);

    void measure(GlyphCache& glyphCache) override;
    void layout(const Rect& availableBounds, GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    std::uint32_t backgroundColor_ = 0; // Transparent by default.
    bool hasGradient_ = false;
    float gradientAngle_ = 150.0f;
    std::uint32_t gradientStart_ = 0;
    std::uint32_t gradientEnd_ = 0;

    float borderRadius_ = 0.0f;
    float borderWidth_ = 0.0f;
    std::uint32_t borderColor_ = 0;

    int paddingLeft_ = 0;
    int paddingTop_ = 0;
    int paddingRight_ = 0;
    int paddingBottom_ = 0;
};

} // namespace Brute
