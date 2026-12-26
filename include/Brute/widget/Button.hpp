#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>
#include <string>

namespace Brute {

// Clickable button widget with hover/pressed visuals and an onClick callback.
class BRUTE_API Button final : public Widget {
public:
    explicit Button(std::string label = "Button");

    void setLabel(std::string label);
    const std::string& getLabel() const;

    void setFontSize(int pixelHeight);
    int getFontSize() const;

    void setPadding(int paddingX, int paddingY);

    void setColors(std::uint32_t normalBgra, std::uint32_t hoverBgra, std::uint32_t pressedBgra);
    void setNormalColor(std::uint32_t normalBgra);
    void setTextColor(std::uint32_t bgraColor);

    void setFontWeight(int weight);
    void setBorderRadius(float radius);
    void setBorder(float width, std::uint32_t colorBgra);
    void setBorderColor(std::uint32_t colorBgra);

    void setOnClick(std::function<void()> callback);

    void measure(GlyphCache& glyphCache) override;

    bool onMouseDown(int x, int y, MouseButton button) override;
    bool onMouseUp(int x, int y, MouseButton button) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    CursorShape getCursor() const override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    std::string label_;
    int fontSize_ = 18;
    int fontWeight_ = 600;
    int paddingX_ = 24;
    int paddingY_ = 12;
    float borderRadius_ = 6.0f;
    float borderWidth_ = 0.0f;
    std::uint32_t borderColor_ = 0;

    std::uint32_t normalColor_ = packBgra(0x0D, 0x94, 0x88, 0xFF);
    std::uint32_t hoverColor_ = packBgra(0x14, 0xB8, 0xA6, 0xFF);
    std::uint32_t pressedColor_ = packBgra(0x0F, 0x76, 0x6E, 0xFF);
    std::uint32_t textColor_ = packBgra(0xFF, 0xFF, 0xFF, 0xFF);

    bool isHovered_ = false;
    bool isPressed_ = false;

    std::function<void()> onClick_;
};

} // namespace Brute
