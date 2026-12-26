#include <Brute/widget/TextArea.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/TextRenderer.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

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

struct LineSpan {
    std::size_t start;
    std::size_t end; // exclusive of '\n'
};

std::vector<LineSpan> splitLines(const std::string& text) {
    std::vector<LineSpan> lines;
    std::size_t lineStart = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\n') {
            lines.push_back({lineStart, i});
            lineStart = i + 1;
        }
    }
    lines.push_back({lineStart, text.size()});
    return lines;
}

std::size_t findLineIndex(const std::vector<LineSpan>& lines, std::size_t caret) {
    for (std::size_t i = 0; i < lines.size(); ++i) {
        if (caret <= lines[i].end) {
            return i;
        }
    }
    return lines.empty() ? 0 : lines.size() - 1;
}

std::string normalizeNewlines(std::string_view input) {
    std::string out;
    out.reserve(input.size());
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '\r') {
            out.push_back('\n');
            if (i + 1 < input.size() && input[i + 1] == '\n') {
                ++i;
            }
        } else {
            out.push_back(input[i]);
        }
    }
    return out;
}

} // namespace

void TextArea::setText(std::string text) {
    std::string normalized = normalizeNewlines(text);
    if (text_ == normalized) {
        return;
    }
    text_ = std::move(normalized);
    caretIndex_ = std::min(caretIndex_, text_.size());
    scrollOffsetY_ = 0;
    markPaintDirty();
}

const std::string& TextArea::getText() const {
    return text_;
}

void TextArea::setPlaceholder(std::string placeholder) {
    if (placeholder_ == placeholder) {
        return;
    }
    placeholder_ = std::move(placeholder);
    markPaintDirty();
}

const std::string& TextArea::getPlaceholder() const {
    return placeholder_;
}

void TextArea::setFontSize(int fontSize) {
    const int clamped = std::max(8, fontSize);
    if (fontSize_ == clamped) {
        return;
    }
    fontSize_ = clamped;
    markPaintDirty();
}

int TextArea::getFontSize() const {
    return fontSize_;
}

void TextArea::setFontWeight(int fontWeight) {
    if (fontWeight_ == fontWeight) {
        return;
    }
    fontWeight_ = fontWeight;
    markPaintDirty();
}

int TextArea::getFontWeight() const {
    return fontWeight_;
}

void TextArea::setTextColor(std::uint32_t bgraColor) {
    if (textColor_ != bgraColor) {
        textColor_ = bgraColor;
        markPaintDirty();
    }
}

void TextArea::setPlaceholderColor(std::uint32_t bgraColor) {
    if (placeholderColor_ != bgraColor) {
        placeholderColor_ = bgraColor;
        markPaintDirty();
    }
}

void TextArea::setBackgroundColor(std::uint32_t bgraColor) {
    if (backgroundColor_ != bgraColor) {
        backgroundColor_ = bgraColor;
        markPaintDirty();
    }
}

void TextArea::setBorder(float width, std::uint32_t colorBgra) {
    const float clamped = std::max(0.0f, width);
    if (std::fabs(borderWidth_ - clamped) < 0.001f && borderColor_ == colorBgra) {
        return;
    }
    borderWidth_ = clamped;
    borderColor_ = colorBgra;
    markPaintDirty();
}

void TextArea::setFocusBorderColor(std::uint32_t colorBgra) {
    if (focusBorderColor_ != colorBgra) {
        focusBorderColor_ = colorBgra;
        markPaintDirty();
    }
}

void TextArea::setBorderRadius(float radius) {
    const float clamped = std::max(0.0f, radius);
    if (std::fabs(borderRadius_ - clamped) < 0.001f) {
        return;
    }
    borderRadius_ = clamped;
    markPaintDirty();
}

void TextArea::setPadding(int horizontal, int vertical) {
    const int cH = std::max(0, horizontal);
    const int cV = std::max(0, vertical);
    if (paddingHorizontal_ == cH && paddingVertical_ == cV) {
        return;
    }
    paddingHorizontal_ = cH;
    paddingVertical_ = cV;
    markLayoutDirty();
}

void TextArea::setOnEdited(TextCallback callback) {
    onEdited_ = std::move(callback);
}

bool TextArea::isFocused() const {
    return isFocused_;
}

std::size_t TextArea::getCaretIndex() const {
    return caretIndex_;
}

void TextArea::measure(GlyphCache&) {
    setMeasuredSize(280, 96);
}

bool TextArea::onMouseDown(int, int y, MouseButton button) {
    if (button != MouseButton::Left) {
        return false;
    }
    const auto lines = splitLines(text_);
    const int lineH = getLineHeight();
    const Rect visual = getVisualBounds();
    const int relY = (y - (visual.y + paddingVertical_)) + scrollOffsetY_;
    const int lineIdx = std::clamp(relY / std::max(1, lineH), 0, static_cast<int>(lines.size()) - 1);
    caretIndex_ = lines[static_cast<std::size_t>(lineIdx)].end;
    resetCaretBlink();
    markPaintDirty();
    return true;
}

bool TextArea::onMouseWheel(int, int, float scrollDeltaY) {
    const auto lines = splitLines(text_);
    const int lineH = getLineHeight();
    const int totalH = static_cast<int>(lines.size()) * lineH;
    const int viewH = std::max(0, bounds_.height - paddingVertical_ * 2);
    const int maxScroll = std::max(0, totalH - viewH);
    if (maxScroll <= 0) {
        return false;
    }
    const int next = std::clamp(
        scrollOffsetY_ - static_cast<int>(std::lround(scrollDeltaY * lineH * 2.0f)),
        0,
        maxScroll);
    if (next == scrollOffsetY_) {
        return false;
    }
    scrollOffsetY_ = next;
    markPaintDirty();
    return true;
}

void TextArea::onMouseEnter() {
    isHovered_ = true;
    markPaintDirty();
}

void TextArea::onMouseLeave() {
    isHovered_ = false;
    markPaintDirty();
}

CursorShape TextArea::getCursor() const {
    return CursorShape::TextBeam;
}

bool TextArea::isFocusable() const {
    return visible_;
}

void TextArea::onFocusGained() {
    isFocused_ = true;
    resetCaretBlink();
    markPaintDirty();
}

void TextArea::onFocusLost() {
    isFocused_ = false;
    caretVisible_ = false;
    blinkAccumulator_ = 0.0f;
    markPaintDirty();
}

bool TextArea::onKeyDown(KeyCode key) {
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

    case KeyCode::Enter:
        text_.insert(caretIndex_, "\n");
        ++caretIndex_;
        resetCaretBlink();
        markPaintDirty();
        if (onEdited_) {
            onEdited_(text_);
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

    case KeyCode::Home: {
        const auto lines = splitLines(text_);
        const std::size_t idx = findLineIndex(lines, caretIndex_);
        caretIndex_ = lines[idx].start;
        resetCaretBlink();
        markPaintDirty();
        return true;
    }

    case KeyCode::End: {
        const auto lines = splitLines(text_);
        const std::size_t idx = findLineIndex(lines, caretIndex_);
        caretIndex_ = lines[idx].end;
        resetCaretBlink();
        markPaintDirty();
        return true;
    }

    case KeyCode::Up: {
        const auto lines = splitLines(text_);
        const std::size_t idx = findLineIndex(lines, caretIndex_);
        if (idx > 0) {
            const std::size_t col = caretIndex_ - lines[idx].start;
            const std::size_t targetLen = lines[idx - 1].end - lines[idx - 1].start;
            caretIndex_ = lines[idx - 1].start + std::min(col, targetLen);
            resetCaretBlink();
            markPaintDirty();
        }
        return true;
    }

    case KeyCode::Down: {
        const auto lines = splitLines(text_);
        const std::size_t idx = findLineIndex(lines, caretIndex_);
        if (idx + 1 < lines.size()) {
            const std::size_t col = caretIndex_ - lines[idx].start;
            const std::size_t targetLen = lines[idx + 1].end - lines[idx + 1].start;
            caretIndex_ = lines[idx + 1].start + std::min(col, targetLen);
            resetCaretBlink();
            markPaintDirty();
        }
        return true;
    }

    default:
        return false;
    }
}

bool TextArea::onTextInput(std::string_view utf8Text) {
    if (!isFocused_) {
        return false;
    }
    const std::string normalized = normalizeNewlines(utf8Text);
    if (normalized.empty()) {
        return false;
    }
    text_.insert(caretIndex_, normalized);
    caretIndex_ += normalized.size();
    resetCaretBlink();
    markPaintDirty();
    if (onEdited_) {
        onEdited_(text_);
    }
    return true;
}

void TextArea::onTick(float deltaSeconds) {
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

void TextArea::resetCaretBlink() {
    caretVisible_ = true;
    blinkAccumulator_ = 0.0f;
}

int TextArea::getLineHeight() const {
    return static_cast<int>(std::ceil(static_cast<float>(fontSize_) * 1.35f));
}

void TextArea::paintSelf(IRenderBackend& renderer, GlyphCache& glyphCache) const {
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
        visual.y + paddingVertical_,
        std::max(0, visual.width - paddingHorizontal_ * 2),
        std::max(0, visual.height - paddingVertical_ * 2),
    };
    if (contentRect.isEmpty()) {
        return;
    }

    renderer.pushClipRect(contentRect);

    if (text_.empty() && !placeholder_.empty()) {
        drawText(
            renderer,
            glyphCache,
            placeholder_,
            contentRect.x,
            contentRect.y,
            fontSize_,
            applyOpacity(placeholderColor_, opacity_),
            fontWeight_);
    } else {
        const auto lines = splitLines(text_);
        const int lineH = getLineHeight();
        const std::size_t caretLine = findLineIndex(lines, caretIndex_);

        for (std::size_t i = 0; i < lines.size(); ++i) {
            const int y = contentRect.y + static_cast<int>(i) * lineH - scrollOffsetY_;
            if (y + lineH < contentRect.y || y > contentRect.y + contentRect.height) {
                continue;
            }
            const std::string_view lineView(
                text_.data() + lines[i].start,
                lines[i].end - lines[i].start);
            if (!lineView.empty()) {
                drawText(
                    renderer,
                    glyphCache,
                    lineView,
                    contentRect.x,
                    y,
                    fontSize_,
                    applyOpacity(textColor_, opacity_),
                    fontWeight_);
            }
            if (isFocused_ && caretVisible_ && i == caretLine) {
                const std::string_view prefix(
                    text_.data() + lines[i].start,
                    std::min(caretIndex_, lines[i].end) - lines[i].start);
                const TextSize prefixSize = measureText(glyphCache, prefix, fontSize_, fontWeight_);
                renderer.fillRect(
                    {contentRect.x + prefixSize.width, y, 2, std::max(1, fontSize_ + 2)},
                    applyOpacity(textColor_, opacity_));
            }
        }
    }

    if (text_.empty() && isFocused_ && caretVisible_) {
        renderer.fillRect(
            {contentRect.x, contentRect.y, 2, std::max(1, fontSize_ + 2)},
            applyOpacity(textColor_, opacity_));
    }

    renderer.popClipRect();
}

} // namespace Brute
