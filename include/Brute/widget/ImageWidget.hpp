#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <string>
#include <string_view>

namespace Brute {

class ImageCache;

enum class ImageFit {
    Contain,
    Cover,
    Stretch,
};

inline bool parseImageFit(std::string_view name, ImageFit& outFit) {
    if (name == "contain") {
        outFit = ImageFit::Contain;
        return true;
    }
    if (name == "cover") {
        outFit = ImageFit::Cover;
        return true;
    }
    if (name == "stretch") {
        outFit = ImageFit::Stretch;
        return true;
    }
    return false;
}

// Displays a cached PNG/raster image (stb_image) or runtime-rasterized SVG (nanosvg).
class BRUTE_API ImageWidget final : public Widget {
public:
    explicit ImageWidget(ImageCache* imageCache = nullptr, std::string sourcePath = "");

    void setImageCache(ImageCache* imageCache);

    void setSource(std::string sourcePath);
    const std::string& getSource() const;

    void setFit(ImageFit fit);
    ImageFit getFit() const;

    void setPreferredSize(int width, int height);
    int getPreferredWidth() const;
    int getPreferredHeight() const;

    void measure(GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    ImageCache* imageCache_ = nullptr; // Non-owning; outlives the widget tree.
    std::string sourcePath_;
    ImageFit fit_ = ImageFit::Contain;
    int preferredWidth_ = 0;
    int preferredHeight_ = 0;
};

} // namespace Brute
