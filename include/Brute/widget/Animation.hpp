#pragma once

#include <Brute/Export.hpp>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace Brute {

class Widget;

enum class EasingType {
    Linear,
    EaseInQuad,
    EaseOutQuad,
    EaseInOutQuad,
    EaseOutCubic,
    EaseInOutCubic,
};

enum class AnimatedProperty {
    Opacity,
    OffsetX,
    OffsetY,
    Width,
    Ratio,
    BackgroundColor,
    Color,
    BorderColor,
};

// Evaluates an easing curve for normalized progress t in [0, 1].
BRUTE_API float evaluateEasing(EasingType easing, float t);

// Parses a camelCase easing name (e.g. "easeOutCubic"). Returns false on unknown names.
BRUTE_API bool parseEasingType(std::string_view name, EasingType& outEasing);

// Parses a camelCase animated property name.
BRUTE_API bool parseAnimatedProperty(std::string_view name, AnimatedProperty& outProperty);

// Linearly interpolates two straight-alpha BGRA8888 colors.
BRUTE_API std::uint32_t lerpBgraColor(std::uint32_t fromBgra, std::uint32_t toBgra, float t);

struct AnimationOptions {
    float delaySeconds = 0.0f;
    bool loop = false;
    bool pingPong = false;
};

// Manages active time-based property animations targeting widgets by ID.
// Stores NO raw Widget* pointers; resolves IDs through a caller-supplied resolver
// on each update tick so teardown/hot-reload can never dangle.
class BRUTE_API AnimationManager {
public:
    using WidgetResolver = std::function<Widget*(const std::string&)>;

    void start(
        std::string widgetId,
        AnimatedProperty property,
        float fromValue,
        float toValue,
        float durationSeconds,
        EasingType easing = EasingType::EaseOutCubic,
        AnimationOptions options = {});

    void startColor(
        std::string widgetId,
        AnimatedProperty property,
        std::uint32_t fromBgra,
        std::uint32_t toBgra,
        float durationSeconds,
        EasingType easing = EasingType::EaseOutCubic,
        AnimationOptions options = {});

    // Advances all active animations by deltaSeconds, applying interpolated values.
    // Returns true if any animation updated this frame.
    bool update(float deltaSeconds, const WidgetResolver& resolveWidget);

    void clear();
    bool hasActiveAnimations() const;
    std::size_t getActiveCount() const;

private:
    struct ActiveAnimation {
        std::string widgetId;
        AnimatedProperty property = AnimatedProperty::Opacity;
        bool isColor = false;
        float fromValue = 0.0f;
        float toValue = 0.0f;
        std::uint32_t fromColor = 0;
        std::uint32_t toColor = 0;
        float durationSeconds = 0.0f;
        float elapsedSeconds = 0.0f;
        float delayRemainingSeconds = 0.0f;
        bool loop = false;
        bool pingPong = false;
        bool reversing = false;
        EasingType easing = EasingType::EaseOutCubic;
    };

    std::vector<ActiveAnimation> active_;
};

// Single-threaded timer scheduler for setTimeout / setInterval semantics.
class BRUTE_API TimerManager {
public:
    using TimerCallback = std::function<void()>;

    std::uint64_t schedule(float intervalSeconds, bool repeating, TimerCallback callback);
    bool cancel(std::uint64_t timerId);

    // Advances timers by deltaSeconds and fires due callbacks.
    // Returns true if any timer callback fired.
    bool update(float deltaSeconds);

    void clear();
    bool hasActiveTimers() const;

private:
    struct ActiveTimer {
        std::uint64_t id = 0;
        float intervalSeconds = 0.0f;
        float remainingSeconds = 0.0f;
        bool repeating = false;
        bool cancelled = false;
        TimerCallback callback;
    };

    std::uint64_t nextId_ = 1;
    std::vector<ActiveTimer> timers_;
};

} // namespace Brute
