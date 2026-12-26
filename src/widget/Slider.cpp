#include <Brute/widget/Slider.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

void Slider::setRange(float minValue, float maxValue, float step) {
    minValue_ = minValue;
    maxValue_ = std::max(minValue, maxValue);
    step_ = std::max(0.0f, step);
    value_ = clampAndSnap(value_);
    markPaintDirty();
}

void Slider::setValue(float value, bool notify) {
    const float next = clampAndSnap(value);
    if (std::fabs(value_ - next) < 0.0001f) {
        return;
    }
    value_ = next;
    markPaintDirty();
    if (notify && onChanged_) {
        onChanged_(value_);
    }
}

float Slider::getValue() const { return value_; }
float Slider::getMinValue() const { return minValue_; }
float Slider::getMaxValue() const { return maxValue_; }
float Slider::getStep() const { return step_; }

void Slider::setTrackColor(std::uint32_t color) {
    trackColor_ = color;
    markPaintDirty();
}

void Slider::setFillColor(std::uint32_t color) {
    fillColor_ = color;
    markPaintDirty();
}

void Slider::setThumbColor(std::uint32_t color) {
    thumbColor_ = color;
    markPaintDirty();
}

void Slider::setOnChanged(ChangeCallback callback) {
    onChanged_ = std::move(callback);
}

void Slider::measure(GlyphCache&) {
    setMeasuredSize(200, 24);
}

bool Slider::onMouseDown(int x, int, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    isDragging_ = true;
    updateFromMouseX(x);
    return true;
}

void Slider::onMouseMove(int x, int) {
    if (!isDragging_) {
        return;
    }
    updateFromMouseX(x);
}

bool Slider::onMouseUp(int, int, MouseButton button) {
    if (button != MouseButton::Left || !isDragging_) {
        return false;
    }
    isDragging_ = false;
    markPaintDirty();
    return true;
}

void Slider::onMouseEnter() {
    isHovered_ = true;
    markPaintDirty();
}

void Slider::onMouseLeave() {
    isHovered_ = false;
    markPaintDirty();
}

CursorShape Slider::getCursor() const {
    return CursorShape::Pointer;
}

float Slider::clampAndSnap(float raw) const {
    float v = std::clamp(raw, minValue_, maxValue_);
    if (step_ > 0.0f) {
        const float steps = std::round((v - minValue_) / step_);
        v = std::clamp(minValue_ + steps * step_, minValue_, maxValue_);
    }
    return v;
}

void Slider::updateFromMouseX(int x) {
    const Rect visual = getVisualBounds();
    const int thumbRadius = 8;
    const int usableW = std::max(1, visual.width - thumbRadius * 2);
    const float ratio = std::clamp(
        static_cast<float>(x - (visual.x + thumbRadius)) / static_cast<float>(usableW),
        0.0f,
        1.0f);
    const float raw = minValue_ + ratio * (maxValue_ - minValue_);
    setValue(raw, true);
}

void Slider::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    const int thumbSize = 16;
    const int thumbRadius = thumbSize / 2;
    const int trackH = 6;
    const int trackX = visual.x + thumbRadius;
    const int trackW = std::max(1, visual.width - thumbSize);
    const int trackY = visual.y + (visual.height - trackH) / 2;

    renderer.fillRoundedRect(
        {trackX, trackY, trackW, trackH},
        3.0f,
        applyOpacity(trackColor_, opacity_));

    const float span = maxValue_ - minValue_;
    const float ratio = span > 0.0f ? std::clamp((value_ - minValue_) / span, 0.0f, 1.0f) : 0.0f;
    const int fillW = static_cast<int>(std::lround(static_cast<float>(trackW) * ratio));
    if (fillW > 0) {
        renderer.fillRoundedRect(
            {trackX, trackY, fillW, trackH},
            3.0f,
            applyOpacity(fillColor_, opacity_));
    }

    const int thumbX = trackX + fillW - thumbRadius;
    const int thumbY = visual.y + (visual.height - thumbSize) / 2;
    const std::uint32_t border = (isDragging_ || isHovered_) ? fillColor_ : 0xFF9CA3AFu;
    renderer.fillRoundedRect(
        {thumbX, thumbY, thumbSize, thumbSize},
        static_cast<float>(thumbRadius),
        applyOpacity(thumbColor_, opacity_),
        1.5f,
        applyOpacity(border, opacity_));
}

} // namespace Brute
