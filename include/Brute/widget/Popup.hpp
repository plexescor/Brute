#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstdint>
#include <functional>

namespace Brute {

// Floating overlay card positioned absolutely with high zIndex (default 100).
// Defaults to hidden (visible = false); supports dismiss on outside click or Escape.
class BRUTE_API Popup final : public Widget {
public:
    using DismissCallback = std::function<void()>;

    Popup();

    void open();
    void close();
    void dismiss();

    void setDismissOnOutsideClick(bool enabled);
    bool getDismissOnOutsideClick() const;

    void setOnDismiss(DismissCallback callback);

    void setBackgroundColor(std::uint32_t bgraColor);
    void setLinearGradient(float angleDegrees, std::uint32_t startBgra, std::uint32_t endBgra);
    void setBorderRadius(float radius);
    void setBorder(float width, std::uint32_t colorBgra);
    void setPadding(int padding);
    void setPadding(int left, int top, int right, int bottom);

    Rect getPaintDirtyBounds() const override;
    void measure(GlyphCache& glyphCache) override;
    void layout(const Rect& availableBounds, GlyphCache& glyphCache) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    bool dismissOnOutsideClick_ = true;
    DismissCallback onDismiss_;

    std::uint32_t backgroundColor_ = 0xFF1F242Cu;
    bool hasGradient_ = false;
    float gradientAngle_ = 160.0f;
    std::uint32_t gradientStart_ = 0xFF252B36u;
    std::uint32_t gradientEnd_ = 0xFF1A1E26u;
    float borderRadius_ = 10.0f;
    float borderWidth_ = 1.0f;
    std::uint32_t borderColor_ = 0xFF3E4656u;

    int paddingLeft_ = 12;
    int paddingTop_ = 12;
    int paddingRight_ = 12;
    int paddingBottom_ = 12;
};

} // namespace Brute
