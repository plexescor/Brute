#include <Brute/widget/TextInput.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/TextRenderer.hpp>

#include <algorithm>
#include <cmath>

namespace Brute {

namespace {

constexpr float kCaretBlinkInterval = 0.53f;

std::size_t prevCodepoint(const std::string& text, std::size_t index) {
    if (index == 0) {
        return 0;
    }
    std::size_t pos = std::min(index, text.size()) - 1;
    while (pos > 0 && (static_cast<unsigned char>(text[pos]) & 0xC0u) == 0x80u) {
        --pos;
    }
    return pos;
}

std::size_t nextCodepoint(const std::string& text, std::size_t index) {
    if (index >= text.size()) {
        return text.size();
    }
    std::size_t pos = index + 1;
    while (pos < text.size() && (static_cast<unsigned char>(text[pos]) & 0xC0u) == 0x80u) {
        ++pos;
    }
    return pos;
}

std::string stripNewlines(std::string_view input) {
    std::string result;
    result.reserve(input.size());
    for (char ch : input) {
        if (ch != '\r' && ch != '\n') {
            result.push_back(ch);
        }
    }
    return result;
}

} // namespace

void TextInput::setText(std::string text) {
    std::string clean = stripNewlines(text);
    if (text_ == clean) {
        return;
    }
    text_ = std::move(clean);
    caretIndex_ = std::min(caretIndex_, text_.size());
    scrollOffsetX_ = 0;
    markPaintDirty();
}

const std::string& TextInput::getText() const {
    return text_;
}

void TextInput::setPlaceholder(std::string placeholder) {
    if (placeholder_ == placeholder) {
        return;
    }
    placeholder_ = std::move(placeholder);
    markPaintDirty();
}

const std::string& TextInput::getPlaceholder() const {
    return placeholder_;
}

void TextInput::setFontSize(int fontSize) {
    const int clamped = std::max(8, fontSize);
    if (fontSize_ == clamped) {
        return;
    }
    fontSize_ = clamped;
    markLayoutDirty();
}

int TextInput::getFontSize() const {
    return fontSize_;
}

void TextInput::setFontWeight(int fontWeight) {
    if (fontWeight_ == fontWeight) {
        return;
    }
    fontWeight_ = fontWeight;
    markPaintDirty();
}

int TextInput::getFontWeight() const {
    return fontWeight_;
}

void TextInput::setTextColor(std::uint32_t bgraColor) {
    if (textColor_ != bgraColor) {
        textColor_ = bgraColor;
        markPaintDirty();
    }
}

void TextInput::setPlaceholderColor(std::uint32_t bgraColor) {
    if (placeholderColor_ != bgraColor) {
        placeholderColor_ = bgraColor;
        markPaintDirty();
    }
}

void TextInput::setBackgroundColor(std::uint32_t bgraColor) {
    if (backgroundColor_ != bgraColor) {
        backgroundColor_ = bgraColor;
        markPaintDirty();
    }
}

void TextInput::setBorder(float width, std::uint32_t colorBgra) {
    const float clamped = std::max(0.0f, width);
    if (std::fabs(borderWidth_ - clamped) < 0.001f && borderColor_ == colorBgra) {
        return;
    }
    borderWidth_ = clamped;
    borderColor_ = colorBgra;
    markPaintDirty();
}

void TextInput::setFocusBorderColor(std::uint32_t colorBgra) {
    if (focusBorderColor_ != colorBgra) {
        focusBorderColor_ = colorBgra;
        markPaintDirty();
    }
}

void TextInput::setBorderRadius(float radius) {
    const float clamped = std::max(0.0f, radius);
    if (std::fabs(borderRadius_ - clamped) < 0.001f) {
        return;
    }
    borderRadius_ = clamped;
    markPaintDirty();
}

void TextInput::setPadding(int horizontal, int vertical) {
    const int cH = std::max(0, horizontal);
    const int cV = std::max(0, vertical);
    if (paddingHorizontal_ == cH && paddingVertical_ == cV) {
        return;
    }
    paddingHorizontal_ = cH;
    paddingVertical_ = cV;
    markLayoutDirty();
}

void TextInput::setOnEdited(TextCallback callback) {
    onEdited_ = std::move(callback);
}

void TextInput::setOnAccepted(TextCallback callback) {
    onAccepted_ = std::move(callback);
}

bool TextInput::isFocused() const {
    return isFocused_;
}

std::size_t TextInput::getCaretIndex() const {
    return caretIndex_;
}

void TextInput::measure(GlyphCache&) {
    const int defaultWidth = 220;
    const int defaultHeight = fontSize_ + 4 + paddingVertical_ * 2;
    setMeasuredSize(defaultWidth, defaultHeight);
}

bool TextInput::onMouseDown(int, int, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    caretIndex_ = text_.size();
    resetCaretBlink();
    markPaintDirty();
    return true;
}

void TextInput::onMouseEnter() {
    isHovered_ = true;
    markPaintDirty();
}

void TextInput::onMouseLeave() {
    isHovered_ = false;
    markPaintDirty();
}

CursorShape TextInput::getCursor() const {
    return CursorShape::TextBeam;
}

bool TextInput::isFocusable() const {
    return visible_;
}

void TextInput::onFocusGained() {
    isFocused_ = true;
    resetCaretBlink();
    markPaintDirty();
}

void TextInput::onFocusLost() {
    isFocused_ = false;
    caretVisible_ = false;
    blinkAccumulator_ = 0.0f;
    markPaintDirty();
}

bool TextInput::onKeyDown(KeyCode key) {
    if (!isFocused_) {
        return false;
    }

    switch (key) {
    case KeyCode::Backspace:
        if (caretIndex_ > 0) {
            const std::size_t prev = prevCodepoint(text_, caretIndex_);
            text_.erase(prev, caretIndex_ - prev);
            caretIndex_ = prev;
            resetCaretBlink();
            markPaintDirty();
            if (onEdited_) {
                onEdited_(text_);
            }
        }
        return true;

    case KeyCode::Delete:
        if (caretIndex_ < text_.size()) {
            const std::size_t next = nextCodepoint(text_, caretIndex_);
            text_.erase(caretIndex_, next - caretIndex_);
            resetCaretBlink();
            markPaintDirty();
            if (onEdited_) {
                onEdited_(text_);
            }
        }
        return true;

    case KeyCode::Left:
        if (caretIndex_ > 0) {
            caretIndex_ = prevCodepoint(text_, caretIndex_);
            resetCaretBlink();
            markPaintDirty();
        }
        return true;

    case KeyCode::Right:
        if (caretIndex_ < text_.size()) {
            caretIndex_ = nextCodepoint(text_, caretIndex_);
            resetCaretBlink();
            markPaintDirty();
        }
        return true;

    case KeyCode::Home:
        if (caretIndex_ != 0) {
            caretIndex_ = 0;
            resetCaretBlink();
            markPaintDirty();
        }
        return true;

    case KeyCode::End:
        if (caretIndex_ != text_.size()) {
            caretIndex_ = text_.size();
            resetCaretBlink();
            markPaintDirty();
        }
        return true;

    case KeyCode::Enter:
        if (onAccepted_) {
            onAccepted_(text_);
        }
        return true;

    default:
        return false;
    }
}

bool TextInput::onTextInput(std::string_view utf8Text) {
    if (!isFocused_) {
        return false;
    }
    const std::string clean = stripNewlines(utf8Text);
    if (clean.empty()) {
        return false;
    }
    text_.insert(caretIndex_, clean);
    caretIndex_ += clean.size();
    resetCaretBlink();
    markPaintDirty();
    if (onEdited_) {
        onEdited_(text_);
    }
    return true;
}

void TextInput::onTick(float deltaSeconds) {
    if (!isFocused_) {
        return;
    }
    blinkAccumulator_ += deltaSeconds;
    if (blinkAccumulator_ >= kCaretBlinkInterval) {
        blinkAccumulator_ -= kCaretBlinkInterval;
        caretVisible_ = !caretVisible_;
        markPaintDirty();
    }
}

void TextInput::resetCaretBlink() {
    caretVisible_ = true;
    blinkAccumulator_ = 0.0f;
}

void TextInput::updateScrollOffset(GlyphCache& glyphCache) const {
    const int contentW = std::max(0, bounds_.width - paddingHorizontal_ * 2 - 2);
    if (contentW <= 0) {
        scrollOffsetX_ = 0;
        return;
    }
    const TextSize beforeCaret = measureText(
        glyphCache,
        std::string_view(text_.data(), std::min(caretIndex_, text_.size())),
        fontSize_,
        fontWeight_);
    if (beforeCaret.width - scrollOffsetX_ > contentW) {
        scrollOffsetX_ = beforeCaret.width - contentW;
    } else if (beforeCaret.width < scrollOffsetX_) {
        scrollOffsetX_ = beforeCaret.width;
    }
    if (scrollOffsetX_ < 0) {
        scrollOffsetX_ = 0;
    }
}

void TextInput::paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const {
    const Rect visual = getVisualBounds();
    if (visual.isEmpty()) {
        return;
    }

    const std::uint32_t activeBorder = isFocused_ ? focusBorderColor_
                                                  : (isHovered_ ? 0xFF4B5563u : borderColor_);
    renderer.fillRoundedRect(
        visual,
        borderRadius_,
        applyOpacity(backgroundColor_, opacity_),
        borderWidth_,
        applyOpacity(activeBorder, opacity_));

    const Rect contentRect{
        visual.x + paddingHorizontal_,
        visual.y + 1,
        std::max(0, visual.width - paddingHorizontal_ * 2),
        std::max(0, visual.height - 2),
    };
    if (contentRect.isEmpty()) {
        return;
    }

    updateScrollOffset(glyphCache);

    renderer.pushClipRect(contentRect);

    const int textY = visual.y + std::max(0, (visual.height - fontSize_) / 2);
    const int textX = contentRect.x - scrollOffsetX_;

    if (text_.empty()) {
        if (!placeholder_.empty()) {
            drawText(
                renderer,
                glyphCache,
                placeholder_,
                contentRect.x,
                textY,
                fontSize_,
                applyOpacity(placeholderColor_, opacity_),
                fontWeight_);
        }
    } else {
        drawText(
            renderer,
            glyphCache,
            text_,
            textX,
            textY,
            fontSize_,
            applyOpacity(textColor_, opacity_),
            fontWeight_);
    }

    if (isFocused_ && caretVisible_) {
        const TextSize prefix = measureText(
            glyphCache,
            std::string_view(text_.data(), std::min(caretIndex_, text_.size())),
            fontSize_,
            fontWeight_);
        const int caretX = textX + prefix.width;
        const int caretH = std::min(contentRect.height - 4, fontSize_ + 4);
        const int caretY = visual.y + (visual.height - caretH) / 2;
        renderer.fillRect({caretX, caretY, 2, std::max(1, caretH)}, applyOpacity(textColor_, opacity_));
    }

    renderer.popClipRect();
}

} // namespace Brute
