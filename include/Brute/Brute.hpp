#pragma once

// Convenience umbrella header for embedding Brute applications.
#include <Brute/Export.hpp>
#include <Brute/Version.hpp>
#include <Brute/Application.hpp>

#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/platform/PlatformWindow.hpp>

#include <Brute/render/Types.hpp>
#include <Brute/render/IRenderBackend.hpp>
#include <Brute/render/CPUBackend.hpp>
#include <Brute/render/GlyphCache.hpp>
#include <Brute/render/ImageCache.hpp>
#include <Brute/render/TextRenderer.hpp>

#include <Brute/widget/Widget.hpp>
#include <Brute/widget/LayoutTypes.hpp>
#include <Brute/widget/Animation.hpp>
#include <Brute/widget/WindowWidget.hpp>
#include <Brute/widget/Panel.hpp>
#include <Brute/widget/ScrollContainer.hpp>
#include <Brute/widget/VerticalBox.hpp>
#include <Brute/widget/HorizontalBox.hpp>
#include <Brute/widget/TextWidget.hpp>
#include <Brute/widget/Button.hpp>
#include <Brute/widget/ImageWidget.hpp>
#include <Brute/widget/ListWidget.hpp>
#include <Brute/widget/TextInput.hpp>
#include <Brute/widget/TextArea.hpp>
#include <Brute/widget/ToggleSwitch.hpp>
#include <Brute/widget/Slider.hpp>
#include <Brute/widget/ResizeHandle.hpp>
#include <Brute/widget/Popup.hpp>
#include <Brute/widget/ProgressBar.hpp>
#include <Brute/widget/TimelineCanvas.hpp>

#include <Brute/lua/ScriptValue.hpp>
#include <Brute/lua/UiRuntime.hpp>
#include <Brute/lua/FileWatcher.hpp>
