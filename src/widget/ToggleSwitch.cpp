#include <Brute/widget/ToggleSwitch.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

namespace {

std::uint32_t lerpColor(std::uint32_t a, std::uint32_t b, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    auto mix = [clamped](std::uint32_t ca, std::uint32_t cb) -> std::uint32_t {
        return static_cast<std::uint32_t>(
            std::lround(static_cast<float>(ca) + (static_cast<float>(cb) - static_cast<float>(ca)) * clamped));
    };
    const std::uint32_t alpha = mix((a >> 24) & 0xFFu, (b >> 24) & 0xFFu);
    const std::uint32_t r = mix((a >> 16) & 0xFFu, (b >> 16) & 0xFFu);
    const std::uint32_t g = mix((a >> 8) & 0xFFu, (b >> 8) & 0xFFu);
    const std::uint32_t bl = mix(a & 0xFFu, b & 0xFFu);
    return (alpha << 24) | (r << 16) | (g << 8) | bl;
}

} // namespace

void ToggleSwitch::setChecked(bool checked, bool notify) {
    if (checked_ == checked) {
        return;
    }
    checked_ = checked;
    thumbProgress_ = checked_ ? 1.0f : 0.0f;
    markPaintDirty();
    if (notify && onChanged_) {
        onChanged_(checked_);
    }
}

bool ToggleSwitch::isChecked() const {
    return checked_;
}

void ToggleSwitch::setTrackColors(std::uint32_t offColor, std::uint32_t onColor) {
    offTrackColor_ = offColor;
    onTrackColor_ = onColor;
    markPaintDirty();
}

void ToggleSwitch::setThumbColor(std::uint32_t color) {
    thumbColor_ = color;
    markPaintDirty();
}

void ToggleSwitch::setOnChanged(ChangeCallback callback) {
    onChanged_ = std::move(callback);
}

void ToggleSwitch::measure(GlyphCache&) {
    setMeasuredSize(46, 26);
}

bool ToggleSwitch::onMouseDown(int, int, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    isPressed_ = true;
    markPaintDirty();
    return true;
}

bool ToggleSwitch::onMouseUp(int x, int y, MouseButton button) {
    if (button != MouseButton::Left || !isPressed_) {
        return false;
    }
    isPressed_ = false;
    if (containsPoint(x, y)) {
        checked_ = !checked_;
        if (onChanged_) {
            onChanged_(checked_);
        }
    }
    markPaintDirty();
    return true;
}

void ToggleSwitch::onMouseEnter() {
    isHovered_ = true;
    markPaintDirty();
}

void ToggleSwitch::onMouseLeave() {
    isHovered_ = false;
    markPaintDirty();
}

CursorShape ToggleSwitch::getCursor() const {
    return CursorShape::Pointer;
}

bool ToggleSwitch::isFocusable() const {
    return visible_;
}

bool ToggleSwitch::onKeyDown(KeyCode key) {
    if (key == KeyCode::Enter) {
        checked_ = !checked_;
        markPaintDirty();
        if (onChanged_) {
            onChanged_(checked_);
        }
        return true;
    }
    return false;
}

void ToggleSwitch::onTick(float deltaSeconds) {
    const float target = checked_ ? 1.0f : 0.0f;
    if (std::fabs(thumbProgress_ - target) < 0.002f) {
        return;
    }
    const float speed = 10.0f;
    if (thumbProgress_ < target) {
        thumbProgress_ = std::min(target, thumbProgress_ + deltaSeconds * speed);
    } else {
        thumbProgress_ = std::max(target, thumbProgress_ - deltaSeconds * speed);
    }
    markPaintDirty();
}

void ToggleSwitch::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    const int trackW = 46;
    const int trackH = 24;
    const int trackX = visual.x;
    const int trackY = visual.y + (visual.height - trackH) / 2;
    const Rect trackRect{trackX, trackY, std::min(trackW, visual.width), trackH};

    std::uint32_t trackColor = lerpColor(offTrackColor_, onTrackColor_, thumbProgress_);
    if (isHovered_) {
        trackColor = lerpColor(trackColor, 0xFFFFFFFFu, 0.10f);
    }

    renderer.fillRoundedRect(
        trackRect,
        static_cast<float>(trackRect.height) * 0.5f,
        applyOpacity(trackColor, opacity_));

    const int padding = 3;
    const int thumbSize = std::max(4, trackRect.height - padding * 2);
    const int travel = std::max(0, trackRect.width - thumbSize - padding * 2);
    const int thumbX = trackRect.x + padding + static_cast<int>(std::lround(static_cast<float>(travel) * thumbProgress_));
    const int thumbY = trackRect.y + padding;

    renderer.fillRoundedRect(
        {thumbX, thumbY, thumbSize, thumbSize},
        static_cast<float>(thumbSize) * 0.5f,
        applyOpacity(thumbColor_, opacity_));
}

} // namespace Brute
