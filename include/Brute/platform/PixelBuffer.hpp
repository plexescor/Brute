#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace Brute {

// Packs 8-bit channels into a BGRA8888 pixel value for little-endian memory:
// byte 0 = B, byte 1 = G, byte 2 = R, byte 3 = A.
constexpr std::uint32_t packBgra(std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a = 255) {
    return (static_cast<std::uint32_t>(a) << 24) |
           (static_cast<std::uint32_t>(r) << 16) |
           (static_cast<std::uint32_t>(g) << 8) |
           static_cast<std::uint32_t>(b);
}

// CPU-side tightly packed BGRA8888 pixel buffer with top-left origin.
struct PixelBuffer {
    int width = 0;
    int height = 0;
    std::vector<std::uint32_t> pixels;

    PixelBuffer() = default;

    PixelBuffer(int initialWidth, int initialHeight) {
        resize(initialWidth, initialHeight);
    }

    void resize(int newWidth, int newHeight) {
        width = std::max(0, newWidth);
        height = std::max(0, newHeight);
        pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height));
    }

    void fillSolid(std::uint32_t bgraColor) {
        std::fill(pixels.begin(), pixels.end(), bgraColor);
    }

    std::size_t strideBytes() const {
        return static_cast<std::size_t>(width) * sizeof(std::uint32_t);
    }

    const std::uint8_t* rawBytes() const {
        return reinterpret_cast<const std::uint8_t*>(pixels.data());
    }

    std::uint8_t* rawBytes() {
        return reinterpret_cast<std::uint8_t*>(pixels.data());
    }

    bool isEmpty() const {
        return width <= 0 || height <= 0 || pixels.empty();
    }
};

} // namespace Brute
