#pragma once

#include <Brute/Export.hpp>

#include <Brute/render/Types.hpp>

#include <cstdint>

namespace Brute {

struct GlyphBitmap;
struct PixelBuffer;
class IPlatformWindow;

// Abstract rendering backend so future GPU backends can replace CPUBackend
// without modifying widget, layout, or text rendering code.
class BRUTE_API IRenderBackend {
public:
    virtual ~IRenderBackend() = default;

    virtual void resize(int width, int height) = 0;
    virtual int getWidth() const = 0;
    virtual int getHeight() const = 0;

    // Scissor/clip region stack restricting subsequent draw calls (fillRect, blitGlyph, blend).
    // pushClipRect intersects with the current top of stack and viewport bounds.
    virtual void pushClipRect(const Rect& clipRect) = 0;
    virtual void popClipRect() = 0;
    virtual void setClipRect(const Rect& clipRect) = 0;
    virtual void clearClipRect() = 0;
    virtual bool hasClipRect() const = 0;
    virtual Rect getClipRect() const = 0;

    virtual void clear(std::uint32_t bgraColor) = 0;
    virtual void fillRect(const Rect& rect, std::uint32_t srcBgra) = 0;
    virtual void fillRoundedRect(
        const Rect& rect,
        float radius,
        std::uint32_t fillBgra,
        float borderWidth = 0.0f,
        std::uint32_t borderBgra = 0) = 0;
    virtual void fillLinearGradient(
        const Rect& rect,
        float radius,
        float angleDegrees,
        std::uint32_t startBgra,
        std::uint32_t endBgra,
        float borderWidth = 0.0f,
        std::uint32_t borderBgra = 0) = 0;
    virtual void blitGlyph(int destX, int destY, const GlyphBitmap& glyph, std::uint32_t srcBgra) = 0;
    virtual void blend(const Rect& dstRect, const PixelBuffer& src, int srcX = 0, int srcY = 0) = 0;
    virtual void present(IPlatformWindow& window) = 0;
};

} // namespace Brute
