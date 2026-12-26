#include <Brute/widget/ProgressBar.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void ProgressBar::setRatio(float ratio) {
    const float clamped = std::clamp(ratio, 0.0f, 1.0f);
    if (std::fabs(ratio_ - clamped) < 0.0005f) {
        return;
    }
    ratio_ = clamped;
    markPaintDirty();
}

float ProgressBar::getRatio() const {
    return ratio_;
}

void ProgressBar::setTrackColor(std::uint32_t bgraColor) {
    trackColor_ = bgraColor;
    markPaintDirty();
}

void ProgressBar::setFillColor(std::uint32_t bgraColor) {
    hasGradient_ = false;
    fillColor_ = bgraColor;
    markPaintDirty();
}

void ProgressBar::setFillGradient(float angleDegrees, std::uint32_t startBgra, std::uint32_t endBgra) {
    hasGradient_ = true;
    gradientAngle_ = angleDegrees;
    gradientStart_ = startBgra;
    gradientEnd_ = endBgra;
    markPaintDirty();
}

void ProgressBar::setBorderRadius(float radius) {
    borderRadius_ = std::max(0.0f, radius);
    markPaintDirty();
}

void ProgressBar::measure(GlyphCache&) {
    setMeasuredSize(160, 8);
}

void ProgressBar::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    renderer.fillRoundedRect(
        visual,
        borderRadius_,
        applyOpacity(trackColor_, opacity_));

    const int fillW = static_cast<int>(std::lround(static_cast<float>(visual.width) * ratio_));
    if (fillW <= 0) {
        return;
    }

    const Rect fillRect{visual.x, visual.y, fillW, visual.height};
    if (hasGradient_) {
        renderer.fillLinearGradient(
            fillRect,
            borderRadius_,
            gradientAngle_,
            applyOpacity(gradientStart_, opacity_),
            applyOpacity(gradientEnd_, opacity_));
    } else {
        renderer.fillRoundedRect(
            fillRect,
            borderRadius_,
            applyOpacity(fillColor_, opacity_));
    }
}

} // namespace Brute
