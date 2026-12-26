#include "platform/win32/Win32Window.hpp"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <shellapi.h>
#include <stdexcept>
#include <string>
#include <thread>
#include <windowsx.h>

namespace Brute {

namespace {

constexpr wchar_t kWindowClassName[] = L"BruteWin32WindowClass";

std::wstring utf8ToWide(const std::string& utf8) {
    if (utf8.empty()) {
        return {};
    }
    const int requiredSize = MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (requiredSize <= 0) {
        return L"Brute";
    }
    std::wstring wide(static_cast<std::size_t>(requiredSize), L'\0');
    MultiByteToWideChar(
        CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), requiredSize);
    return wide;
}

std::string wideToUtf8(const wchar_t* wide, int count) {
    if (!wide || count <= 0) {
        return {};
    }
    const int required = WideCharToMultiByte(CP_UTF8, 0, wide, count, nullptr, 0, nullptr, nullptr);
    if (required <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(required), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, count, out.data(), required, nullptr, nullptr);
    return out;
}

KeyCode mapVirtualKey(WPARAM vk) {
    switch (vk) {
    case VK_BACK: return KeyCode::Backspace;
    case VK_DELETE: return KeyCode::Delete;
    case VK_RETURN: return KeyCode::Enter;
    case VK_ESCAPE: return KeyCode::Escape;
    case VK_TAB: return KeyCode::Tab;
    case VK_LEFT: return KeyCode::Left;
    case VK_RIGHT: return KeyCode::Right;
    case VK_UP: return KeyCode::Up;
    case VK_DOWN: return KeyCode::Down;
    case VK_HOME: return KeyCode::Home;
    case VK_END: return KeyCode::End;
    default: return KeyCode::Unknown;
    }
}

} // namespace

void Win32Window::ensureWindowClassRegistered(HINSTANCE instance) {
    static bool isRegistered = false;
    if (isRegistered) {
        return;
    }

    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(WNDCLASSEXW);
    windowClass.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC | CS_DBLCLKS;
    windowClass.lpfnWndProc = &Win32Window::windowProc;
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.lpszClassName = kWindowClassName;

    if (!RegisterClassExW(&windowClass)) {
        const DWORD error = GetLastError();
        if (error != ERROR_CLASS_ALREADY_EXISTS) {
            throw std::runtime_error("Failed to register Win32 window class.");
        }
    }

    isRegistered = true;
}

void Win32Window::ensureDpiAwareness() {
    static bool initialized = false;
    if (initialized) {
        return;
    }
    initialized = true;

    // Opt into Per-Monitor DPI Awareness V2 so Windows does not bilinearly
    // stretch our 1:1 CPU DIB section (which makes text and edges blurry on HiDPI).
    using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        const auto setCtx = reinterpret_cast<SetDpiCtxFn>(
            GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
        if (setCtx && setCtx(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) {
            return;
        }
    }

    SetProcessDPIAware();
}

UINT queryWindowDpi(HWND hwnd) {
    using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        const auto getDpi = reinterpret_cast<GetDpiForWindowFn>(
            GetProcAddress(user32, "GetDpiForWindow"));
        if (getDpi) {
            const UINT dpi = getDpi(hwnd);
            if (dpi > 0) {
                return dpi;
            }
        }
    }
    return 96;
}

Win32Window::Win32Window(const WindowConfig& config)
    : clientWidth_(std::max(1, config.width)),
      clientHeight_(std::max(1, config.height)),
      noFrame_(config.noFrame),
      minWidth_(std::max(0, config.minWidth)),
      minHeight_(std::max(0, config.minHeight)),
      resizeBorderWidth_(std::max(1, config.resizeBorderWidth)),
      titleBarHeight_(std::max(0, config.titleBarHeight)) {
    ensureDpiAwareness();
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    ensureWindowClassRegistered(instance);

    const DWORD windowStyle = noFrame_
                                  ? (WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU)
                                  : WS_OVERLAPPEDWINDOW;
    RECT windowRect{0, 0, clientWidth_, clientHeight_};
    if (!noFrame_) {
        AdjustWindowRectEx(&windowRect, windowStyle, FALSE, 0);
    }

    const int outerWidth = windowRect.right - windowRect.left;
    const int outerHeight = windowRect.bottom - windowRect.top;
    const std::wstring wideTitle = utf8ToWide(config.title);

    // CW_USEDEFAULT is ignored/undefined for WS_POPUP windows; center frameless
    // windows inside the primary monitor work area instead.
    int posX = CW_USEDEFAULT;
    int posY = CW_USEDEFAULT;
    if (noFrame_) {
        RECT workArea{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
        const int workW = workArea.right - workArea.left;
        const int workH = workArea.bottom - workArea.top;
        posX = workArea.left + std::max(0, (workW - outerWidth) / 2);
        posY = workArea.top + std::max(0, (workH - outerHeight) / 2);
    }

    hwnd_ = CreateWindowExW(
        0,
        kWindowClassName,
        wideTitle.c_str(),
        windowStyle,
        posX,
        posY,
        outerWidth,
        outerHeight,
        nullptr,
        nullptr,
        instance,
        this);

    if (!hwnd_) {
        throw std::runtime_error("Failed to create Win32 window.");
    }

    if (noFrame_) {
        SetWindowPos(
            hwnd_,
            nullptr,
            0,
            0,
            0,
            0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }

    windowDc_ = GetDC(hwnd_);
    memoryDc_ = CreateCompatibleDC(windowDc_);
    if (!windowDc_ || !memoryDc_) {
        releaseDibSection();
        if (memoryDc_) {
            DeleteDC(memoryDc_);
            memoryDc_ = nullptr;
        }
        if (windowDc_) {
            ReleaseDC(hwnd_, windowDc_);
            windowDc_ = nullptr;
        }
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
        throw std::runtime_error("Failed to initialize Win32 device contexts.");
    }

    createOrResizeDibSection(clientWidth_, clientHeight_);

    frameTimer_ = CreateWaitableTimerExW(
        nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);

    const UINT dpi = queryWindowDpi(hwnd_);
    dpiScale_ = static_cast<float>(dpi) / 96.0f;
    std::cout << "Display DPI: " << dpi << " (" << static_cast<int>(dpiScale_ * 100.0f + 0.5f)
              << "%, rendering 1:1 physical pixels)" << std::endl;

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
}

Win32Window::~Win32Window() {
    removeTrayIcon();
    releaseDibSection();

    if (frameTimer_) {
        CloseHandle(frameTimer_);
        frameTimer_ = nullptr;
    }

    if (memoryDc_) {
        DeleteDC(memoryDc_);
        memoryDc_ = nullptr;
    }
    if (windowDc_ && hwnd_) {
        ReleaseDC(hwnd_, windowDc_);
        windowDc_ = nullptr;
    }
    if (hwnd_) {
        DestroyWindow(hwnd_);
        hwnd_ = nullptr;
    }
}

void Win32Window::setEventCallback(EventCallback callback) {
    eventCallback_ = std::move(callback);
}

void Win32Window::pollEvents() {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) {
            shouldClose_ = true;
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    // Dispatch queued events on the normal C++ call stack (outside windowProc)
    // so listener exceptions or re-entrant logic never cross a Win32 boundary.
    if (eventCallback_ && !pendingEvents_.empty()) {
        std::vector<PlatformEvent> events;
        events.swap(pendingEvents_);
        for (const PlatformEvent& event : events) {
            eventCallback_(event);
        }
    } else {
        pendingEvents_.clear();
    }
}

bool Win32Window::shouldClose() const {
    return shouldClose_;
}

int Win32Window::getWidth() const {
    return clientWidth_;
}

int Win32Window::getHeight() const {
    return clientHeight_;
}

float Win32Window::getDpiScale() const {
    return dpiScale_;
}

void Win32Window::setCursor(CursorShape cursor) {
    if (currentCursor_ == cursor) {
        return;
    }
    currentCursor_ = cursor;

    LPCWSTR cursorId = IDC_ARROW;
    switch (cursor) {
    case CursorShape::Default:
        cursorId = IDC_ARROW;
        break;
    case CursorShape::Pointer:
        cursorId = IDC_HAND;
        break;
    case CursorShape::RowResize:
        cursorId = IDC_SIZENS;
        break;
    case CursorShape::TextBeam:
        cursorId = IDC_IBEAM;
        break;
    }
    SetCursor(LoadCursorW(nullptr, cursorId));
}

void Win32Window::setTitle(const std::string& title) {
    if (!hwnd_) {
        return;
    }
    const std::wstring wideTitle = utf8ToWide(title);
    SetWindowTextW(hwnd_, wideTitle.c_str());
}

void Win32Window::setMinSize(int minWidth, int minHeight) {
    minWidth_ = std::max(0, minWidth);
    minHeight_ = std::max(0, minHeight);
}

void Win32Window::setTitleBarHeight(int height) {
    titleBarHeight_ = std::max(0, height);
}

void Win32Window::showWindow() {
    if (!hwnd_) {
        return;
    }
    ShowWindow(hwnd_, IsIconic(hwnd_) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(hwnd_);
}

void Win32Window::hideWindow() {
    if (!hwnd_) {
        return;
    }
    ShowWindow(hwnd_, SW_HIDE);
}

void Win32Window::minimizeWindow() {
    if (!hwnd_) {
        return;
    }
    ShowWindow(hwnd_, SW_MINIMIZE);
}

void Win32Window::toggleMaximizeWindow() {
    if (!hwnd_) {
        return;
    }
    ShowWindow(hwnd_, IsZoomed(hwnd_) ? SW_RESTORE : SW_MAXIMIZE);
}

void Win32Window::setTrayMenu(const std::string& tooltip, const std::vector<TrayMenuItem>& items) {
    trayMenuItems_ = items;
    if (!hwnd_) {
        return;
    }

    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(NOTIFYICONDATAW);
    data.hWnd = hwnd_;
    data.uID = kTrayIconId;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = kTrayIconMessage;
    data.hIcon = LoadIconW(nullptr, IDI_APPLICATION);

    const std::wstring wideTip = utf8ToWide(tooltip);
    const std::size_t maxChars = (sizeof(data.szTip) / sizeof(data.szTip[0])) - 1;
    const std::size_t copyLen = std::min(wideTip.size(), maxChars);
    std::memcpy(data.szTip, wideTip.data(), copyLen * sizeof(wchar_t));
    data.szTip[copyLen] = L'\0';

    if (!trayIconAdded_) {
        if (Shell_NotifyIconW(NIM_ADD, &data)) {
            trayIconAdded_ = true;
        }
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }
}

void Win32Window::removeTrayIcon() {
    if (!trayIconAdded_ || !hwnd_) {
        return;
    }
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(NOTIFYICONDATAW);
    data.hWnd = hwnd_;
    data.uID = kTrayIconId;
    Shell_NotifyIconW(NIM_DELETE, &data);
    trayIconAdded_ = false;
}

void Win32Window::presentBuffer(const PixelBuffer& buffer) {
    if (!hwnd_ || !windowDc_ || !memoryDc_ || buffer.isEmpty()) {
        return;
    }

    if (clientWidth_ <= 0 || clientHeight_ <= 0) {
        return;
    }

    if (dibWidth_ != clientWidth_ || dibHeight_ != clientHeight_) {
        createOrResizeDibSection(clientWidth_, clientHeight_);
    }

    if (!dibPixels_) {
        return;
    }

    const int copyWidth = std::min(buffer.width, dibWidth_);
    const int copyHeight = std::min(buffer.height, dibHeight_);
    const std::size_t copyBytesPerRow = static_cast<std::size_t>(copyWidth) * sizeof(std::uint32_t);
    const std::size_t srcStrideBytes = buffer.strideBytes();
    const std::size_t dstStrideBytes = static_cast<std::size_t>(dibWidth_) * sizeof(std::uint32_t);

    if (copyWidth == dibWidth_ && srcStrideBytes == dstStrideBytes && copyHeight == buffer.height) {
        std::memcpy(dibPixels_, buffer.rawBytes(), dstStrideBytes * static_cast<std::size_t>(copyHeight));
    } else {
        for (int y = 0; y < copyHeight; ++y) {
            std::memcpy(
                dibPixels_ + static_cast<std::size_t>(y) * dstStrideBytes,
                buffer.rawBytes() + static_cast<std::size_t>(y) * srcStrideBytes,
                copyBytesPerRow);
        }
    }

    BitBlt(windowDc_, 0, 0, copyWidth, copyHeight, memoryDc_, 0, 0, SRCCOPY);
}

void Win32Window::waitForNextFrame(
    std::chrono::steady_clock::time_point frameStart,
    std::chrono::nanoseconds targetFrameDuration) {
    const auto elapsed = std::chrono::steady_clock::now() - frameStart;
    const auto remaining = targetFrameDuration - elapsed;
    if (remaining <= std::chrono::nanoseconds::zero()) {
        return;
    }

    if (frameTimer_) {
        LARGE_INTEGER dueTime{};
        // Negative value = relative interval in 100-nanosecond units.
        dueTime.QuadPart = -static_cast<LONGLONG>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(remaining).count() / 100);
        if (dueTime.QuadPart < 0 && SetWaitableTimer(frameTimer_, &dueTime, 0, nullptr, nullptr, FALSE)) {
            WaitForSingleObject(frameTimer_, INFINITE);
            return;
        }
    }

    std::this_thread::sleep_for(remaining);
}

LRESULT CALLBACK Win32Window::windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    Win32Window* self = nullptr;

    if (msg == WM_NCCREATE) {
        const auto* createStruct = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<Win32Window*>(createStruct->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->hwnd_ = hwnd;
    } else {
        self = reinterpret_cast<Win32Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT Win32Window::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_SIZE:
        clientWidth_ = static_cast<int>(LOWORD(lParam));
        clientHeight_ = static_cast<int>(HIWORD(lParam));
        pendingEvents_.push_back(PlatformEvent{
            EventType::Resize, clientWidth_, clientHeight_, 0, 0, 0.0f, MouseButton::Left});
        return 0;

    case WM_NCCALCSIZE:
        if (noFrame_ && wParam == TRUE) {
            return 0;
        }
        return DefWindowProcW(hwnd_, msg, wParam, lParam);

    case WM_NCHITTEST:
        if (noFrame_) {
            return handleNonClientHitTest(lParam);
        }
        return DefWindowProcW(hwnd_, msg, wParam, lParam);

    case WM_GETMINMAXINFO: {
        if (minWidth_ > 0 || minHeight_ > 0) {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            RECT minRect{0, 0, minWidth_, minHeight_};
            if (!noFrame_ && hwnd_) {
                const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd_, GWL_STYLE));
                AdjustWindowRectEx(&minRect, style, FALSE, 0);
            }
            if (minWidth_ > 0) {
                info->ptMinTrackSize.x = minRect.right - minRect.left;
            }
            if (minHeight_ > 0) {
                info->ptMinTrackSize.y = minRect.bottom - minRect.top;
            }
            return 0;
        }
        return DefWindowProcW(hwnd_, msg, wParam, lParam);
    }

    case kTrayIconMessage:
        handleTrayIconMessage(lParam);
        return 0;

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            LPCWSTR cursorId = IDC_ARROW;
            switch (currentCursor_) {
            case CursorShape::Default:
                cursorId = IDC_ARROW;
                break;
            case CursorShape::Pointer:
                cursorId = IDC_HAND;
                break;
            case CursorShape::RowResize:
                cursorId = IDC_SIZENS;
                break;
            case CursorShape::TextBeam:
                cursorId = IDC_IBEAM;
                break;
            }
            SetCursor(LoadCursorW(nullptr, cursorId));
            return TRUE;
        }
        return DefWindowProcW(hwnd_, msg, wParam, lParam);

    case WM_CAPTURECHANGED:
        captureCount_ = 0;
        return 0;

    case WM_DPICHANGED: {
        const UINT newDpi = HIWORD(wParam);
        if (newDpi > 0) {
            dpiScale_ = static_cast<float>(newDpi) / 96.0f;
        }
        return 0;
    }

    case WM_MOUSEMOVE:
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseMove, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Left});
        return 0;

    case WM_LBUTTONDOWN:
        if (captureCount_++ == 0) {
            SetCapture(hwnd_);
        }
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseDown, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Left});
        return 0;

    case WM_LBUTTONUP:
        if (captureCount_ > 0 && --captureCount_ == 0) {
            ReleaseCapture();
        }
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseUp, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Left});
        return 0;

    case WM_RBUTTONDOWN:
        if (captureCount_++ == 0) {
            SetCapture(hwnd_);
        }
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseDown, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Right});
        return 0;

    case WM_RBUTTONUP:
        if (captureCount_ > 0 && --captureCount_ == 0) {
            ReleaseCapture();
        }
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseUp, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Right});
        return 0;

    case WM_MBUTTONDOWN:
        if (captureCount_++ == 0) {
            SetCapture(hwnd_);
        }
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseDown, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Middle});
        return 0;

    case WM_MBUTTONUP:
        if (captureCount_ > 0 && --captureCount_ == 0) {
            ReleaseCapture();
        }
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseUp, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Middle});
        return 0;

    case WM_LBUTTONDBLCLK:
        pendingEvents_.push_back(PlatformEvent{
            EventType::DoubleClick, 0, 0, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam), 0.0f, MouseButton::Left});
        return 0;

    case WM_MOUSEWHEEL: {
        POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
        ScreenToClient(hwnd_, &point);
        const float deltaY =
            static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / static_cast<float>(WHEEL_DELTA);
        pendingEvents_.push_back(PlatformEvent{
            EventType::MouseWheel, 0, 0, point.x, point.y, deltaY, MouseButton::Left});
        return 0;
    }

    case WM_KEYDOWN: {
        PlatformEvent ev{};
        ev.type = EventType::KeyDown;
        ev.key = mapVirtualKey(wParam);
        pendingEvents_.push_back(std::move(ev));
        return 0;
    }

    case WM_KEYUP: {
        PlatformEvent ev{};
        ev.type = EventType::KeyUp;
        ev.key = mapVirtualKey(wParam);
        pendingEvents_.push_back(std::move(ev));
        return 0;
    }

    case WM_CHAR: {
        const wchar_t ch = static_cast<wchar_t>(wParam);
        if (ch >= 0xD800 && ch <= 0xDBFF) {
            pendingHighSurrogate_ = ch;
            return 0;
        }
        std::string utf8;
        if (ch >= 0xDC00 && ch <= 0xDFFF && pendingHighSurrogate_ != 0) {
            const wchar_t pair[2] = {pendingHighSurrogate_, ch};
            pendingHighSurrogate_ = 0;
            utf8 = wideToUtf8(pair, 2);
        } else {
            pendingHighSurrogate_ = 0;
            if (ch < 0x20 || ch == 0x7F) {
                return 0;
            }
            utf8 = wideToUtf8(&ch, 1);
        }
        if (!utf8.empty()) {
            PlatformEvent ev{};
            ev.type = EventType::TextInput;
            ev.text = std::move(utf8);
            pendingEvents_.push_back(std::move(ev));
        }
        return 0;
    }

    case WM_ERASEBKGND:
        // Avoid background flicker; the entire client area is overwritten by BitBlt.
        return 1;

    case WM_PAINT: {
        PAINTSTRUCT paintStruct{};
        BeginPaint(hwnd_, &paintStruct);
        EndPaint(hwnd_, &paintStruct);
        return 0;
    }

    case WM_CLOSE:
        shouldClose_ = true;
        return 0;

    case WM_DESTROY:
        shouldClose_ = true;
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProcW(hwnd_, msg, wParam, lParam);
    }
}

void Win32Window::createOrResizeDibSection(int width, int height) {
    if (width <= 0 || height <= 0 || !memoryDc_) {
        return;
    }

    if (dibBitmap_ && width == dibWidth_ && height == dibHeight_) {
        return;
    }

    releaseDibSection();

    BITMAPINFO bitmapInfo{};
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = width;
    // Negative height selects a top-down DIB so row 0 is at the top edge.
    bitmapInfo.bmiHeader.biHeight = -height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    void* rawBits = nullptr;
    dibBitmap_ = CreateDIBSection(memoryDc_, &bitmapInfo, DIB_RGB_COLORS, &rawBits, nullptr, 0);
    if (!dibBitmap_ || !rawBits) {
        releaseDibSection();
        throw std::runtime_error("Failed to create Win32 DIB section.");
    }

    dibPixels_ = static_cast<std::uint8_t*>(rawBits);
    previousBitmap_ = SelectObject(memoryDc_, dibBitmap_);
    dibWidth_ = width;
    dibHeight_ = height;
}

void Win32Window::releaseDibSection() {
    if (memoryDc_ && previousBitmap_) {
        SelectObject(memoryDc_, previousBitmap_);
        previousBitmap_ = nullptr;
    }
    if (dibBitmap_) {
        DeleteObject(dibBitmap_);
        dibBitmap_ = nullptr;
    }
    dibPixels_ = nullptr;
    dibWidth_ = 0;
    dibHeight_ = 0;
}

LRESULT Win32Window::handleNonClientHitTest(LPARAM lParam) const {
    POINT screenPt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
    POINT clientPt = screenPt;
    ScreenToClient(hwnd_, &clientPt);

    if (!IsZoomed(hwnd_)) {
        const int b = resizeBorderWidth_;
        const bool onLeft = clientPt.x >= 0 && clientPt.x < b;
        const bool onRight = clientPt.x >= clientWidth_ - b && clientPt.x <= clientWidth_;
        const bool onTop = clientPt.y >= 0 && clientPt.y < b;
        const bool onBottom = clientPt.y >= clientHeight_ - b && clientPt.y <= clientHeight_;

        if (onTop && onLeft) return HTTOPLEFT;
        if (onTop && onRight) return HTTOPRIGHT;
        if (onBottom && onLeft) return HTBOTTOMLEFT;
        if (onBottom && onRight) return HTBOTTOMRIGHT;
        if (onLeft) return HTLEFT;
        if (onRight) return HTRIGHT;
        if (onTop) return HTTOP;
        if (onBottom) return HTBOTTOM;
    }

    if (titleBarHeight_ > 0 && clientPt.y >= 0 && clientPt.y < titleBarHeight_) {
        return HTCAPTION;
    }

    return HTCLIENT;
}

void Win32Window::handleTrayIconMessage(LPARAM lParam) {
    const UINT subMsg = LOWORD(lParam);
    if (subMsg == WM_RBUTTONUP || subMsg == WM_CONTEXTMENU) {
        showTrayContextMenu();
    } else if (subMsg == WM_LBUTTONUP || subMsg == WM_LBUTTONDBLCLK) {
        PlatformEvent ev{};
        ev.type = EventType::TrayActivate;
        pendingEvents_.push_back(std::move(ev));
    }
}

void Win32Window::showTrayContextMenu() {
    if (trayMenuItems_.empty() || !hwnd_) {
        return;
    }

    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }

    for (const TrayMenuItem& item : trayMenuItems_) {
        if (item.isSeparator) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        } else {
            const std::wstring wideLabel = utf8ToWide(item.label);
            AppendMenuW(menu, MF_STRING, static_cast<UINT_PTR>(item.id), wideLabel.c_str());
        }
    }

    POINT cursorPt{};
    GetCursorPos(&cursorPt);
    // Required by Win32 so clicking outside the popup menu dismisses it reliably.
    SetForegroundWindow(hwnd_);
    const UINT chosen = TrackPopupMenu(
        menu,
        TPM_RIGHTBUTTON | TPM_NONOTIFY | TPM_RETURNCMD,
        cursorPt.x,
        cursorPt.y,
        0,
        hwnd_,
        nullptr);
    PostMessageW(hwnd_, WM_NULL, 0, 0);
    DestroyMenu(menu);

    if (chosen != 0) {
        PlatformEvent ev{};
        ev.type = EventType::TrayMenuItem;
        ev.menuItemId = static_cast<std::uint32_t>(chosen);
        pendingEvents_.push_back(std::move(ev));
    }
}

std::unique_ptr<IPlatformWindow> createPlatformWindow(const WindowConfig& config) {
    return std::make_unique<Win32Window>(config);
}

} // namespace Brute
