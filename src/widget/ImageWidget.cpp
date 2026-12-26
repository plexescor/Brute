#include <Brute/widget/ImageWidget.hpp>
#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/ImageCache.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

ImageWidget::ImageWidget(ImageCache* imageCache, std::string sourcePath)
    : imageCache_(imageCache), sourcePath_(std::move(sourcePath)) {}

void ImageWidget::setImageCache(ImageCache* imageCache) {
    imageCache_ = imageCache;
    markLayoutDirty();
    markPaintDirty();
}

void ImageWidget::setSource(std::string sourcePath) {
    if (sourcePath_ == sourcePath) {
        return;
    }
    sourcePath_ = std::move(sourcePath);
    if (preferredWidth_ <= 0 || preferredHeight_ <= 0) {
        markLayoutDirty();
    }
    markPaintDirty();
}

const std::string& ImageWidget::getSource() const {
    return sourcePath_;
}

void ImageWidget::setFit(ImageFit fit) {
    if (fit_ == fit) {
        return;
    }
    fit_ = fit;
    markPaintDirty();
}

ImageFit ImageWidget::getFit() const {
    return fit_;
}

void ImageWidget::setPreferredSize(int width, int height) {
    const int clampedW = std::max(0, width);
    const int clampedH = std::max(0, height);
    if (preferredWidth_ == clampedW && preferredHeight_ == clampedH) {
        return;
    }
    preferredWidth_ = clampedW;
    preferredHeight_ = clampedH;
    markLayoutDirty();
}

int ImageWidget::getPreferredWidth() const {
    return preferredWidth_;
}

int ImageWidget::getPreferredHeight() const {
    return preferredHeight_;
}

void ImageWidget::measure(GlyphCache&) {
    int width = preferredWidth_;
    int height = preferredHeight_;

    if ((width <= 0 || height <= 0) && imageCache_ && !sourcePath_.empty()) {
        int naturalW = 0;
        int naturalH = 0;
        if (imageCache_->getNaturalSize(sourcePath_, naturalW, naturalH)) {
            if (width <= 0) {
                width = naturalW;
            }
            if (height <= 0) {
                height = naturalH;
            }
        }
    }

    setMeasuredSize(width, height);
}

void ImageWidget::paintSelf(IRenderBackend& renderer, GlyphCache&) const {
    if (!imageCache_ || sourcePath_.empty()) {
        return;
    }

    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    int naturalW = 0;
    int naturalH = 0;
    if (!imageCache_->getNaturalSize(sourcePath_, naturalW, naturalH) || naturalW <= 0 || naturalH <= 0) {
        return;
    }

    int drawW = visual.width;
    int drawH = visual.height;
    int drawX = visual.x;
    int drawY = visual.y;
    bool needsClip = false;

    if (fit_ == ImageFit::Contain) {
        const float scaleX = static_cast<float>(visual.width) / static_cast<float>(naturalW);
        const float scaleY = static_cast<float>(visual.height) / static_cast<float>(naturalH);
        const float scale = std::min(scaleX, scaleY);
        drawW = std::max(1, static_cast<int>(std::lround(static_cast<float>(naturalW) * scale)));
        drawH = std::max(1, static_cast<int>(std::lround(static_cast<float>(naturalH) * scale)));
        drawX = visual.x + (visual.width - drawW) / 2;
        drawY = visual.y + (visual.height - drawH) / 2;
    } else if (fit_ == ImageFit::Cover) {
        const float scaleX = static_cast<float>(visual.width) / static_cast<float>(naturalW);
        const float scaleY = static_cast<float>(visual.height) / static_cast<float>(naturalH);
        const float scale = std::max(scaleX, scaleY);
        drawW = std::max(1, static_cast<int>(std::lround(static_cast<float>(naturalW) * scale)));
        drawH = std::max(1, static_cast<int>(std::lround(static_cast<float>(naturalH) * scale)));
        drawX = visual.x + (visual.width - drawW) / 2;
        drawY = visual.y + (visual.height - drawH) / 2;
        needsClip = true;
    }

    const PixelBuffer* image = imageCache_->getImage(sourcePath_, drawW, drawH);
    if (!image || image->isEmpty()) {
        return;
    }

    if (needsClip) {
        renderer.pushClipRect(visual);
    }

    if (opacity_ >= 0.999f) {
        renderer.blend({drawX, drawY, image->width, image->height}, *image);
    } else {
        PixelBuffer faded(image->width, image->height);
        for (std::size_t i = 0; i < image->pixels.size(); ++i) {
            faded.pixels[i] = applyOpacity(image->pixels[i], opacity_);
        }
        renderer.blend({drawX, drawY, faded.width, faded.height}, faded);
    }

    if (needsClip) {
        renderer.popClipRect();
    }
}

} // namespace Brute
