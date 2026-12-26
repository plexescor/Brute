#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/render/IRenderBackend.hpp>

#include <cstdint>
#include <vector>

namespace Brute {

// CPU-only IRenderBackend backed by a BGRA8888 PixelBuffer and the software rasterizer.
class BRUTE_API CPUBackend final : public IRenderBackend {
public:
    CPUBackend() = default;
    CPUBackend(int width, int height);

    void resize(int width, int height) override;
    int getWidth() const override;
    int getHeight() const override;

    void pushClipRect(const Rect& clipRect) override;
    void popClipRect() override;
    void setClipRect(const Rect& clipRect) override;
    void clearClipRect() override;
    bool hasClipRect() const override;
    Rect getClipRect() const override;

    void clear(std::uint32_t bgraColor) override;
    void fillRect(const Rect& rect, std::uint32_t srcBgra) override;
    void fillRoundedRect(
        const Rect& rect,
        float radius,
        std::uint32_t fillBgra,
        float borderWidth = 0.0f,
        std::uint32_t borderBgra = 0) override;
    void fillLinearGradient(
        const Rect& rect,
        float radius,
        float angleDegrees,
        std::uint32_t startBgra,
        std::uint32_t endBgra,
        float borderWidth = 0.0f,
        std::uint32_t borderBgra = 0) override;
    void blitGlyph(int destX, int destY, const GlyphBitmap& glyph, std::uint32_t srcBgra) override;
    void blend(const Rect& dstRect, const PixelBuffer& src, int srcX = 0, int srcY = 0) override;
    void present(IPlatformWindow& window) override;

    const PixelBuffer& getBackBuffer() const;

private:
    PixelBuffer backBuffer_;
    std::vector<Rect> clipStack_;
};

} // namespace Brute
