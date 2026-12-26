#pragma once

#include <Brute/Export.hpp>

#include <Brute/platform/PixelBuffer.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Brute {

struct WindowConfig {
    std::string title = "Brute";
    int width = 800;
    int height = 600;
    bool noFrame = false;       // Frameless window with custom drag/resize edges.
    int minWidth = 0;           // 0 = unconstrained.
    int minHeight = 0;          // 0 = unconstrained.
    int resizeBorderWidth = 6;  // Edge resize hit-test thickness when noFrame == true.
    int titleBarHeight = 0;     // Optional draggable caption region height when noFrame == true.
};

struct TrayMenuItem {
    std::uint32_t id = 0;
    std::string label;
    bool isSeparator = false;
};

enum class EventType {
    Resize,
    MouseMove,
    MouseDown,
    MouseUp,
    DoubleClick,
    MouseWheel,
    KeyDown,
    KeyUp,
    TextInput,
    TrayActivate,
    TrayMenuItem,
};

enum class MouseButton {
    Left,
    Right,
    Middle,
};

enum class CursorShape {
    Default,
    Pointer,
    RowResize,
    TextBeam,
};

enum class KeyCode {
    Unknown,
    Backspace,
    Delete,
    Enter,
    Escape,
    Tab,
    Left,
    Right,
    Up,
    Down,
    Home,
    End,
};

struct PlatformEvent {
    EventType type = EventType::MouseMove;
    int width = 0;
    int height = 0;
    int x = 0;
    int y = 0;
    float scrollDeltaY = 0.0f; // Positive = scroll up, negative = scroll down (1.0 per wheel notch).
    MouseButton button = MouseButton::Left;
    KeyCode key = KeyCode::Unknown;
    std::string text; // UTF-8 payload for EventType::TextInput.
    std::uint32_t menuItemId = 0; // Selected item ID for EventType::TrayMenuItem.
};

using EventCallback = std::function<void(const PlatformEvent&)>;

// Thin platform abstraction isolating OS window creation, message pumping,
// input events, cursors, and CPU-buffer presentation so Linux (Wayland) can be
// added later without modifying higher layers.
class BRUTE_API IPlatformWindow {
public:
    virtual ~IPlatformWindow() = default;

    virtual void setEventCallback(EventCallback callback) = 0;
    virtual void pollEvents() = 0;
    virtual bool shouldClose() const = 0;
    virtual int getWidth() const = 0;
    virtual int getHeight() const = 0;
    virtual float getDpiScale() const = 0;
    virtual void setCursor(CursorShape cursor) = 0;
    virtual void setTitle(const std::string& title) = 0;
    virtual void setMinSize(int minWidth, int minHeight) = 0;
    virtual void setTitleBarHeight(int height) = 0;
    virtual void showWindow() = 0;
    virtual void hideWindow() = 0;
    virtual void minimizeWindow() = 0;
    virtual void toggleMaximizeWindow() = 0;
    virtual void setTrayMenu(const std::string& tooltip, const std::vector<TrayMenuItem>& items) = 0;
    virtual void removeTrayIcon() = 0;
    virtual void presentBuffer(const PixelBuffer& buffer) = 0;
    virtual void waitForNextFrame(
        std::chrono::steady_clock::time_point frameStart,
        std::chrono::nanoseconds targetFrameDuration) = 0;
};

BRUTE_API std::unique_ptr<IPlatformWindow> createPlatformWindow(const WindowConfig& config);

} // namespace Brute
