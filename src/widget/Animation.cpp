#include <Brute/widget/Animation.hpp>
#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/widget/Button.hpp>
#include <Brute/widget/HorizontalBox.hpp>
#include <Brute/widget/Panel.hpp>
#include <Brute/widget/ProgressBar.hpp>
#include <Brute/widget/TextWidget.hpp>
#include <Brute/widget/VerticalBox.hpp>
#include <Brute/widget/Widget.hpp>
#include <Brute/widget/WindowWidget.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

namespace {

void applyScalarValue(Widget& widget, AnimatedProperty property, float value) {
    switch (property) {
    case AnimatedProperty::Opacity:
        widget.setOpacity(value);
        break;
    case AnimatedProperty::OffsetX:
        widget.setOffset(value, widget.getOffsetY());
        break;
    case AnimatedProperty::OffsetY:
        widget.setOffset(widget.getOffsetX(), value);
        break;
    case AnimatedProperty::Width:
        widget.setExplicitWidth(std::max(0, static_cast<int>(std::lround(value))));
        break;
    case AnimatedProperty::Ratio:
        if (auto* bar = dynamic_cast<ProgressBar*>(&widget)) {
            bar->setRatio(value);
        }
        break;
    default:
        break;
    }
}

void applyColorValue(Widget& widget, AnimatedProperty property, std::uint32_t bgra) {
    if (property == AnimatedProperty::BackgroundColor) {
        if (auto* window = dynamic_cast<WindowWidget*>(&widget)) {
            window->setBackgroundColor(bgra);
        } else if (auto* panel = dynamic_cast<Panel*>(&widget)) {
            panel->setBackgroundColor(bgra);
        } else if (auto* vbox = dynamic_cast<VerticalBox*>(&widget)) {
            vbox->setBackgroundColor(bgra);
        } else if (auto* hbox = dynamic_cast<HorizontalBox*>(&widget)) {
            hbox->setBackgroundColor(bgra);
        } else if (auto* button = dynamic_cast<Button*>(&widget)) {
            button->setNormalColor(bgra);
        }
    } else if (property == AnimatedProperty::Color) {
        if (auto* text = dynamic_cast<TextWidget*>(&widget)) {
            text->setColor(bgra);
        } else if (auto* button = dynamic_cast<Button*>(&widget)) {
            button->setTextColor(bgra);
        }
    } else if (property == AnimatedProperty::BorderColor) {
        if (auto* panel = dynamic_cast<Panel*>(&widget)) {
            panel->setBorderColor(bgra);
        } else if (auto* button = dynamic_cast<Button*>(&widget)) {
            button->setBorderColor(bgra);
        }
    }
}

} // namespace

float evaluateEasing(EasingType easing, float t) {
    const float x = std::clamp(t, 0.0f, 1.0f);
    switch (easing) {
    case EasingType::Linear:
        return x;
    case EasingType::EaseInQuad:
        return x * x;
    case EasingType::EaseOutQuad:
        return 1.0f - (1.0f - x) * (1.0f - x);
    case EasingType::EaseInOutQuad:
        return x < 0.5f ? 2.0f * x * x : 1.0f - ((-2.0f * x + 2.0f) * (-2.0f * x + 2.0f)) * 0.5f;
    case EasingType::EaseOutCubic: {
        const float inv = 1.0f - x;
        return 1.0f - inv * inv * inv;
    }
    case EasingType::EaseInOutCubic:
        return x < 0.5f ? 4.0f * x * x * x : 1.0f - ((-2.0f * x + 2.0f) * (-2.0f * x + 2.0f) * (-2.0f * x + 2.0f)) * 0.5f;
    }
    return x;
}

bool parseEasingType(std::string_view name, EasingType& outEasing) {
    if (name == "linear") {
        outEasing = EasingType::Linear;
        return true;
    }
    if (name == "easeInQuad") {
        outEasing = EasingType::EaseInQuad;
        return true;
    }
    if (name == "easeOutQuad") {
        outEasing = EasingType::EaseOutQuad;
        return true;
    }
    if (name == "easeInOutQuad") {
        outEasing = EasingType::EaseInOutQuad;
        return true;
    }
    if (name == "easeOutCubic") {
        outEasing = EasingType::EaseOutCubic;
        return true;
    }
    if (name == "easeInOutCubic") {
        outEasing = EasingType::EaseInOutCubic;
        return true;
    }
    return false;
}

bool parseAnimatedProperty(std::string_view name, AnimatedProperty& outProperty) {
    if (name == "opacity") {
        outProperty = AnimatedProperty::Opacity;
        return true;
    }
    if (name == "offsetX") {
        outProperty = AnimatedProperty::OffsetX;
        return true;
    }
    if (name == "offsetY") {
        outProperty = AnimatedProperty::OffsetY;
        return true;
    }
    if (name == "width") {
        outProperty = AnimatedProperty::Width;
        return true;
    }
    if (name == "ratio") {
        outProperty = AnimatedProperty::Ratio;
        return true;
    }
    if (name == "backgroundColor") {
        outProperty = AnimatedProperty::BackgroundColor;
        return true;
    }
    if (name == "color") {
        outProperty = AnimatedProperty::Color;
        return true;
    }
    if (name == "borderColor") {
        outProperty = AnimatedProperty::BorderColor;
        return true;
    }
    return false;
}

std::uint32_t lerpBgraColor(std::uint32_t fromBgra, std::uint32_t toBgra, float t) {
    const float clamped = std::clamp(t, 0.0f, 1.0f);
    auto lerpChan = [&](int shift) -> std::uint8_t {
        const float a = static_cast<float>((fromBgra >> shift) & 0xFFu);
        const float b = static_cast<float>((toBgra >> shift) & 0xFFu);
        return static_cast<std::uint8_t>(std::clamp(a + (b - a) * clamped + 0.5f, 0.0f, 255.0f));
    };
    return packBgra(lerpChan(16), lerpChan(8), lerpChan(0), lerpChan(24));
}

void AnimationManager::start(
    std::string widgetId,
    AnimatedProperty property,
    float fromValue,
    float toValue,
    float durationSeconds,
    EasingType easing,
    AnimationOptions options) {
    active_.erase(
        std::remove_if(
            active_.begin(),
            active_.end(),
            [&](const ActiveAnimation& anim) {
                return anim.widgetId == widgetId && anim.property == property;
            }),
        active_.end());

    ActiveAnimation anim;
    anim.widgetId = std::move(widgetId);
    anim.property = property;
    anim.isColor = false;
    anim.fromValue = fromValue;
    anim.toValue = toValue;
    anim.durationSeconds = std::max(0.0f, durationSeconds);
    anim.elapsedSeconds = 0.0f;
    anim.delayRemainingSeconds = std::max(0.0f, options.delaySeconds);
    anim.loop = options.loop;
    anim.pingPong = options.pingPong;
    anim.reversing = false;
    anim.easing = easing;
    active_.push_back(std::move(anim));
}

void AnimationManager::startColor(
    std::string widgetId,
    AnimatedProperty property,
    std::uint32_t fromBgra,
    std::uint32_t toBgra,
    float durationSeconds,
    EasingType easing,
    AnimationOptions options) {
    active_.erase(
        std::remove_if(
            active_.begin(),
            active_.end(),
            [&](const ActiveAnimation& anim) {
                return anim.widgetId == widgetId && anim.property == property;
            }),
        active_.end());

    ActiveAnimation anim;
    anim.widgetId = std::move(widgetId);
    anim.property = property;
    anim.isColor = true;
    anim.fromColor = fromBgra;
    anim.toColor = toBgra;
    anim.durationSeconds = std::max(0.0f, durationSeconds);
    anim.elapsedSeconds = 0.0f;
    anim.delayRemainingSeconds = std::max(0.0f, options.delaySeconds);
    anim.loop = options.loop;
    anim.pingPong = options.pingPong;
    anim.reversing = false;
    anim.easing = easing;
    active_.push_back(std::move(anim));
}

bool AnimationManager::update(float deltaSeconds, const WidgetResolver& resolveWidget) {
    if (active_.empty() || !resolveWidget) {
        return false;
    }

    const float dt = std::max(0.0f, deltaSeconds);
    bool anyUpdated = false;

    for (std::size_t i = 0; i < active_.size();) {
        ActiveAnimation& anim = active_[i];
        Widget* widget = resolveWidget(anim.widgetId);
        if (!widget) {
            active_.erase(active_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }

        if (anim.delayRemainingSeconds > 0.0f) {
            anim.delayRemainingSeconds -= dt;
            if (anim.delayRemainingSeconds > 0.0f) {
                ++i;
                continue;
            }
            anim.elapsedSeconds += -anim.delayRemainingSeconds;
            anim.delayRemainingSeconds = 0.0f;
        } else {
            anim.elapsedSeconds += dt;
        }

        anyUpdated = true;

        if (anim.durationSeconds <= 0.0f) {
            if (anim.isColor) {
                applyColorValue(*widget, anim.property, anim.toColor);
            } else {
                applyScalarValue(*widget, anim.property, anim.toValue);
            }
            active_.erase(active_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }

        const float rawProgress = std::clamp(anim.elapsedSeconds / anim.durationSeconds, 0.0f, 1.0f);
        const float directedProgress = anim.reversing ? (1.0f - rawProgress) : rawProgress;
        const float eased = evaluateEasing(anim.easing, directedProgress);

        if (anim.isColor) {
            applyColorValue(*widget, anim.property, lerpBgraColor(anim.fromColor, anim.toColor, eased));
        } else {
            const float currentValue = anim.fromValue + (anim.toValue - anim.fromValue) * eased;
            applyScalarValue(*widget, anim.property, currentValue);
        }

        if (rawProgress >= 1.0f) {
            if (anim.pingPong) {
                anim.reversing = !anim.reversing;
                anim.elapsedSeconds = 0.0f;
                ++i;
            } else if (anim.loop) {
                anim.elapsedSeconds = 0.0f;
                ++i;
            } else {
                active_.erase(active_.begin() + static_cast<std::ptrdiff_t>(i));
            }
        } else {
            ++i;
        }
    }

    return anyUpdated;
}

void AnimationManager::clear() {
    active_.clear();
}

bool AnimationManager::hasActiveAnimations() const {
    return !active_.empty();
}

std::size_t AnimationManager::getActiveCount() const {
    return active_.size();
}

std::uint64_t TimerManager::schedule(float intervalSeconds, bool repeating, TimerCallback callback) {
    const std::uint64_t id = nextId_++;
    ActiveTimer timer;
    timer.id = id;
    timer.intervalSeconds = std::max(0.0f, intervalSeconds);
    timer.remainingSeconds = timer.intervalSeconds;
    timer.repeating = repeating;
    timer.callback = std::move(callback);
    timers_.push_back(std::move(timer));
    return id;
}

bool TimerManager::cancel(std::uint64_t timerId) {
    for (ActiveTimer& timer : timers_) {
        if (timer.id == timerId && !timer.cancelled) {
            timer.cancelled = true;
            return true;
        }
    }
    return false;
}

bool TimerManager::update(float deltaSeconds) {
    if (timers_.empty()) {
        return false;
    }

    const float dt = std::max(0.0f, deltaSeconds);
    std::vector<TimerCallback> dueCallbacks;

    for (std::size_t i = 0; i < timers_.size();) {
        ActiveTimer& timer = timers_[i];
        if (timer.cancelled) {
            timers_.erase(timers_.begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }

        timer.remainingSeconds -= dt;
        if (timer.remainingSeconds <= 0.0f) {
            if (timer.callback) {
                dueCallbacks.push_back(timer.callback);
            }
            if (timer.repeating && !timer.cancelled) {
                timer.remainingSeconds = timer.intervalSeconds;
                ++i;
            } else {
                timers_.erase(timers_.begin() + static_cast<std::ptrdiff_t>(i));
            }
        } else {
            ++i;
        }
    }

    // Invoke callbacks outside vector iteration so callbacks can safely schedule/cancel timers.
    for (const TimerCallback& cb : dueCallbacks) {
        cb();
    }

    return !dueCallbacks.empty();
}

void TimerManager::clear() {
    timers_.clear();
}

bool TimerManager::hasActiveTimers() const {
    return !timers_.empty();
}

} // namespace Brute
