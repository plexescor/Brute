#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/SimdRasterizer.hpp>
#include <Brute/render/SoftwareRasterizer.hpp>
#include <Brute/render/Types.hpp>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace {

std::uint64_t checksum(const Brute::PixelBuffer& buf) {
    std::uint64_t sum = 0;
    for (std::size_t i = 0; i < buf.pixels.size(); ++i) {
        sum = sum * 1315423911ULL + buf.pixels[i];
    }
    return sum;
}

bool buffersMatch(const Brute::PixelBuffer& a, const Brute::PixelBuffer& b, const char* label) {
    if (a.width != b.width || a.height != b.height || a.pixels.size() != b.pixels.size()) {
        std::cerr << "[FAIL] " << label << ": size mismatch\n";
        return false;
    }
    for (std::size_t i = 0; i < a.pixels.size(); ++i) {
        if (a.pixels[i] != b.pixels[i]) {
            std::cerr << "[FAIL] " << label << ": pixel mismatch at index " << i
                      << " scalar=0x" << std::hex << a.pixels[i]
                      << " simd=0x" << b.pixels[i] << std::dec << "\n";
            return false;
        }
    }
    return true;
}

Brute::PixelBuffer makeTestSource(int width, int height) {
    Brute::PixelBuffer src(width, height);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const std::uint8_t r = static_cast<std::uint8_t>((x * 7 + y * 3) & 0xFF);
            const std::uint8_t g = static_cast<std::uint8_t>((x * 5 + y * 11) & 0xFF);
            const std::uint8_t b = static_cast<std::uint8_t>((x * 13 + y * 2) & 0xFF);
            const std::uint8_t a = static_cast<std::uint8_t>((x + y * 3) & 0xFF);
            src.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) +
                       static_cast<std::size_t>(x)] = Brute::packBgra(r, g, b, a);
        }
    }
    return src;
}

template <typename Fn>
double measureMs(Fn&& fn, int iterations) {
    // Warm-up.
    fn();
    const auto start = std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i) {
        fn();
    }
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

void printRow(const char* name, double scalarMs, double simdMs) {
    const double speedup = simdMs > 0.0 ? scalarMs / simdMs : 0.0;
    std::cout << std::left << std::setw(28) << name
              << " scalar=" << std::fixed << std::setprecision(2) << std::setw(8) << scalarMs << " ms"
              << "  simd=" << std::setw(8) << simdMs << " ms"
              << "  speedup=" << std::setprecision(2) << speedup << "x\n";
}

} // namespace

int main() {
    std::cout << "Brute Step 10 Benchmark (ISA: " << Brute::getRasterizerIsaName() << ")\n";
    std::cout << "====================================================================\n";

    constexpr int kWidth = 1920;
    constexpr int kHeight = 1080;
    const std::uint32_t bgColor = Brute::packBgra(0x1E, 0x29, 0x3B, 0xD0);
    const std::uint32_t opaqueColor = Brute::packBgra(0x0D, 0x94, 0x88, 0xFF);
    const std::uint32_t alphaColor = Brute::packBgra(0xF5, 0x9E, 0x0B, 140);

    Brute::PixelBuffer scalarBuf(kWidth, kHeight);
    Brute::PixelBuffer simdBuf(kWidth, kHeight);
    const Brute::PixelBuffer srcOverlay = makeTestSource(1280, 720);

    // 1. Correctness verification (bit-exact match against scalar baseline).
    scalarBuf.fillSolid(bgColor);
    simdBuf.fillSolid(bgColor);

    const Brute::Rect rect{13, 17, 1293, 731}; // Intentionally unaligned width/origin.
    Brute::fillRect(scalarBuf, rect, opaqueColor);
    Brute::fillRectSimd(simdBuf, rect, opaqueColor);
    if (!buffersMatch(scalarBuf, simdBuf, "fillRect (opaque)")) {
        return 1;
    }

    Brute::fillRect(scalarBuf, rect, alphaColor);
    Brute::fillRectSimd(simdBuf, rect, alphaColor);
    if (!buffersMatch(scalarBuf, simdBuf, "fillRect (alpha blend)")) {
        return 1;
    }

    Brute::blendBuffer(scalarBuf, {37, 41, 1277, 713}, srcOverlay, 3, 5);
    Brute::blendBufferSimd(simdBuf, {37, 41, 1277, 713}, srcOverlay, 3, 5);
    if (!buffersMatch(scalarBuf, simdBuf, "blendBuffer (source-over)")) {
        return 1;
    }

    // Build a realistic anti-aliased glyph bitmap for verification & benchmarking.
    Brute::GlyphCache glyphCache;
    if (!glyphCache.loadFontFile("C:\\Windows\\Fonts\\segoeui.ttf")) {
        std::cerr << "Failed to load font for glyph benchmark.\n";
        return 1;
    }
    const Brute::GlyphBitmap* glyph = glyphCache.getGlyph('W', 64);
    if (!glyph) {
        std::cerr << "Failed to rasterize test glyph.\n";
        return 1;
    }

    Brute::blitGlyph(scalarBuf, 101, 203, *glyph, Brute::packBgra(0xF8, 0xFA, 0xFC, 0xE6));
    Brute::blitGlyphSimd(simdBuf, 101, 203, *glyph, Brute::packBgra(0xF8, 0xFA, 0xFC, 0xE6));
    if (!buffersMatch(scalarBuf, simdBuf, "blitGlyph (64px 'W')")) {
        return 1;
    }

    Brute::fillRoundedRect(
        scalarBuf, {20, 20, 400, 180}, 12.0f, Brute::packBgra(0x12, 0x18, 0x1F, 0xFF), 1.5f, Brute::packBgra(0xFF, 0xFF, 0xFF, 0x40));
    Brute::fillRoundedRectSimd(
        simdBuf, {20, 20, 400, 180}, 12.0f, Brute::packBgra(0x12, 0x18, 0x1F, 0xFF), 1.5f, Brute::packBgra(0xFF, 0xFF, 0xFF, 0x40));
    if (!buffersMatch(scalarBuf, simdBuf, "fillRoundedRect (12px r, 1.5px border)")) {
        return 1;
    }

    Brute::fillLinearGradient(
        scalarBuf, {440, 20, 400, 180}, 10.0f, 150.0f,
        Brute::packBgra(0x0D, 0x94, 0x88, 0xFF), Brute::packBgra(0x63, 0x66, 0xF1, 0xFF),
        1.0f, Brute::packBgra(0xFF, 0xFF, 0xFF, 0x30));
    Brute::fillLinearGradientSimd(
        simdBuf, {440, 20, 400, 180}, 10.0f, 150.0f,
        Brute::packBgra(0x0D, 0x94, 0x88, 0xFF), Brute::packBgra(0x63, 0x66, 0xF1, 0xFF),
        1.0f, Brute::packBgra(0xFF, 0xFF, 0xFF, 0x30));
    if (!buffersMatch(scalarBuf, simdBuf, "fillLinearGradient (150deg rounded)")) {
        return 1;
    }

    std::cout << "[PASS] All AVX-512 outputs are bit-exact with scalar baseline.\n\n";

    // 2. Performance benchmarks.
    volatile std::uint64_t sink = 0;

    const double opaqueScalarMs = measureMs([&]() {
        Brute::fillRect(scalarBuf, {0, 0, kWidth, kHeight}, opaqueColor);
    }, 100);
    const double opaqueSimdMs = measureMs([&]() {
        Brute::fillRectSimd(simdBuf, {0, 0, kWidth, kHeight}, opaqueColor);
    }, 100);
    sink += checksum(simdBuf);
    printRow("fillRect opaque (100x 1080p)", opaqueScalarMs, opaqueSimdMs);

    const double alphaScalarMs = measureMs([&]() {
        Brute::fillRect(scalarBuf, {0, 0, kWidth, kHeight}, alphaColor);
    }, 60);
    const double alphaSimdMs = measureMs([&]() {
        Brute::fillRectSimd(simdBuf, {0, 0, kWidth, kHeight}, alphaColor);
    }, 60);
    sink += checksum(simdBuf);
    printRow("fillRect alpha  (60x 1080p)", alphaScalarMs, alphaSimdMs);

    const double blendScalarMs = measureMs([&]() {
        Brute::blendBuffer(scalarBuf, {100, 100, srcOverlay.width, srcOverlay.height}, srcOverlay);
    }, 60);
    const double blendSimdMs = measureMs([&]() {
        Brute::blendBufferSimd(simdBuf, {100, 100, srcOverlay.width, srcOverlay.height}, srcOverlay);
    }, 60);
    sink += checksum(simdBuf);
    printRow("blendBuffer     (60x 720p)", blendScalarMs, blendSimdMs);

    const std::uint32_t textColor = Brute::packBgra(0xF8, 0xFA, 0xFC, 0xE6);
    const double glyphScalarMs = measureMs([&]() {
        for (int i = 0; i < 200; ++i) {
            Brute::blitGlyph(scalarBuf, (i * 19) % 1600, (i * 37) % 900, *glyph, textColor);
        }
    }, 25);
    const double glyphSimdMs = measureMs([&]() {
        for (int i = 0; i < 200; ++i) {
            Brute::blitGlyphSimd(simdBuf, (i * 19) % 1600, (i * 37) % 900, *glyph, textColor);
        }
    }, 25);
    sink += checksum(simdBuf);
    printRow("blitGlyph 64px  (5000x)", glyphScalarMs, glyphSimdMs);

    const double roundedScalarMs = measureMs([&]() {
        Brute::fillRoundedRect(scalarBuf, {100, 100, 800, 400}, 12.0f, alphaColor, 1.5f, textColor);
    }, 60);
    const double roundedSimdMs = measureMs([&]() {
        Brute::fillRoundedRectSimd(simdBuf, {100, 100, 800, 400}, 12.0f, alphaColor, 1.5f, textColor);
    }, 60);
    sink += checksum(simdBuf);
    printRow("roundedRect     (60x 800x400)", roundedScalarMs, roundedSimdMs);

    const double gradScalarMs = measureMs([&]() {
        Brute::fillLinearGradient(
            scalarBuf, {100, 100, 800, 400}, 12.0f, 150.0f,
            Brute::packBgra(0x0D, 0x94, 0x88, 0xFF), Brute::packBgra(0x63, 0x66, 0xF1, 0xFF));
    }, 40);
    const double gradSimdMs = measureMs([&]() {
        Brute::fillLinearGradientSimd(
            simdBuf, {100, 100, 800, 400}, 12.0f, 150.0f,
            Brute::packBgra(0x0D, 0x94, 0x88, 0xFF), Brute::packBgra(0x63, 0x66, 0xF1, 0xFF));
    }, 40);
    sink += checksum(simdBuf);
    printRow("linearGradient  (40x 800x400)", gradScalarMs, gradSimdMs);

    (void)sink;
    return 0;
}
