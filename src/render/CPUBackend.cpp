#include <Brute/render/CPUBackend.hpp>
#include <Brute/platform/PlatformWindow.hpp>
#include <Brute/render/SimdRasterizer.hpp>

namespace Brute {

CPUBackend::CPUBackend(int width, int height) : backBuffer_(width, height) {}

void CPUBackend::resize(int width, int height) {
    backBuffer_.resize(width, height);
    clearClipRect();
}

int CPUBackend::getWidth() const {
    return backBuffer_.width;
}

int CPUBackend::getHeight() const {
    return backBuffer_.height;
}

void CPUBackend::pushClipRect(const Rect& clipRect) {
    const Rect viewport{0, 0, backBuffer_.width, backBuffer_.height};
    Rect effective = intersectRect(clipRect, viewport);
    if (!clipStack_.empty()) {
        effective = intersectRect(effective, clipStack_.back());
    }
    clipStack_.push_back(effective);
}

void CPUBackend::popClipRect() {
    if (!clipStack_.empty()) {
        clipStack_.pop_back();
    }
}

void CPUBackend::setClipRect(const Rect& clipRect) {
    clipStack_.clear();
    pushClipRect(clipRect);
}

void CPUBackend::clearClipRect() {
    clipStack_.clear();
}

bool CPUBackend::hasClipRect() const {
    return !clipStack_.empty();
}

Rect CPUBackend::getClipRect() const {
    return clipStack_.empty() ? Rect{} : clipStack_.back();
}

void CPUBackend::clear(std::uint32_t bgraColor) {
    if (!clipStack_.empty()) {
        Brute::fillRectSimd(backBuffer_, clipStack_.back(), bgraColor, &clipStack_.back());
        return;
    }
    backBuffer_.fillSolid(bgraColor);
}

void CPUBackend::fillRect(const Rect& rect, std::uint32_t srcBgra) {
    const Rect* activeClip = clipStack_.empty() ? nullptr : &clipStack_.back();
    Brute::fillRectSimd(backBuffer_, rect, srcBgra, activeClip);
}

void CPUBackend::fillRoundedRect(
    const Rect& rect,
    float radius,
    std::uint32_t fillBgra,
    float borderWidth,
    std::uint32_t borderBgra) {
    const Rect* activeClip = clipStack_.empty() ? nullptr : &clipStack_.back();
    Brute::fillRoundedRectSimd(backBuffer_, rect, radius, fillBgra, borderWidth, borderBgra, activeClip);
}

void CPUBackend::fillLinearGradient(
    const Rect& rect,
    float radius,
    float angleDegrees,
    std::uint32_t startBgra,
    std::uint32_t endBgra,
    float borderWidth,
    std::uint32_t borderBgra) {
    const Rect* activeClip = clipStack_.empty() ? nullptr : &clipStack_.back();
    Brute::fillLinearGradientSimd(
        backBuffer_, rect, radius, angleDegrees, startBgra, endBgra, borderWidth, borderBgra, activeClip);
}

void CPUBackend::blitGlyph(int destX, int destY, const GlyphBitmap& glyph, std::uint32_t srcBgra) {
    const Rect* activeClip = clipStack_.empty() ? nullptr : &clipStack_.back();
    Brute::blitGlyphSimd(backBuffer_, destX, destY, glyph, srcBgra, activeClip);
}

void CPUBackend::blend(const Rect& dstRect, const PixelBuffer& src, int srcX, int srcY) {
    const Rect* activeClip = clipStack_.empty() ? nullptr : &clipStack_.back();
    Brute::blendBufferSimd(backBuffer_, dstRect, src, srcX, srcY, activeClip);
}

void CPUBackend::present(IPlatformWindow& window) {
    window.presentBuffer(backBuffer_);
}

const PixelBuffer& CPUBackend::getBackBuffer() const {
    return backBuffer_;
}

} // namespace Brute
