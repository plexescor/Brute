#include <Brute/render/ImageCache.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <vector>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"

#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace Brute {

namespace {

bool isSvgPath(const std::string& path) {
    if (path.size() < 4) {
        return false;
    }
    const std::string ext = path.substr(path.size() - 4);
    auto lower = [](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    };
    return lower(ext[0]) == '.' && lower(ext[1]) == 's' && lower(ext[2]) == 'v' && lower(ext[3]) == 'g';
}

PixelBuffer convertRgbaToBgra(const std::uint8_t* rgba, int width, int height) {
    PixelBuffer buffer(width, height);
    const std::size_t count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    for (std::size_t i = 0; i < count; ++i) {
        const std::uint8_t r = rgba[i * 4 + 0];
        const std::uint8_t g = rgba[i * 4 + 1];
        const std::uint8_t b = rgba[i * 4 + 2];
        const std::uint8_t a = rgba[i * 4 + 3];
        buffer.pixels[i] = packBgra(r, g, b, a);
    }
    return buffer;
}

std::uint32_t sampleBilinear(const PixelBuffer& src, float u, float v) {
    const float fx = std::clamp(u * static_cast<float>(src.width - 1), 0.0f, static_cast<float>(src.width - 1));
    const float fy = std::clamp(v * static_cast<float>(src.height - 1), 0.0f, static_cast<float>(src.height - 1));

    const int x0 = static_cast<int>(fx);
    const int y0 = static_cast<int>(fy);
    const int x1 = std::min(x0 + 1, src.width - 1);
    const int y1 = std::min(y0 + 1, src.height - 1);

    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);

    const std::uint32_t p00 = src.pixels[static_cast<std::size_t>(y0) * static_cast<std::size_t>(src.width) + x0];
    const std::uint32_t p10 = src.pixels[static_cast<std::size_t>(y0) * static_cast<std::size_t>(src.width) + x1];
    const std::uint32_t p01 = src.pixels[static_cast<std::size_t>(y1) * static_cast<std::size_t>(src.width) + x0];
    const std::uint32_t p11 = src.pixels[static_cast<std::size_t>(y1) * static_cast<std::size_t>(src.width) + x1];

    auto lerpChannel = [&](int shift) -> std::uint8_t {
        const float c00 = static_cast<float>((p00 >> shift) & 0xFFu);
        const float c10 = static_cast<float>((p10 >> shift) & 0xFFu);
        const float c01 = static_cast<float>((p01 >> shift) & 0xFFu);
        const float c11 = static_cast<float>((p11 >> shift) & 0xFFu);
        const float top = c00 + (c10 - c00) * tx;
        const float bot = c01 + (c11 - c01) * tx;
        const float val = top + (bot - top) * ty;
        return static_cast<std::uint8_t>(std::clamp(val + 0.5f, 0.0f, 255.0f));
    };

    const std::uint8_t b = lerpChannel(0);
    const std::uint8_t g = lerpChannel(8);
    const std::uint8_t r = lerpChannel(16);
    const std::uint8_t a = lerpChannel(24);
    return packBgra(r, g, b, a);
}

PixelBuffer resizeBilinear(const PixelBuffer& src, int dstWidth, int dstHeight) {
    PixelBuffer dst(dstWidth, dstHeight);
    if (src.isEmpty() || dst.isEmpty()) {
        return dst;
    }

    for (int y = 0; y < dstHeight; ++y) {
        const float v = dstHeight > 1 ? static_cast<float>(y) / static_cast<float>(dstHeight - 1) : 0.0f;
        for (int x = 0; x < dstWidth; ++x) {
            const float u = dstWidth > 1 ? static_cast<float>(x) / static_cast<float>(dstWidth - 1) : 0.0f;
            dst.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(dstWidth) + x] =
                sampleBilinear(src, u, v);
        }
    }
    return dst;
}

} // namespace

const PixelBuffer* ImageCache::loadRasterSource(const std::string& filePath) {
    const auto cached = sourceCache_.find(filePath);
    if (cached != sourceCache_.end()) {
        return &cached->second;
    }
    if (failedPaths_.find(filePath) != failedPaths_.end()) {
        return nullptr;
    }

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* rgba = stbi_load(filePath.c_str(), &width, &height, &channels, 4);
    if (!rgba || width <= 0 || height <= 0) {
        std::cerr << "[Brute Image Error] Failed to load image '" << filePath << "'." << std::endl;
        failedPaths_.emplace(filePath, true);
        if (rgba) {
            stbi_image_free(rgba);
        }
        return nullptr;
    }

    PixelBuffer bgra = convertRgbaToBgra(rgba, width, height);
    stbi_image_free(rgba);

    auto [inserted, wasInserted] = sourceCache_.emplace(filePath, std::move(bgra));
    (void)wasInserted;
    return &inserted->second;
}

const PixelBuffer* ImageCache::loadSvg(const std::string& filePath, int targetWidth, int targetHeight) {
    const CacheKey key{filePath, targetWidth, targetHeight};
    const auto cached = scaledCache_.find(key);
    if (cached != scaledCache_.end()) {
        return &cached->second;
    }
    if (failedPaths_.find(filePath) != failedPaths_.end()) {
        return nullptr;
    }

    NSVGimage* svg = nsvgParseFromFile(filePath.c_str(), "px", 96.0f);
    if (!svg || svg->width <= 0.0f || svg->height <= 0.0f) {
        std::cerr << "[Brute Image Error] Failed to parse SVG '" << filePath << "'." << std::endl;
        failedPaths_.emplace(filePath, true);
        if (svg) {
            nsvgDelete(svg);
        }
        return nullptr;
    }

    const int outW = targetWidth > 0 ? targetWidth : std::max(1, static_cast<int>(std::lround(svg->width)));
    const int outH = targetHeight > 0 ? targetHeight : std::max(1, static_cast<int>(std::lround(svg->height)));

    const float scaleX = static_cast<float>(outW) / svg->width;
    const float scaleY = static_cast<float>(outH) / svg->height;
    const float scale = std::min(scaleX, scaleY);
    const float offsetX = (static_cast<float>(outW) - svg->width * scale) * 0.5f;
    const float offsetY = (static_cast<float>(outH) - svg->height * scale) * 0.5f;

    NSVGrasterizer* rasterizer = nsvgCreateRasterizer();
    if (!rasterizer) {
        std::cerr << "[Brute Image Error] Failed to create SVG rasterizer for '" << filePath << "'." << std::endl;
        nsvgDelete(svg);
        return nullptr;
    }

    std::vector<std::uint8_t> rgba(static_cast<std::size_t>(outW) * static_cast<std::size_t>(outH) * 4u, 0);
    nsvgRasterize(rasterizer, svg, offsetX, offsetY, scale, rgba.data(), outW, outH, outW * 4);
    nsvgDeleteRasterizer(rasterizer);
    nsvgDelete(svg);

    PixelBuffer bgra = convertRgbaToBgra(rgba.data(), outW, outH);
    auto [inserted, wasInserted] = scaledCache_.emplace(key, std::move(bgra));
    (void)wasInserted;
    return &inserted->second;
}

const PixelBuffer* ImageCache::getImage(const std::string& filePath, int targetWidth, int targetHeight) {
    if (filePath.empty()) {
        return nullptr;
    }

    if (isSvgPath(filePath)) {
        return loadSvg(filePath, targetWidth, targetHeight);
    }

    const PixelBuffer* source = loadRasterSource(filePath);
    if (!source) {
        return nullptr;
    }

    if (targetWidth <= 0 || targetHeight <= 0 ||
        (source->width == targetWidth && source->height == targetHeight)) {
        return source;
    }

    const CacheKey key{filePath, targetWidth, targetHeight};
    const auto cached = scaledCache_.find(key);
    if (cached != scaledCache_.end()) {
        return &cached->second;
    }

    PixelBuffer resized = resizeBilinear(*source, targetWidth, targetHeight);
    auto [inserted, wasInserted] = scaledCache_.emplace(key, std::move(resized));
    (void)wasInserted;
    return &inserted->second;
}

bool ImageCache::getNaturalSize(const std::string& filePath, int& outWidth, int& outHeight) {
    outWidth = 0;
    outHeight = 0;
    if (filePath.empty()) {
        return false;
    }

    if (isSvgPath(filePath)) {
        const PixelBuffer* svg = getImage(filePath, 0, 0);
        if (!svg) {
            return false;
        }
        outWidth = svg->width;
        outHeight = svg->height;
        return true;
    }

    const PixelBuffer* source = loadRasterSource(filePath);
    if (!source) {
        return false;
    }
    outWidth = source->width;
    outHeight = source->height;
    return true;
}

void ImageCache::clear() {
    sourceCache_.clear();
    scaledCache_.clear();
    failedPaths_.clear();
}

std::size_t ImageCache::getCachedCount() const {
    return sourceCache_.size() + scaledCache_.size();
}

} // namespace Brute
