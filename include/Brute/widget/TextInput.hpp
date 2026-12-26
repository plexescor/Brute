#pragma once

#include <Brute/Export.hpp>

#include <Brute/widget/Widget.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>

namespace Brute {

// Single-line text input (equivalent to HPR's LineEdit).
// Fixed-height layout: typing, caret movement, and caret blinking are paint-only.
class BRUTE_API TextInput final : public Widget {
public:
    using TextCallback = std::function<void(const std::string&)>;

    TextInput() = default;

    void setText(std::string text);
    const std::string& getText() const;

    void setPlaceholder(std::string placeholder);
    const std::string& getPlaceholder() const;

    void setFontSize(int fontSize);
    int getFontSize() const;

    void setFontWeight(int fontWeight);
    int getFontWeight() const;

    void setTextColor(std::uint32_t bgraColor);
    void setPlaceholderColor(std::uint32_t bgraColor);
    void setBackgroundColor(std::uint32_t bgraColor);
    void setBorder(float width, std::uint32_t colorBgra);
    void setFocusBorderColor(std::uint32_t colorBgra);
    void setBorderRadius(float radius);
    void setPadding(int horizontal, int vertical);

    void setOnEdited(TextCallback callback);
    void setOnAccepted(TextCallback callback);

    bool isFocused() const;
    std::size_t getCaretIndex() const;

    void measure(GlyphCache& glyphCache) override;
    bool onMouseDown(int x, int y, MouseButton button) override;
    void onMouseEnter() override;
    void onMouseLeave() override;
    CursorShape getCursor() const override;

    bool isFocusable() const override;
    void onFocusGained() override;
    void onFocusLost() override;
    bool onKeyDown(KeyCode key) override;
    bool onTextInput(std::string_view utf8Text) override;
    void onTick(float deltaSeconds) override;

protected:
    void paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const override;

private:
    void resetCaretBlink();
    void updateScrollOffset(GlyphCache& glyphCache) const;

    std::string text_;
    std::string placeholder_;
    std::size_t caretIndex_ = 0;
    mutable int scrollOffsetX_ = 0;

    int fontSize_ = 16;
    int fontWeight_ = 400;
    std::uint32_t textColor_ = 0xFFEAECEFu;
    std::uint32_t placeholderColor_ = 0xFF6B7280u;
    std::uint32_t backgroundColor_ = 0xFF1F242Cu;
    std::uint32_t borderColor_ = 0xFF374151u;
    std::uint32_t focusBorderColor_ = 0xFF3B82F6u;
    float borderWidth_ = 1.0f;
    float borderRadius_ = 6.0f;
    int paddingHorizontal_ = 10;
    int paddingVertical_ = 8;

    bool isFocused_ = false;
    bool isHovered_ = false;
    bool caretVisible_ = true;
    float blinkAccumulator_ = 0.0f;

    TextCallback onEdited_;
    TextCallback onAccepted_;
};

} // namespace Brute
