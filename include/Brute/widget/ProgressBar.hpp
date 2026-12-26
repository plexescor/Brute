#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>

namespace Brute {

// Rounded horizontal progress bar with solid or linear-gradient fill.
// setRatio() is paint-only (no layout pass).
class BRUTE_API ProgressBar final : public Widget {
public:
    ProgressBar() = default;

    void setRatio(float ratio);
    float getRatio() const;

    void setTrackColor(std::uint32_t bgraColor);
    void setFillColor(std::uint32_t bgraColor);
    void setFillGradient(float angleDegrees, std::uint32_t startBgra, std::uint32_t endBgra);
    void setBorderRadius(float radius);

    void measure(GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    float ratio_ = 0.0f;
    float borderRadius_ = 4.0f;
    std::uint32_t trackColor_ = 0xFF282E38u;
    std::uint32_t fillColor_ = 0xFF3B82F6u;

    bool hasGradient_ = false;
    float gradientAngle_ = 0.0f;
    std::uint32_t gradientStart_ = 0;
    std::uint32_t gradientEnd_ = 0;
};

} // namespace Brute
