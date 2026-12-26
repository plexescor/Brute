#include <Brute/Application.hpp>
#include <Brute/lua/FileWatcher.hpp>
#include <Brute/lua/UiRuntime.hpp>
#include <Brute/render/CPUBackend.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/TextRenderer.hpp>
#include <Brute/widget/Popup.hpp>
#include <Brute/widget/Widget.hpp>

#include <algorithm>
#include <chrono>
#include <exception>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

namespace Brute {

namespace {

bool loadFonts(GlyphCache& glyphCache, const std::vector<ApplicationFontWeight>& configuredFonts) {
    if (!configuredFonts.empty()) {
        int loaded = 0;
        for (const auto& entry : configuredFonts) {
            if (glyphCache.loadFontFile(entry.path, entry.weight)) {
                ++loaded;
            }
        }
        return loaded > 0;
    }

    const ApplicationFontWeight defaultWeights[] = {
        {400, "C:\\Windows\\Fonts\\segoeui.ttf"},
        {600, "C:\\Windows\\Fonts\\seguisb.ttf"},
        {700, "C:\\Windows\\Fonts\\segoeuib.ttf"},
        {800, "C:\\Windows\\Fonts\\seguibl.ttf"},
    };

    int loadedCount = 0;
    for (const auto& entry : defaultWeights) {
        if (glyphCache.loadFontFile(entry.path, entry.weight)) {
            ++loadedCount;
        }
    }
    if (loadedCount > 0) {
        return true;
    }

    const char* fallbacks[] = {
        "C:\\Windows\\Fonts\\arial.ttf",
        "C:\\Windows\\Fonts\\consola.ttf",
    };
    for (const char* path : fallbacks) {
        if (glyphCache.loadFontFile(path, 400)) {
            return true;
        }
    }
    return false;
}

void tickSubtree(Widget& widget, float deltaSeconds) {
    if (!widget.isVisible()) {
        return;
    }
    widget.onTick(deltaSeconds);
    for (const auto& child : widget.getChildren()) {
        tickSubtree(*child, deltaSeconds);
    }
}

void collectFocusableWidgets(Widget& widget, std::vector<Widget*>& out) {
    if (!widget.isVisible()) {
        return;
    }
    if (widget.isFocusable()) {
        out.push_back(&widget);
    }
    for (const auto& child : widget.getChildren()) {
        collectFocusableWidgets(*child, out);
    }
}

void collectVisiblePopups(Widget& widget, std::vector<Popup*>& out) {
    if (!widget.isVisible()) {
        return;
    }
    if (auto* popup = dynamic_cast<Popup*>(&widget)) {
        out.push_back(popup);
    }
    for (const auto& child : widget.getChildren()) {
        collectVisiblePopups(*child, out);
    }
}

bool isDescendantOrSelf(const Widget* ancestor, const Widget* target) {
    const Widget* current = target;
    while (current) {
        if (current == ancestor) {
            return true;
        }
        current = current->getParent();
    }
    return false;
}

Rect computeTooltipRect(
    GlyphCache& glyphCache,
    const std::string& text,
    int mouseX,
    int mouseY,
    int viewWidth,
    int viewHeight) {
    if (text.empty()) {
        return {};
    }
    const TextSize ts = measureText(glyphCache, text, 13, 400);
    const int w = ts.width + 16;
    const int h = ts.height + 10;
    int x = mouseX + 12;
    int y = mouseY + 18;
    if (x + w > viewWidth - 4) {
        x = std::max(4, viewWidth - w - 4);
    }
    if (y + h > viewHeight - 4) {
        y = std::max(4, mouseY - h - 8);
    }
    return {x, y, w, h};
}

} // namespace

struct Application::Impl {
    ApplicationConfig config;
    UiRuntime uiRuntime;
    std::unique_ptr<IPlatformWindow> window;
    TrayMenuCallback trayMenuCallback;
    bool quitRequested = false;

    explicit Impl(ApplicationConfig cfg) : config(std::move(cfg)) {}
};

Application::Application(ApplicationConfig config)
    : impl_(std::make_unique<Impl>(std::move(config))) {}

Application::~Application() = default;

void Application::registerFunction(std::string name, ScriptFunction callback, ScriptFunctionMeta meta) {
    impl_->uiRuntime.registerFunction(std::move(name), std::move(callback), std::move(meta));
}

void Application::registerFunction(
    std::string tableName,
    std::string name,
    ScriptFunction callback,
    ScriptFunctionMeta meta) {
    impl_->uiRuntime.registerFunction(std::move(tableName), std::move(name), std::move(callback), std::move(meta));
}

void Application::registerValue(std::string name, ScriptValue value, std::string description) {
    impl_->uiRuntime.registerValue(std::move(name), std::move(value), std::move(description));
}

void Application::registerValue(
    std::string tableName,
    std::string name,
    ScriptValue value,
    std::string description) {
    impl_->uiRuntime.registerValue(std::move(tableName), std::move(name), std::move(value), std::move(description));
}

void Application::addModulePath(std::string directoryPath) {
    impl_->uiRuntime.addModulePath(std::move(directoryPath));
}

bool Application::writeLuaTypeStubs(const std::string& outputPath) const {
    return impl_->uiRuntime.writeLuaTypeStubs(outputPath);
}

void Application::setTrayMenuCallback(TrayMenuCallback callback) {
    impl_->trayMenuCallback = std::move(callback);
}

void Application::setTitle(const std::string& title) {
    impl_->config.window.title = title;
    if (impl_->window) {
        impl_->window->setTitle(title);
    }
}

void Application::quit() {
    impl_->quitRequested = true;
}

UiRuntime& Application::getUiRuntime() {
    return impl_->uiRuntime;
}

IPlatformWindow* Application::getWindow() {
    return impl_->window.get();
}

int Application::run() {
    try {
        const std::filesystem::path uiDir = std::filesystem::path(impl_->config.uiScriptPath).parent_path();
        if (!uiDir.empty()) {
            impl_->uiRuntime.addModulePath(uiDir.string());
        }

        if (!impl_->config.typeStubsOutputPath.empty()) {
            impl_->uiRuntime.writeLuaTypeStubs(impl_->config.typeStubsOutputPath);
        }

        Widget* hoveredWidget = nullptr;
        Widget* pressedWidget = nullptr;
        Widget* focusedWidget = nullptr;
        float tooltipHoverSeconds = 0.0f;
        int lastMouseX = 0;
        int lastMouseY = 0;
        std::string activeTooltipText;
        Rect activeTooltipRect;

        auto setFocus = [&](Widget* nextFocus) {
            if (focusedWidget == nextFocus) {
                return;
            }
            if (focusedWidget) {
                focusedWidget->onFocusLost();
            }
            focusedWidget = nextFocus;
            if (focusedWidget) {
                focusedWidget->onFocusGained();
            }
        };

        auto clearTooltip = [&](Widget* root) {
            if (!activeTooltipText.empty() && root && !activeTooltipRect.isEmpty()) {
                root->markPaintDirtyRect(activeTooltipRect);
            }
            activeTooltipText.clear();
            activeTooltipRect = {};
            tooltipHoverSeconds = 0.0f;
        };

        impl_->uiRuntime.setBeforeTeardownCallback([&]() {
            hoveredWidget = nullptr;
            pressedWidget = nullptr;
            focusedWidget = nullptr;
            activeTooltipText.clear();
            activeTooltipRect = {};
            tooltipHoverSeconds = 0.0f;
        });

        if (!impl_->uiRuntime.loadFile(impl_->config.uiScriptPath)) {
            std::cerr << "Fatal: Failed to load UI script '" << impl_->config.uiScriptPath << "'." << std::endl;
            return 1;
        }

        GlyphCache glyphCache;
        if (!loadFonts(glyphCache, impl_->config.fonts)) {
            std::cerr << "Fatal: Could not load a TrueType font." << std::endl;
            return 1;
        }

        impl_->window = createPlatformWindow(impl_->config.window);
        if (!impl_->config.trayMenuItems.empty()) {
            const std::string tip = impl_->config.trayTooltip.empty()
                                        ? impl_->config.window.title
                                        : impl_->config.trayTooltip;
            impl_->window->setTrayMenu(tip, impl_->config.trayMenuItems);
        }

        std::unique_ptr<IRenderBackend> renderer =
            std::make_unique<CPUBackend>(impl_->window->getWidth(), impl_->window->getHeight());

        impl_->window->setEventCallback([&](const PlatformEvent& event) {
            Widget* root = impl_->uiRuntime.getRoot();
            if (!root) {
                return;
            }

            switch (event.type) {
            case EventType::Resize:
                if (event.width > 0 && event.height > 0 &&
                    (event.width != renderer->getWidth() || event.height != renderer->getHeight())) {
                    renderer->resize(event.width, event.height);
                    root->markLayoutDirty();
                    root->markPaintDirty();
                }
                break;

            case EventType::MouseMove: {
                lastMouseX = event.x;
                lastMouseY = event.y;
                if (pressedWidget) {
                    pressedWidget->onMouseMove(event.x, event.y);
                }
                Widget* hit = root->hitTest(event.x, event.y);
                if (hit != hoveredWidget) {
                    clearTooltip(root);
                    if (hoveredWidget) {
                        hoveredWidget->onMouseLeave();
                    }
                    hoveredWidget = hit;
                    if (hoveredWidget) {
                        hoveredWidget->onMouseEnter();
                    }
                }
                if (!pressedWidget && hoveredWidget) {
                    hoveredWidget->onMouseMove(event.x, event.y);
                }
                Widget* cursorWidget = pressedWidget ? pressedWidget : hoveredWidget;
                impl_->window->setCursor(cursorWidget ? cursorWidget->getCursor() : CursorShape::Default);
                break;
            }

            case EventType::MouseDown: {
                clearTooltip(root);
                Widget* hit = root->hitTest(event.x, event.y);

                std::vector<Popup*> openPopups;
                collectVisiblePopups(*root, openPopups);
                for (Popup* popup : openPopups) {
                    if (popup->getDismissOnOutsideClick() && !isDescendantOrSelf(popup, hit)) {
                        popup->dismiss();
                    }
                }

                hit = root->hitTest(event.x, event.y);
                setFocus((hit && hit->isFocusable()) ? hit : nullptr);

                pressedWidget = hit;
                if (pressedWidget) {
                    pressedWidget->onMouseDown(event.x, event.y, event.button);
                }
                break;
            }

            case EventType::MouseUp:
                if (pressedWidget) {
                    pressedWidget->onMouseUp(event.x, event.y, event.button);
                    pressedWidget = nullptr;
                }
                impl_->window->setCursor(hoveredWidget ? hoveredWidget->getCursor() : CursorShape::Default);
                break;

            case EventType::DoubleClick:
                if (Widget* hit = root->hitTest(event.x, event.y)) {
                    hit->onDoubleClick(event.x, event.y, event.button);
                }
                break;

            case EventType::MouseWheel: {
                clearTooltip(root);
                Widget* current = root->hitTest(event.x, event.y);
                while (current) {
                    if (current->onMouseWheel(event.x, event.y, event.scrollDeltaY)) {
                        break;
                    }
                    current = current->getParent();
                }
                break;
            }

            case EventType::KeyDown: {
                if (event.key == KeyCode::Escape) {
                    std::vector<Popup*> openPopups;
                    collectVisiblePopups(*root, openPopups);
                    if (!openPopups.empty()) {
                        for (Popup* popup : openPopups) {
                            popup->dismiss();
                        }
                    } else {
                        setFocus(nullptr);
                    }
                    break;
                }
                if (event.key == KeyCode::Tab) {
                    std::vector<Widget*> focusables;
                    collectFocusableWidgets(*root, focusables);
                    if (!focusables.empty()) {
                        auto it = std::find(focusables.begin(), focusables.end(), focusedWidget);
                        if (it == focusables.end() || (it + 1) == focusables.end()) {
                            setFocus(focusables.front());
                        } else {
                            setFocus(*(it + 1));
                        }
                    }
                    break;
                }
                if (focusedWidget) {
                    focusedWidget->onKeyDown(event.key);
                }
                break;
            }

            case EventType::KeyUp:
                break;

            case EventType::TextInput:
                if (focusedWidget && !event.text.empty()) {
                    focusedWidget->onTextInput(event.text);
                }
                break;

            case EventType::TrayActivate:
                impl_->window->showWindow();
                break;

            case EventType::TrayMenuItem:
                if (impl_->trayMenuCallback) {
                    impl_->trayMenuCallback(event.menuItemId);
                }
                break;
            }
        });

        FileWatcher watcher;
        if (impl_->config.enableHotReload) {
            watcher.watch(impl_->config.uiScriptPath);
        }

        const int fps = std::max(1, impl_->config.targetFramesPerSecond);
        const auto targetFrameTime = std::chrono::microseconds(1000000 / fps);
        int frameNumber = 0;
        auto lastFrameTime = std::chrono::steady_clock::now();

        while (!impl_->window->shouldClose() && !impl_->quitRequested) {
            const auto frameStart = std::chrono::steady_clock::now();
            const float deltaSeconds = std::clamp(
                std::chrono::duration<float>(frameStart - lastFrameTime).count(), 0.0f, 0.1f);
            lastFrameTime = frameStart;

            impl_->window->pollEvents();

            if (impl_->config.enableHotReload && watcher.pollChanged()) {
                std::cout << "[HotReload] Detected change in '" << impl_->config.uiScriptPath << "' - reloading..." << std::endl;
                if (impl_->uiRuntime.reload()) {
                    std::cout << "[HotReload] Reload succeeded." << std::endl;
                } else {
                    std::cout << "[HotReload] Reload failed - keeping previous UI tree." << std::endl;
                }
            }

            const bool isAnimating = impl_->uiRuntime.updateAnimations(deltaSeconds);

            ++frameNumber;
            if (Widget* root = impl_->uiRuntime.getRoot()) {
                tickSubtree(*root, deltaSeconds);

                if (hoveredWidget && !hoveredWidget->getTooltip().empty() && !pressedWidget) {
                    tooltipHoverSeconds += deltaSeconds;
                    if (tooltipHoverSeconds >= impl_->config.tooltipDelaySeconds && activeTooltipText.empty()) {
                        activeTooltipText = hoveredWidget->getTooltip();
                        activeTooltipRect = computeTooltipRect(
                            glyphCache,
                            activeTooltipText,
                            lastMouseX,
                            lastMouseY,
                            renderer->getWidth(),
                            renderer->getHeight());
                        root->markPaintDirtyRect(activeTooltipRect);
                    }
                } else if (!activeTooltipText.empty()) {
                    clearTooltip(root);
                }

                const int viewWidth = renderer->getWidth();
                const int viewHeight = renderer->getHeight();
                if (viewWidth > 0 && viewHeight > 0) {
                    const bool didLayout = root->isLayoutDirty();
                    if (didLayout) {
                        root->measure(glyphCache);
                        root->layout({0, 0, viewWidth, viewHeight}, glyphCache);
                        root->clearLayoutDirtyRecursive();
                    }

                    std::vector<Rect> dirtyRects;
                    root->collectPaintDirtyRects(dirtyRects);
                    if (!dirtyRects.empty()) {
                        const Rect viewport{0, 0, viewWidth, viewHeight};
                        for (const Rect& rawRect : dirtyRects) {
                            const Rect clipped = intersectRect(rawRect, viewport);
                            if (clipped.isEmpty()) {
                                continue;
                            }
                            renderer->setClipRect(clipped);
                            root->paintClipped(*renderer, glyphCache, clipped);
                        }
                        renderer->clearClipRect();

                        if (!activeTooltipText.empty() && !activeTooltipRect.isEmpty()) {
                            renderer->fillRoundedRect(activeTooltipRect, 5.0f, 0xF0181C24u, 1.0f, 0xFF4B5563u);
                            drawText(
                                *renderer,
                                glyphCache,
                                activeTooltipText,
                                activeTooltipRect.x + 8,
                                activeTooltipRect.y + 5,
                                13,
                                0xFFF3F4F6u,
                                400);
                        }

                        renderer->present(*impl_->window);

                        if (impl_->config.logFrames && (!isAnimating || didLayout || (frameNumber % 10 == 0))) {
                            std::cout << "[Frame " << frameNumber << "] "
                                      << (didLayout ? "LAYOUT+PAINT" : "PAINT-ONLY")
                                      << " rects=" << dirtyRects.size() << '\n';
                        }
                    }
                }
            }

            impl_->window->waitForNextFrame(frameStart, targetFrameTime);
        }

        impl_->uiRuntime.unload();
        impl_->window.reset();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "Fatal error: " << ex.what() << std::endl;
        return 1;
    }
}

} // namespace Brute
