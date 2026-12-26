#pragma once

#include <Brute/platform/PlatformWindow.hpp>

#include <cstdint>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace Brute {

class Win32Window final : public IPlatformWindow {
public:
    explicit Win32Window(const WindowConfig& config);
    ~Win32Window() override;

    Win32Window(const Win32Window&) = delete;
    Win32Window& operator=(const Win32Window&) = delete;

    void setEventCallback(EventCallback callback) override;
    void pollEvents() override;
    bool shouldClose() const override;
    int getWidth() const override;
    int getHeight() const override;
    float getDpiScale() const override;
    void setCursor(CursorShape cursor) override;
    void setTitle(const std::string& title) override;
    void setMinSize(int minWidth, int minHeight) override;
    void setTitleBarHeight(int height) override;
    void showWindow() override;
    void hideWindow() override;
    void minimizeWindow() override;
    void toggleMaximizeWindow() override;
    void setTrayMenu(const std::string& tooltip, const std::vector<TrayMenuItem>& items) override;
    void removeTrayIcon() override;
    void presentBuffer(const PixelBuffer& buffer) override;
    void waitForNextFrame(
        std::chrono::steady_clock::time_point frameStart,
        std::chrono::nanoseconds targetFrameDuration) override;

private:
    static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static void ensureWindowClassRegistered(HINSTANCE instance);
    static void ensureDpiAwareness();
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void createOrResizeDibSection(int width, int height);
    void releaseDibSection();
    LRESULT handleNonClientHitTest(LPARAM lParam) const;
    void handleTrayIconMessage(LPARAM lParam);
    void showTrayContextMenu();

    static constexpr UINT kTrayIconMessage = WM_APP + 42;
    static constexpr UINT kTrayIconId = 1;

    HWND hwnd_ = nullptr;
    HDC windowDc_ = nullptr;
    HDC memoryDc_ = nullptr;
    HBITMAP dibBitmap_ = nullptr;
    HGDIOBJ previousBitmap_ = nullptr;
    std::uint8_t* dibPixels_ = nullptr;

    int dibWidth_ = 0;
    int dibHeight_ = 0;
    int clientWidth_ = 0;
    int clientHeight_ = 0;
    bool noFrame_ = false;
    int minWidth_ = 0;
    int minHeight_ = 0;
    int resizeBorderWidth_ = 6;
    int titleBarHeight_ = 0;
    float dpiScale_ = 1.0f;
    bool shouldClose_ = false;
    bool trayIconAdded_ = false;
    std::vector<TrayMenuItem> trayMenuItems_;

    EventCallback eventCallback_;
    std::vector<PlatformEvent> pendingEvents_;
    HANDLE frameTimer_ = nullptr;
    CursorShape currentCursor_ = CursorShape::Default;
    int captureCount_ = 0;
    wchar_t pendingHighSurrogate_ = 0;
};

} // namespace Brute
