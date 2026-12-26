#pragma once

#include <algorithm>
#include <cstdint>

namespace Brute {

// Axis-aligned integer rectangle with top-left origin.
struct Rect {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    constexpr bool isEmpty() const {
        return width <= 0 || height <= 0;
    }

    constexpr bool operator==(const Rect& other) const {
        return x == other.x && y == other.y && width == other.width && height == other.height;
    }

    constexpr bool operator!=(const Rect& other) const {
        return !(*this == other);
    }

    constexpr bool intersects(const Rect& other) const {
        if (isEmpty() || other.isEmpty()) {
            return false;
        }
        const std::int64_t aRight = static_cast<std::int64_t>(x) + static_cast<std::int64_t>(width);
        const std::int64_t aBottom = static_cast<std::int64_t>(y) + static_cast<std::int64_t>(height);
        const std::int64_t bRight = static_cast<std::int64_t>(other.x) + static_cast<std::int64_t>(other.width);
        const std::int64_t bBottom = static_cast<std::int64_t>(other.y) + static_cast<std::int64_t>(other.height);
        return x < bRight && aRight > other.x && y < bBottom && aBottom > other.y;
    }
};

constexpr Rect intersectRect(const Rect& a, const Rect& b) {
    if (a.isEmpty() || b.isEmpty()) {
        return {};
    }
    const std::int64_t left = std::max<std::int64_t>(a.x, b.x);
    const std::int64_t top = std::max<std::int64_t>(a.y, b.y);
    const std::int64_t right = std::min<std::int64_t>(
        static_cast<std::int64_t>(a.x) + static_cast<std::int64_t>(a.width),
        static_cast<std::int64_t>(b.x) + static_cast<std::int64_t>(b.width));
    const std::int64_t bottom = std::min<std::int64_t>(
        static_cast<std::int64_t>(a.y) + static_cast<std::int64_t>(a.height),
        static_cast<std::int64_t>(b.y) + static_cast<std::int64_t>(b.height));
    if (left >= right || top >= bottom) {
        return {};
    }
    return {
        static_cast<int>(left),
        static_cast<int>(top),
        static_cast<int>(right - left),
        static_cast<int>(bottom - top),
    };
}

constexpr Rect unionRect(const Rect& a, const Rect& b) {
    if (a.isEmpty()) {
        return b;
    }
    if (b.isEmpty()) {
        return a;
    }
    const std::int64_t left = std::min<std::int64_t>(a.x, b.x);
    const std::int64_t top = std::min<std::int64_t>(a.y, b.y);
    const std::int64_t right = std::max<std::int64_t>(
        static_cast<std::int64_t>(a.x) + static_cast<std::int64_t>(a.width),
        static_cast<std::int64_t>(b.x) + static_cast<std::int64_t>(b.width));
    const std::int64_t bottom = std::max<std::int64_t>(
        static_cast<std::int64_t>(a.y) + static_cast<std::int64_t>(a.height),
        static_cast<std::int64_t>(b.y) + static_cast<std::int64_t>(b.height));
    return {
        static_cast<int>(left),
        static_cast<int>(top),
        static_cast<int>(right - left),
        static_cast<int>(bottom - top),
    };
}

} // namespace Brute
