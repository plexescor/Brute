#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>

#include <cstddef>
#include <string>
#include <unordered_map>

namespace Brute {

// Loads and caches PNG/raster images (via stb_image) and runtime-rasterized SVG
// images (via nanosvg) as BGRA8888 PixelBuffers.
// Images are decoded/rasterized once per (path, targetWidth, targetHeight) and reused.
class BRUTE_API ImageCache {
public:
    ImageCache() = default;

    // Loads an image for display at (targetWidth, targetHeight).
    // For SVG files, targetWidth/targetHeight control runtime rasterization resolution.
    // Pass 0 for both to use the image's natural dimensions.
    // Returns nullptr if loading fails (logs error once per missing/invalid path).
    const PixelBuffer* getImage(const std::string& filePath, int targetWidth = 0, int targetHeight = 0);

    // Returns the natural (unscaled) dimensions of an image file without failing loudly on cache hits.
    bool getNaturalSize(const std::string& filePath, int& outWidth, int& outHeight);

    void clear();
    std::size_t getCachedCount() const;

private:
    struct CacheKey {
        std::string path;
        int width = 0;
        int height = 0;

        bool operator==(const CacheKey& other) const {
            return path == other.path && width == other.width && height == other.height;
        }
    };

    struct CacheKeyHash {
        std::size_t operator()(const CacheKey& key) const {
            std::size_t h = std::hash<std::string>{}(key.path);
            h ^= std::hash<int>{}(key.width) + 0x9e3779b9u + (h << 6) + (h >> 2);
            h ^= std::hash<int>{}(key.height) + 0x9e3779b9u + (h << 6) + (h >> 2);
            return h;
        }
    };

    const PixelBuffer* loadRasterSource(const std::string& filePath);
    const PixelBuffer* loadSvg(const std::string& filePath, int targetWidth, int targetHeight);

    std::unordered_map<std::string, PixelBuffer> sourceCache_;
    std::unordered_map<CacheKey, PixelBuffer, CacheKeyHash> scaledCache_;
    std::unordered_map<std::string, bool> failedPaths_;
};

} // namespace Brute
