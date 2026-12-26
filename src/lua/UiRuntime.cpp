#include <Brute/lua/UiRuntime.hpp>
#include <Brute/platform/PixelBuffer.hpp>
#include <Brute/render/ImageCache.hpp>
#include <Brute/widget/Animation.hpp>
#include <Brute/widget/Button.hpp>
#include <Brute/widget/HorizontalBox.hpp>
#include <Brute/widget/ImageWidget.hpp>
#include <Brute/widget/ListWidget.hpp>
#include <Brute/widget/Panel.hpp>
#include <Brute/widget/Popup.hpp>
#include <Brute/widget/ProgressBar.hpp>
#include <Brute/widget/ResizeHandle.hpp>
#include <Brute/widget/ScrollContainer.hpp>
#include <Brute/widget/Slider.hpp>
#include <Brute/widget/TextArea.hpp>
#include <Brute/widget/TextInput.hpp>
#include <Brute/widget/TextWidget.hpp>
#include <Brute/widget/TimelineCanvas.hpp>
#include <Brute/widget/ToggleSwitch.hpp>
#include <Brute/widget/VerticalBox.hpp>
#include <Brute/widget/Widget.hpp>
#include <Brute/widget/WindowWidget.hpp>

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <vector>

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wshadow"
#endif

#include <sol/sol.hpp>

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace Brute {

namespace {

std::uint8_t clampByte(int value) {
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return static_cast<std::uint8_t>(value);
}

bool parseHexByte(char hi, char lo, std::uint8_t& out) {
    auto hexDigit = [](char c) -> int {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower >= 'a' && lower <= 'f') {
            return 10 + (lower - 'a');
        }
        return -1;
    };

    const int h = hexDigit(hi);
    const int l = hexDigit(lo);
    if (h < 0 || l < 0) {
        return false;
    }
    out = static_cast<std::uint8_t>((h << 4) | l);
    return true;
}

bool parseColorObject(const sol::object& obj, std::uint32_t& outBgra, std::string& outError) {
    if (obj.is<std::uint32_t>()) {
        outBgra = obj.as<std::uint32_t>();
        return true;
    }

    if (obj.get_type() == sol::type::string) {
        const std::string str = obj.as<std::string>();
        if (str.empty() || str[0] != '#' || (str.size() != 7 && str.size() != 9)) {
            outError = "Invalid color string '" + str + "'. Expected '#RRGGBB' or '#RRGGBBAA'.";
            return false;
        }

        std::uint8_t r = 0;
        std::uint8_t g = 0;
        std::uint8_t b = 0;
        std::uint8_t a = 255;
        if (!parseHexByte(str[1], str[2], r) ||
            !parseHexByte(str[3], str[4], g) ||
            !parseHexByte(str[5], str[6], b)) {
            outError = "Invalid hex digits in color string '" + str + "'.";
            return false;
        }
        if (str.size() == 9 && !parseHexByte(str[7], str[8], a)) {
            outError = "Invalid alpha hex digits in color string '" + str + "'.";
            return false;
        }

        outBgra = packBgra(r, g, b, a);
        return true;
    }

    outError = "Color must be a '#RRGGBB'/'#RRGGBBAA' string or value returned by ui.rgb/ui.rgba.";
    return false;
}

void logLuaError(const std::string& message) {
    std::cerr << "[Brute Lua Error] " << message << std::endl;
}

ScriptValue luaObjectToScriptValue(const sol::object& obj, int depth = 0) {
    if (depth > 16 || !obj.valid() || obj.get_type() == sol::type::nil || obj.get_type() == sol::type::none) {
        return ScriptValue{};
    }

    switch (obj.get_type()) {
    case sol::type::boolean:
        return ScriptValue(obj.as<bool>());
    case sol::type::number: {
        const double num = obj.as<double>();
        if (obj.is<std::int64_t>() && static_cast<double>(obj.as<std::int64_t>()) == num) {
            return ScriptValue(obj.as<std::int64_t>());
        }
        return ScriptValue(num);
    }
    case sol::type::string:
        return ScriptValue(obj.as<std::string>());
    case sol::type::table: {
        const sol::table tbl = obj.as<sol::table>();
        std::size_t totalKeys = 0;
        std::size_t arrayKeys = 0;
        for (const auto& kv : tbl) {
            ++totalKeys;
            if (kv.first.get_type() == sol::type::number) {
                const double k = kv.first.as<double>();
                if (k >= 1.0 && k == static_cast<double>(static_cast<std::size_t>(k))) {
                    ++arrayKeys;
                }
            }
        }
        if (totalKeys > 0 && arrayKeys == totalKeys && tbl.size() == totalKeys) {
            ScriptArray arr;
            arr.reserve(totalKeys);
            for (std::size_t i = 1; i <= totalKeys; ++i) {
                arr.push_back(luaObjectToScriptValue(tbl[i], depth + 1));
            }
            return ScriptValue(std::move(arr));
        }
        ScriptMap map;
        for (const auto& kv : tbl) {
            if (kv.first.get_type() == sol::type::string) {
                map.emplace(kv.first.as<std::string>(), luaObjectToScriptValue(kv.second, depth + 1));
            }
        }
        return ScriptValue(std::move(map));
    }
    default:
        return ScriptValue{};
    }
}

sol::object scriptValueToLua(sol::state_view lua, const ScriptValue& value) {
    if (value.isNil()) {
        return sol::make_object(lua, sol::lua_nil);
    }
    if (value.isBool()) {
        return sol::make_object(lua, value.asBool());
    }
    if (value.isInt()) {
        return sol::make_object(lua, value.asInt());
    }
    if (value.isDouble()) {
        return sol::make_object(lua, value.asDouble());
    }
    if (value.isString()) {
        return sol::make_object(lua, value.asString());
    }
    if (const ScriptArray* arr = value.asArray()) {
        sol::table tbl = lua.create_table();
        for (std::size_t i = 0; i < arr->size(); ++i) {
            tbl[i + 1] = scriptValueToLua(lua, (*arr)[i]);
        }
        return tbl;
    }
    if (const ScriptMap* map = value.asMap()) {
        sol::table tbl = lua.create_table();
        for (const auto& [k, v] : *map) {
            tbl[k] = scriptValueToLua(lua, v);
        }
        return tbl;
    }
    return sol::make_object(lua, sol::lua_nil);
}

sol::table getOrCreateNamedTable(sol::state& lua, const std::string& tableName) {
    const sol::object existing = lua[tableName];
    if (existing.valid() && existing.get_type() == sol::type::table) {
        return existing.as<sol::table>();
    }
    return lua.create_named_table(tableName);
}

bool readOptionalInt(const sol::table& table, const char* key, int& outVal) {
    const sol::object obj = table[key];
    if (obj.is<int>()) {
        outVal = obj.as<int>();
        return true;
    }
    return false;
}

bool readOptionalFloat(const sol::table& table, const char* key, float& outVal) {
    const sol::object obj = table[key];
    if (obj.is<float>() || obj.is<double>() || obj.is<int>()) {
        outVal = obj.as<float>();
        return true;
    }
    return false;
}

template <typename BoxType>
bool parseBoxPadding(const sol::table& node, BoxType& box) {
    int uniformPad = 0;
    if (readOptionalInt(node, "padding", uniformPad)) {
        box.setPadding(uniformPad);
    }
    int padL = box.getPaddingLeft();
    int padT = box.getPaddingTop();
    int padR = box.getPaddingRight();
    int padB = box.getPaddingBottom();
    bool hasSide = false;
    hasSide |= readOptionalInt(node, "paddingLeft", padL);
    hasSide |= readOptionalInt(node, "paddingTop", padT);
    hasSide |= readOptionalInt(node, "paddingRight", padR);
    hasSide |= readOptionalInt(node, "paddingBottom", padB);
    if (hasSide) {
        box.setPadding(padL, padT, padR, padB);
    }
    return true;
}

bool parseGradientTable(
    const sol::table& gradTable,
    float& outAngle,
    std::uint32_t& outStart,
    std::uint32_t& outEnd,
    std::string& outError) {
    outAngle = 150.0f;
    readOptionalFloat(gradTable, "angle", outAngle);

    const sol::object startObj = gradTable["startColor"];
    const sol::object endObj = gradTable["endColor"];
    if (!startObj.valid() || !endObj.valid()) {
        outError = "linearGradient table must include 'startColor' and 'endColor'.";
        return false;
    }
    if (!parseColorObject(startObj, outStart, outError) || !parseColorObject(endObj, outEnd, outError)) {
        return false;
    }
    return true;
}

bool parseTimelineBlocks(
    const sol::table& table,
    std::vector<TimelineBlock>& outBlocks,
    std::string& outError) {
    outBlocks.clear();
    const std::size_t count = table.size();
    outBlocks.reserve(count);
    for (std::size_t i = 1; i <= count; ++i) {
        const sol::object entryObj = table[i];
        if (entryObj.get_type() != sol::type::table) {
            outError = "Timeline block #" + std::to_string(i) + " must be a table.";
            return false;
        }
        const sol::table entry = entryObj.as<sol::table>();
        TimelineBlock block;
        readOptionalFloat(entry, "x", block.x);
        readOptionalFloat(entry, "width", block.width);
        const sol::object colorObj = entry["color"];
        if (colorObj.valid() && colorObj.get_type() != sol::type::nil) {
            if (!parseColorObject(colorObj, block.color, outError)) {
                return false;
            }
        }
        const sol::object appObj = entry["appName"];
        if (appObj.get_type() == sol::type::string) block.appName = appObj.as<std::string>();
        const sol::object durObj = entry["duration"];
        if (durObj.get_type() == sol::type::string) block.duration = durObj.as<std::string>();
        const sol::object rangeObj = entry["timeRange"];
        if (rangeObj.get_type() == sol::type::string) block.timeRange = rangeObj.as<std::string>();
        outBlocks.push_back(std::move(block));
    }
    return true;
}

bool parseTimelineMarkers(
    const sol::table& table,
    std::vector<TimelineMarker>& outMarkers,
    std::string& outError) {
    outMarkers.clear();
    const std::size_t count = table.size();
    outMarkers.reserve(count);
    for (std::size_t i = 1; i <= count; ++i) {
        const sol::object entryObj = table[i];
        if (entryObj.get_type() != sol::type::table) {
            outError = "Timeline marker #" + std::to_string(i) + " must be a table.";
            return false;
        }
        const sol::table entry = entryObj.as<sol::table>();
        TimelineMarker marker;
        readOptionalFloat(entry, "x", marker.x);
        const sol::object labelObj = entry["label"];
        if (labelObj.get_type() == sol::type::string) marker.label = labelObj.as<std::string>();
        outMarkers.push_back(std::move(marker));
    }
    return true;
}

} // namespace

// Bundles a single Lua VM together with the C++ widget tree, animations, timers, and callback refs.
// Member declaration order enforces safe reverse teardown:
//   lua is destroyed LAST, after callbacks, root, widgetsById, animations, and timers.
struct UiRuntime::LoadedUi {
    struct WidgetHandle {
        LoadedUi* owner = nullptr;
        std::string id;

        std::string getId() const { return id; }
        bool setText(const std::string& text) const { return owner ? owner->setText(id, text) : false; }
        sol::optional<std::string> getText() const { return owner ? owner->getText(id) : sol::nullopt; }
        bool setLabel(const std::string& label) const { return owner ? owner->setLabel(id, label) : false; }
        bool setColor(const sol::object& colorObj) const { return owner ? owner->setColor(id, colorObj) : false; }
        bool setBackgroundColor(const sol::object& colorObj) const {
            return owner ? owner->setBackgroundColor(id, colorObj) : false;
        }
        bool setVisible(bool visible) const { return owner ? owner->setVisible(id, visible) : false; }
        bool setOpacity(float opacity) const { return owner ? owner->setOpacity(id, opacity) : false; }
        bool setOffset(float offsetX, float offsetY) const {
            return owner ? owner->setOffset(id, offsetX, offsetY) : false;
        }
        bool animate(
            const std::string& property,
            const sol::object& fromObj,
            const sol::object& toObj,
            float durationSeconds,
            sol::optional<std::string> easingName,
            sol::optional<sol::table> optionsTable) const {
            return owner ? owner->startAnimation(id, property, fromObj, toObj, durationSeconds, easingName, optionsTable)
                         : false;
        }
        bool setImageSource(const std::string& sourcePath) const {
            return owner ? owner->setImageSource(id, sourcePath) : false;
        }
        bool setItems(const sol::table& itemsTable) const { return owner ? owner->setItems(id, itemsTable) : false; }
        bool appendItem(const std::string& item) const { return owner ? owner->appendItem(id, item) : false; }
        bool clearItems() const { return owner ? owner->clearItems(id) : false; }
        bool setSelectedIndex(int luaIndex) const { return owner ? owner->setSelectedIndex(id, luaIndex) : false; }
        sol::optional<int> getSelectedIndex() const { return owner ? owner->getSelectedIndex(id) : sol::nullopt; }
        bool setWidth(int width) const { return owner ? owner->setWidth(id, width) : false; }
        bool setHeight(int height) const { return owner ? owner->setHeight(id, height) : false; }
        bool setChecked(bool checked) const { return owner ? owner->setChecked(id, checked) : false; }
        sol::optional<bool> getChecked() const { return owner ? owner->getChecked(id) : sol::nullopt; }
        bool setValue(float value) const { return owner ? owner->setValue(id, value) : false; }
        sol::optional<float> getValue() const { return owner ? owner->getValue(id) : sol::nullopt; }
        bool setRatio(float ratio) const { return owner ? owner->setRatio(id, ratio) : false; }
        bool setBlocks(const sol::table& blocks) const { return owner ? owner->setBlocks(id, blocks) : false; }
        bool setMarkers(const sol::table& markers) const { return owner ? owner->setMarkers(id, markers) : false; }
        bool setZoomFactor(float zoom) const { return owner ? owner->setZoomFactor(id, zoom) : false; }
        bool openPopup() const { return owner ? owner->openPopup(id) : false; }
        bool closePopup() const { return owner ? owner->closePopup(id) : false; }
    };

    ImageCache* imageCache = nullptr; // Non-owning; owned by UiRuntime and outlives LoadedUi.
    sol::state lua;
    std::vector<sol::protected_function> callbacks;
    AnimationManager animations;
    TimerManager timers;
    std::unique_ptr<Widget> root;
    std::unordered_map<std::string, Widget*> widgetsById;

    ~LoadedUi() {
        teardown();
    }

    void teardown() {
        // Explicit deterministic teardown order (safe to call multiple times):
        // 1. Stop all timers and active animations targeting this tree.
        timers.clear();
        animations.clear();
        // 2. Clear non-owning lookup table.
        widgetsById.clear();
        // 3. Destroy all C++ widgets and their std::function wrappers.
        root.reset();
        // 4. Release all Lua registry references while lua_State is still open.
        callbacks.clear();
        // 5. lua member is closed automatically when LoadedUi is destroyed.
    }

    Widget* findWidget(const std::string& id, const char* callerName) const {
        const auto it = widgetsById.find(id);
        if (it == widgetsById.end()) {
            logLuaError(std::string(callerName) + ": widget id '" + id + "' not found.");
            return nullptr;
        }
        return it->second;
    }

    void invokeCallback(std::size_t index) {
        if (index >= callbacks.size()) {
            logLuaError("Callback index out of range.");
            return;
        }
        // Copy locally so callbacks that schedule timers (pushing into `callbacks`)
        // cannot invalidate the sol::protected_function reference mid-call.
        sol::protected_function fn = callbacks[index];
        if (!fn.valid()) {
            logLuaError("Attempted to invoke invalid Lua callback.");
            return;
        }
        sol::protected_function_result result = fn();
        if (!result.valid()) {
            const sol::error err = result;
            logLuaError(std::string("Callback failed: ") + err.what());
        }
    }

    void invokeSelectCallback(std::size_t index, int luaOneBasedIndex, const std::string& itemText) {
        if (index >= callbacks.size()) {
            logLuaError("Callback index out of range.");
            return;
        }
        // Copy locally so callbacks that schedule timers (pushing into `callbacks`)
        // cannot invalidate the sol::protected_function reference mid-call.
        sol::protected_function fn = callbacks[index];
        if (!fn.valid()) {
            logLuaError("Attempted to invoke invalid Lua callback.");
            return;
        }
        sol::protected_function_result result = fn(luaOneBasedIndex, itemText);
        if (!result.valid()) {
            const sol::error err = result;
            logLuaError(std::string("onSelect callback failed: ") + err.what());
        }
    }

    template <typename Arg>
    void invokeTypedCallback(std::size_t index, const char* label, Arg&& arg) {
        if (index >= callbacks.size()) {
            logLuaError("Callback index out of range.");
            return;
        }
        // Copy locally so callbacks that schedule timers (pushing into `callbacks`)
        // cannot invalidate the sol::protected_function reference mid-call.
        sol::protected_function fn = callbacks[index];
        if (!fn.valid()) {
            logLuaError("Attempted to invoke invalid Lua callback.");
            return;
        }
        sol::protected_function_result result = fn(std::forward<Arg>(arg));
        if (!result.valid()) {
            const sol::error err = result;
            logLuaError(std::string(label) + " callback failed: " + err.what());
        }
    }

    void invokeBlockHoverCallback(std::size_t index, const TimelineBlock* block) {
        if (index >= callbacks.size()) {
            logLuaError("Callback index out of range.");
            return;
        }
        sol::protected_function fn = callbacks[index];
        if (!fn.valid()) {
            logLuaError("Attempted to invoke invalid Lua callback.");
            return;
        }
        sol::protected_function_result result;
        if (block) {
            sol::table tbl = lua.create_table();
            tbl["x"] = block->x;
            tbl["width"] = block->width;
            tbl["color"] = block->color;
            tbl["appName"] = block->appName;
            tbl["duration"] = block->duration;
            tbl["timeRange"] = block->timeRange;
            result = fn(tbl);
        } else {
            result = fn(sol::lua_nil);
        }
        if (!result.valid()) {
            const sol::error err = result;
            logLuaError(std::string("onBlockHover callback failed: ") + err.what());
        }
    }

    bool setText(const std::string& id, const std::string& text) {
        Widget* widget = findWidget(id, "ui.setText");
        if (!widget) return false;
        if (auto* textWidget = dynamic_cast<TextWidget*>(widget)) {
            textWidget->setText(text);
            return true;
        }
        if (auto* textInput = dynamic_cast<TextInput*>(widget)) {
            textInput->setText(text);
            return true;
        }
        if (auto* textArea = dynamic_cast<TextArea*>(widget)) {
            textArea->setText(text);
            return true;
        }
        logLuaError("ui.setText: widget '" + id + "' is not a Text, TextInput, or TextArea widget.");
        return false;
    }

    sol::optional<std::string> getText(const std::string& id) {
        Widget* widget = findWidget(id, "ui.getText");
        if (!widget) return sol::nullopt;
        if (auto* textWidget = dynamic_cast<TextWidget*>(widget)) return textWidget->getText();
        if (auto* textInput = dynamic_cast<TextInput*>(widget)) return textInput->getText();
        if (auto* textArea = dynamic_cast<TextArea*>(widget)) return textArea->getText();
        if (auto* button = dynamic_cast<Button*>(widget)) return button->getLabel();
        logLuaError("ui.getText: widget '" + id + "' does not have text.");
        return sol::nullopt;
    }

    bool setLabel(const std::string& id, const std::string& label) {
        Widget* widget = findWidget(id, "ui.setLabel");
        if (!widget) return false;
        auto* button = dynamic_cast<Button*>(widget);
        if (!button) {
            logLuaError("ui.setLabel: widget '" + id + "' is not a Button widget.");
            return false;
        }
        button->setLabel(label);
        return true;
    }

    bool setColor(const std::string& id, const sol::object& colorObj) {
        Widget* widget = findWidget(id, "ui.setColor");
        if (!widget) return false;
        std::uint32_t bgra = 0;
        std::string err;
        if (!parseColorObject(colorObj, bgra, err)) {
            logLuaError("ui.setColor: " + err);
            return false;
        }
        if (auto* textWidget = dynamic_cast<TextWidget*>(widget)) {
            textWidget->setColor(bgra);
            return true;
        }
        if (auto* button = dynamic_cast<Button*>(widget)) {
            button->setTextColor(bgra);
            return true;
        }
        logLuaError("ui.setColor: widget '" + id + "' does not support text/foreground color.");
        return false;
    }

    bool setBackgroundColor(const std::string& id, const sol::object& colorObj) {
        Widget* widget = findWidget(id, "ui.setBackgroundColor");
        if (!widget) return false;
        std::uint32_t bgra = 0;
        std::string err;
        if (!parseColorObject(colorObj, bgra, err)) {
            logLuaError("ui.setBackgroundColor: " + err);
            return false;
        }
        if (auto* window = dynamic_cast<WindowWidget*>(widget)) { window->setBackgroundColor(bgra); return true; }
        if (auto* panel = dynamic_cast<Panel*>(widget)) { panel->setBackgroundColor(bgra); return true; }
        if (auto* vbox = dynamic_cast<VerticalBox*>(widget)) { vbox->setBackgroundColor(bgra); return true; }
        if (auto* hbox = dynamic_cast<HorizontalBox*>(widget)) { hbox->setBackgroundColor(bgra); return true; }
        if (auto* scroller = dynamic_cast<ScrollContainer*>(widget)) { scroller->setBackgroundColor(bgra); return true; }
        if (auto* popup = dynamic_cast<Popup*>(widget)) { popup->setBackgroundColor(bgra); return true; }
        if (auto* input = dynamic_cast<TextInput*>(widget)) { input->setBackgroundColor(bgra); return true; }
        if (auto* area = dynamic_cast<TextArea*>(widget)) { area->setBackgroundColor(bgra); return true; }
        if (auto* timeline = dynamic_cast<TimelineCanvas*>(widget)) { timeline->setBackgroundColor(bgra); return true; }
        logLuaError("ui.setBackgroundColor: widget '" + id + "' does not support backgroundColor.");
        return false;
    }

    bool setWidth(const std::string& id, int width) {
        Widget* widget = findWidget(id, "ui.setWidth");
        if (!widget) return false;
        widget->setExplicitWidth(width);
        return true;
    }

    bool setHeight(const std::string& id, int height) {
        Widget* widget = findWidget(id, "ui.setHeight");
        if (!widget) return false;
        widget->setExplicitHeight(height);
        return true;
    }

    bool setChecked(const std::string& id, bool checked) {
        Widget* widget = findWidget(id, "ui.setChecked");
        if (!widget) return false;
        auto* sw = dynamic_cast<ToggleSwitch*>(widget);
        if (!sw) {
            logLuaError("ui.setChecked: widget '" + id + "' is not a ToggleSwitch.");
            return false;
        }
        sw->setChecked(checked, false);
        return true;
    }

    sol::optional<bool> getChecked(const std::string& id) {
        Widget* widget = findWidget(id, "ui.getChecked");
        if (!widget) return sol::nullopt;
        auto* sw = dynamic_cast<ToggleSwitch*>(widget);
        if (!sw) {
            logLuaError("ui.getChecked: widget '" + id + "' is not a ToggleSwitch.");
            return sol::nullopt;
        }
        return sw->isChecked();
    }

    bool setValue(const std::string& id, float value) {
        Widget* widget = findWidget(id, "ui.setValue");
        if (!widget) return false;
        auto* slider = dynamic_cast<Slider*>(widget);
        if (!slider) {
            logLuaError("ui.setValue: widget '" + id + "' is not a Slider.");
            return false;
        }
        slider->setValue(value, false);
        return true;
    }

    sol::optional<float> getValue(const std::string& id) {
        Widget* widget = findWidget(id, "ui.getValue");
        if (!widget) return sol::nullopt;
        auto* slider = dynamic_cast<Slider*>(widget);
        if (!slider) {
            logLuaError("ui.getValue: widget '" + id + "' is not a Slider.");
            return sol::nullopt;
        }
        return slider->getValue();
    }

    bool setRatio(const std::string& id, float ratio) {
        Widget* widget = findWidget(id, "ui.setRatio");
        if (!widget) return false;
        auto* bar = dynamic_cast<ProgressBar*>(widget);
        if (!bar) {
            logLuaError("ui.setRatio: widget '" + id + "' is not a ProgressBar.");
            return false;
        }
        bar->setRatio(ratio);
        return true;
    }

    bool setBlocks(const std::string& id, const sol::table& blocksTable) {
        Widget* widget = findWidget(id, "ui.setBlocks");
        if (!widget) return false;
        auto* timeline = dynamic_cast<TimelineCanvas*>(widget);
        if (!timeline) {
            logLuaError("ui.setBlocks: widget '" + id + "' is not a TimelineCanvas.");
            return false;
        }
        std::vector<TimelineBlock> blocks;
        std::string err;
        if (!parseTimelineBlocks(blocksTable, blocks, err)) {
            logLuaError("ui.setBlocks: " + err);
            return false;
        }
        timeline->setBlocks(std::move(blocks));
        return true;
    }

    bool setMarkers(const std::string& id, const sol::table& markersTable) {
        Widget* widget = findWidget(id, "ui.setMarkers");
        if (!widget) return false;
        auto* timeline = dynamic_cast<TimelineCanvas*>(widget);
        if (!timeline) {
            logLuaError("ui.setMarkers: widget '" + id + "' is not a TimelineCanvas.");
            return false;
        }
        std::vector<TimelineMarker> markers;
        std::string err;
        if (!parseTimelineMarkers(markersTable, markers, err)) {
            logLuaError("ui.setMarkers: " + err);
            return false;
        }
        timeline->setMarkers(std::move(markers));
        return true;
    }

    bool setZoomFactor(const std::string& id, float zoomFactor) {
        Widget* widget = findWidget(id, "ui.setZoomFactor");
        if (!widget) return false;
        auto* timeline = dynamic_cast<TimelineCanvas*>(widget);
        if (!timeline) {
            logLuaError("ui.setZoomFactor: widget '" + id + "' is not a TimelineCanvas.");
            return false;
        }
        timeline->setZoomFactor(zoomFactor);
        return true;
    }

    bool openPopup(const std::string& id) {
        Widget* widget = findWidget(id, "ui.openPopup");
        if (!widget) return false;
        auto* popup = dynamic_cast<Popup*>(widget);
        if (!popup) {
            logLuaError("ui.openPopup: widget '" + id + "' is not a Popup.");
            return false;
        }
        popup->open();
        return true;
    }

    bool closePopup(const std::string& id) {
        Widget* widget = findWidget(id, "ui.closePopup");
        if (!widget) return false;
        auto* popup = dynamic_cast<Popup*>(widget);
        if (!popup) {
            logLuaError("ui.closePopup: widget '" + id + "' is not a Popup.");
            return false;
        }
        popup->close();
        return true;
    }

    bool setVisible(const std::string& id, bool visible) {
        Widget* widget = findWidget(id, "ui.setVisible");
        if (!widget) return false;
        widget->setVisible(visible);
        return true;
    }

    bool setOpacity(const std::string& id, float opacity) {
        Widget* widget = findWidget(id, "ui.setOpacity");
        if (!widget) return false;
        widget->setOpacity(opacity);
        return true;
    }

    bool setOffset(const std::string& id, float offsetX, float offsetY) {
        Widget* widget = findWidget(id, "ui.setOffset");
        if (!widget) return false;
        widget->setOffset(offsetX, offsetY);
        return true;
    }

    bool setImageSource(const std::string& id, const std::string& sourcePath) {
        Widget* widget = findWidget(id, "ui.setImageSource");
        if (!widget) return false;
        auto* imageWidget = dynamic_cast<ImageWidget*>(widget);
        if (!imageWidget) {
            logLuaError("ui.setImageSource: widget '" + id + "' is not an Image widget.");
            return false;
        }
        imageWidget->setSource(sourcePath);
        return true;
    }

    bool setItems(const std::string& id, const sol::table& itemsTable) {
        Widget* widget = findWidget(id, "ui.setItems");
        if (!widget) return false;
        auto* listWidget = dynamic_cast<ListWidget*>(widget);
        if (!listWidget) {
            logLuaError("ui.setItems: widget '" + id + "' is not a List widget.");
            return false;
        }
        std::vector<std::string> items;
        const std::size_t count = itemsTable.size();
        items.reserve(count);
        for (std::size_t i = 1; i <= count; ++i) {
            const sol::object entry = itemsTable[i];
            if (entry.get_type() != sol::type::string) {
                logLuaError("ui.setItems: item #" + std::to_string(i) + " must be a string.");
                return false;
            }
            items.push_back(entry.as<std::string>());
        }
        listWidget->setItems(std::move(items));
        return true;
    }

    bool appendItem(const std::string& id, const std::string& item) {
        Widget* widget = findWidget(id, "ui.appendItem");
        if (!widget) return false;
        auto* listWidget = dynamic_cast<ListWidget*>(widget);
        if (!listWidget) {
            logLuaError("ui.appendItem: widget '" + id + "' is not a List widget.");
            return false;
        }
        listWidget->appendItem(item);
        return true;
    }

    bool clearItems(const std::string& id) {
        Widget* widget = findWidget(id, "ui.clearItems");
        if (!widget) return false;
        auto* listWidget = dynamic_cast<ListWidget*>(widget);
        if (!listWidget) {
            logLuaError("ui.clearItems: widget '" + id + "' is not a List widget.");
            return false;
        }
        listWidget->clearItems();
        return true;
    }

    bool setSelectedIndex(const std::string& id, int luaOneBasedIndex) {
        Widget* widget = findWidget(id, "ui.setSelectedIndex");
        if (!widget) return false;
        auto* listWidget = dynamic_cast<ListWidget*>(widget);
        if (!listWidget) {
            logLuaError("ui.setSelectedIndex: widget '" + id + "' is not a List widget.");
            return false;
        }
        listWidget->setSelectedIndex(luaOneBasedIndex > 0 ? luaOneBasedIndex - 1 : -1);
        return true;
    }

    sol::optional<int> getSelectedIndex(const std::string& id) {
        Widget* widget = findWidget(id, "ui.getSelectedIndex");
        if (!widget) return sol::nullopt;
        auto* listWidget = dynamic_cast<ListWidget*>(widget);
        if (!listWidget) {
            logLuaError("ui.getSelectedIndex: widget '" + id + "' is not a List widget.");
            return sol::nullopt;
        }
        const int idx = listWidget->getSelectedIndex();
        return idx >= 0 ? sol::optional<int>(idx + 1) : sol::nullopt;
    }

    bool startAnimation(
        const std::string& id,
        const std::string& propertyName,
        const sol::object& fromObj,
        const sol::object& toObj,
        float durationSeconds,
        sol::optional<std::string> easingName,
        sol::optional<sol::table> optionsTable) {
        Widget* widget = findWidget(id, "ui.animate");
        if (!widget) return false;

        AnimatedProperty property = AnimatedProperty::Opacity;
        if (!parseAnimatedProperty(propertyName, property)) {
            logLuaError("ui.animate: unknown property '" + propertyName + "'.");
            return false;
        }

        EasingType easing = EasingType::EaseOutCubic;
        if (easingName.has_value() && !parseEasingType(*easingName, easing)) {
            logLuaError("ui.animate: unknown easing '" + *easingName + "'.");
            return false;
        }

        if (durationSeconds < 0.0f) {
            logLuaError("ui.animate: duration must be >= 0.");
            return false;
        }

        AnimationOptions options;
        if (optionsTable.has_value()) {
            const sol::table& opts = *optionsTable;
            readOptionalFloat(opts, "delay", options.delaySeconds);
            const sol::object loopObj = opts["loop"];
            if (loopObj.is<bool>()) options.loop = loopObj.as<bool>();
            const sol::object pingObj = opts["pingPong"];
            if (pingObj.is<bool>()) options.pingPong = pingObj.as<bool>();
        }

        const bool isColorProperty = (property == AnimatedProperty::BackgroundColor ||
                                      property == AnimatedProperty::Color ||
                                      property == AnimatedProperty::BorderColor);
        if (isColorProperty) {
            std::uint32_t fromColor = 0;
            std::uint32_t toColor = 0;
            std::string err;
            if (!parseColorObject(fromObj, fromColor, err) || !parseColorObject(toObj, toColor, err)) {
                logLuaError("ui.animate: " + err);
                return false;
            }
            animations.startColor(id, property, fromColor, toColor, durationSeconds, easing, options);
            return true;
        }

        if (!(fromObj.is<float>() || fromObj.is<double>() || fromObj.is<int>()) ||
            !(toObj.is<float>() || toObj.is<double>() || toObj.is<int>())) {
            logLuaError("ui.animate: numeric property '" + propertyName + "' requires numeric from/to values.");
            return false;
        }

        const float fromValue = fromObj.as<float>();
        const float toValue = toObj.as<float>();

        if (options.delaySeconds <= 0.0f) {
            if (property == AnimatedProperty::Opacity) {
                widget->setOpacity(fromValue);
            } else if (property == AnimatedProperty::OffsetX) {
                widget->setOffset(fromValue, widget->getOffsetY());
            } else if (property == AnimatedProperty::OffsetY) {
                widget->setOffset(widget->getOffsetX(), fromValue);
            } else if (property == AnimatedProperty::Width) {
                widget->setExplicitWidth(std::max(0, static_cast<int>(std::lround(fromValue))));
            } else if (property == AnimatedProperty::Ratio) {
                if (auto* bar = dynamic_cast<ProgressBar*>(widget)) {
                    bar->setRatio(fromValue);
                }
            }
        }

        animations.start(id, property, fromValue, toValue, durationSeconds, easing, options);
        return true;
    }

    sol::optional<std::uint64_t> scheduleTimer(float delaySeconds, bool repeating, const sol::object& fnObj) {
        if (delaySeconds < 0.0f) {
            logLuaError("Timer interval must be >= 0.");
            return sol::nullopt;
        }
        if (fnObj.get_type() != sol::type::function) {
            logLuaError("Timer callback must be a function.");
            return sol::nullopt;
        }
        const std::size_t callbackIndex = callbacks.size();
        callbacks.push_back(fnObj.as<sol::protected_function>());
        LoadedUi* uiPtr = this;
        return timers.schedule(delaySeconds, repeating, [uiPtr, callbackIndex]() {
            uiPtr->invokeCallback(callbackIndex);
        });
    }

    void registerBuiltInUiApi() {
        lua.new_usertype<WidgetHandle>(
            "WidgetHandle",
            sol::no_constructor,
            "getId", &WidgetHandle::getId,
            "setText", &WidgetHandle::setText,
            "getText", &WidgetHandle::getText,
            "setLabel", &WidgetHandle::setLabel,
            "setColor", &WidgetHandle::setColor,
            "setBackgroundColor", &WidgetHandle::setBackgroundColor,
            "setVisible", &WidgetHandle::setVisible,
            "setOpacity", &WidgetHandle::setOpacity,
            "setOffset", &WidgetHandle::setOffset,
            "animate", &WidgetHandle::animate,
            "setImageSource", &WidgetHandle::setImageSource,
            "setItems", &WidgetHandle::setItems,
            "appendItem", &WidgetHandle::appendItem,
            "clearItems", &WidgetHandle::clearItems,
            "setSelectedIndex", &WidgetHandle::setSelectedIndex,
            "getSelectedIndex", &WidgetHandle::getSelectedIndex,
            "setWidth", &WidgetHandle::setWidth,
            "setHeight", &WidgetHandle::setHeight,
            "setChecked", &WidgetHandle::setChecked,
            "getChecked", &WidgetHandle::getChecked,
            "setValue", &WidgetHandle::setValue,
            "getValue", &WidgetHandle::getValue,
            "setRatio", &WidgetHandle::setRatio,
            "setBlocks", &WidgetHandle::setBlocks,
            "setMarkers", &WidgetHandle::setMarkers,
            "setZoomFactor", &WidgetHandle::setZoomFactor,
            "openPopup", &WidgetHandle::openPopup,
            "closePopup", &WidgetHandle::closePopup);

        sol::table uiTable = lua.create_named_table("ui");

        uiTable["setText"] = [this](const std::string& id, const std::string& text) { return setText(id, text); };
        uiTable["getText"] = [this](const std::string& id) { return getText(id); };
        uiTable["setLabel"] = [this](const std::string& id, const std::string& label) { return setLabel(id, label); };
        uiTable["setColor"] = [this](const std::string& id, const sol::object& colorObj) { return setColor(id, colorObj); };
        uiTable["setBackgroundColor"] = [this](const std::string& id, const sol::object& colorObj) {
            return setBackgroundColor(id, colorObj);
        };
        uiTable["setVisible"] = [this](const std::string& id, bool visible) { return setVisible(id, visible); };
        uiTable["setOpacity"] = [this](const std::string& id, float opacity) { return setOpacity(id, opacity); };
        uiTable["setOffset"] = [this](const std::string& id, float offsetX, float offsetY) {
            return setOffset(id, offsetX, offsetY);
        };
        uiTable["animate"] = [this](
                                 const std::string& id,
                                 const std::string& propertyName,
                                 const sol::object& fromObj,
                                 const sol::object& toObj,
                                 float durationSeconds,
                                 sol::optional<std::string> easingName,
                                 sol::optional<sol::table> optionsTable) {
            return startAnimation(id, propertyName, fromObj, toObj, durationSeconds, easingName, optionsTable);
        };
        uiTable["setTimeout"] = [this](float delaySeconds, const sol::object& fnObj) {
            return scheduleTimer(delaySeconds, false, fnObj);
        };
        uiTable["setInterval"] = [this](float intervalSeconds, const sol::object& fnObj) {
            return scheduleTimer(intervalSeconds, true, fnObj);
        };
        uiTable["cancelTimer"] = [this](std::uint64_t timerId) { return timers.cancel(timerId); };

        uiTable["setImageSource"] = [this](const std::string& id, const std::string& sourcePath) {
            return setImageSource(id, sourcePath);
        };
        uiTable["setItems"] = [this](const std::string& id, const sol::table& itemsTable) {
            return setItems(id, itemsTable);
        };
        uiTable["appendItem"] = [this](const std::string& id, const std::string& item) {
            return appendItem(id, item);
        };
        uiTable["clearItems"] = [this](const std::string& id) { return clearItems(id); };
        uiTable["setSelectedIndex"] = [this](const std::string& id, int luaIndex) {
            return setSelectedIndex(id, luaIndex);
        };
        uiTable["getSelectedIndex"] = [this](const std::string& id) { return getSelectedIndex(id); };
        uiTable["setWidth"] = [this](const std::string& id, int width) { return setWidth(id, width); };
        uiTable["setHeight"] = [this](const std::string& id, int height) { return setHeight(id, height); };
        uiTable["setChecked"] = [this](const std::string& id, bool checked) { return setChecked(id, checked); };
        uiTable["getChecked"] = [this](const std::string& id) { return getChecked(id); };
        uiTable["setValue"] = [this](const std::string& id, float value) { return setValue(id, value); };
        uiTable["getValue"] = [this](const std::string& id) { return getValue(id); };
        uiTable["setRatio"] = [this](const std::string& id, float ratio) { return setRatio(id, ratio); };
        uiTable["setBlocks"] = [this](const std::string& id, const sol::table& blocks) { return setBlocks(id, blocks); };
        uiTable["setMarkers"] = [this](const std::string& id, const sol::table& markers) { return setMarkers(id, markers); };
        uiTable["setZoomFactor"] = [this](const std::string& id, float zoom) { return setZoomFactor(id, zoom); };
        uiTable["openPopup"] = [this](const std::string& id) { return openPopup(id); };
        uiTable["closePopup"] = [this](const std::string& id) { return closePopup(id); };

        uiTable["getWidget"] = [this](const std::string& id) -> sol::optional<WidgetHandle> {
            if (!findWidget(id, "ui.getWidget")) {
                return sol::nullopt;
            }
            return WidgetHandle{this, id};
        };

        uiTable["rgb"] = [](int r, int g, int b) -> std::uint32_t {
            return packBgra(clampByte(r), clampByte(g), clampByte(b), 255);
        };
        uiTable["rgba"] = [](int r, int g, int b, int a) -> std::uint32_t {
            return packBgra(clampByte(r), clampByte(g), clampByte(b), clampByte(a));
        };
        uiTable["log"] = [](const std::string& message) {
            std::cout << "[Lua] " << message << '\n';
        };
    }

    std::unique_ptr<Widget> parseWidgetNode(const sol::table& node, std::string& outError) {
        const sol::object typeObj = node["type"];
        if (typeObj.get_type() != sol::type::string) {
            outError = "Widget table is missing a string 'type' field.";
            return nullptr;
        }

        const std::string typeName = typeObj.as<std::string>();
        std::string id;
        const sol::object idObj = node["id"];
        if (idObj.valid() && idObj.get_type() != sol::type::nil) {
            if (idObj.get_type() != sol::type::string) {
                outError = "Widget 'id' must be a string.";
                return nullptr;
            }
            id = idObj.as<std::string>();
            if (!id.empty() && widgetsById.find(id) != widgetsById.end()) {
                outError = "Duplicate widget id '" + id + "'.";
                return nullptr;
            }
        }

        std::unique_ptr<Widget> widget;

        if (typeName == "Window") {
            auto win = std::make_unique<WindowWidget>();
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(bgObj, bgra, outError)) return nullptr;
                win->setBackgroundColor(bgra);
            }
            int padding = 0;
            if (readOptionalInt(node, "padding", padding)) win->setPadding(padding);
            widget = std::move(win);
        } else if (typeName == "Panel") {
            auto panel = std::make_unique<Panel>();
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(bgObj, bgra, outError)) return nullptr;
                panel->setBackgroundColor(bgra);
            }
            const sol::object gradObj = node["linearGradient"];
            if (gradObj.valid() && gradObj.get_type() != sol::type::nil) {
                if (gradObj.get_type() != sol::type::table) {
                    outError = "Panel 'linearGradient' must be a table.";
                    return nullptr;
                }
                float angle = 150.0f;
                std::uint32_t startBgra = 0;
                std::uint32_t endBgra = 0;
                if (!parseGradientTable(gradObj.as<sol::table>(), angle, startBgra, endBgra, outError)) {
                    return nullptr;
                }
                panel->setLinearGradient(angle, startBgra, endBgra);
            }
            float radius = 0.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) panel->setBorderRadius(radius);
            float borderWidth = 0.0f;
            std::uint32_t borderColor = 0;
            readOptionalFloat(node, "borderWidth", borderWidth);
            const sol::object borderColorObj = node["borderColor"];
            if (borderColorObj.valid() && borderColorObj.get_type() != sol::type::nil) {
                if (!parseColorObject(borderColorObj, borderColor, outError)) return nullptr;
            }
            if (borderWidth > 0.0f || borderColor != 0) panel->setBorder(borderWidth, borderColor);

            int uniformPad = 0;
            if (readOptionalInt(node, "padding", uniformPad)) panel->setPadding(uniformPad);
            int pL = 0, pT = 0, pR = 0, pB = 0;
            bool hasSide = false;
            if (uniformPad > 0) pL = pT = pR = pB = uniformPad;
            hasSide |= readOptionalInt(node, "paddingLeft", pL);
            hasSide |= readOptionalInt(node, "paddingTop", pT);
            hasSide |= readOptionalInt(node, "paddingRight", pR);
            hasSide |= readOptionalInt(node, "paddingBottom", pB);
            if (hasSide) panel->setPadding(pL, pT, pR, pB);

            widget = std::move(panel);
        } else if (typeName == "ScrollContainer") {
            auto scroller = std::make_unique<ScrollContainer>();
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(bgObj, bgra, outError)) return nullptr;
                scroller->setBackgroundColor(bgra);
            }
            float step = 48.0f;
            if (readOptionalFloat(node, "scrollStep", step)) scroller->setScrollStep(step);
            widget = std::move(scroller);
        } else if (typeName == "VerticalBox") {
            auto verticalBox = std::make_unique<VerticalBox>();
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(bgObj, bgra, outError)) return nullptr;
                verticalBox->setBackgroundColor(bgra);
            }
            parseBoxPadding(node, *verticalBox);
            int spacing = 0;
            if (readOptionalInt(node, "spacing", spacing)) verticalBox->setSpacing(spacing);
            const sol::object alignObj = node["alignment"];
            if (alignObj.valid() && alignObj.get_type() != sol::type::nil) {
                if (alignObj.get_type() != sol::type::string) {
                    outError = "VerticalBox 'alignment' must be a string.";
                    return nullptr;
                }
                MainAxisAlignment alignment = MainAxisAlignment::Start;
                if (!parseMainAxisAlignment(alignObj.as<std::string>(), alignment)) {
                    outError = "Unknown VerticalBox alignment '" + alignObj.as<std::string>() + "'.";
                    return nullptr;
                }
                verticalBox->setAlignment(alignment);
            }
            widget = std::move(verticalBox);
        } else if (typeName == "HorizontalBox") {
            auto horizontalBox = std::make_unique<HorizontalBox>();
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(bgObj, bgra, outError)) return nullptr;
                horizontalBox->setBackgroundColor(bgra);
            }
            parseBoxPadding(node, *horizontalBox);
            int spacing = 0;
            if (readOptionalInt(node, "spacing", spacing)) horizontalBox->setSpacing(spacing);
            const sol::object alignObj = node["alignment"];
            if (alignObj.valid() && alignObj.get_type() != sol::type::nil) {
                if (alignObj.get_type() != sol::type::string) {
                    outError = "HorizontalBox 'alignment' must be a string.";
                    return nullptr;
                }
                MainAxisAlignment alignment = MainAxisAlignment::Start;
                if (!parseMainAxisAlignment(alignObj.as<std::string>(), alignment)) {
                    outError = "Unknown HorizontalBox alignment '" + alignObj.as<std::string>() + "'.";
                    return nullptr;
                }
                horizontalBox->setAlignment(alignment);
            }
            widget = std::move(horizontalBox);
        } else if (typeName == "Text") {
            auto textWidget = std::make_unique<TextWidget>();
            const sol::object textObj = node["text"];
            if (textObj.valid() && textObj.get_type() != sol::type::nil) {
                if (textObj.get_type() != sol::type::string) {
                    outError = "Text widget 'text' must be a string.";
                    return nullptr;
                }
                textWidget->setText(textObj.as<std::string>());
            }
            int fontSize = 0;
            if (readOptionalInt(node, "fontSize", fontSize)) textWidget->setFontSize(fontSize);
            int fontWeight = 400;
            if (readOptionalInt(node, "fontWeight", fontWeight)) textWidget->setFontWeight(fontWeight);
            float letterSpacing = 0.0f;
            if (readOptionalFloat(node, "letterSpacing", letterSpacing)) textWidget->setLetterSpacing(letterSpacing);
            const sol::object wrapObj = node["wrap"];
            if (wrapObj.is<bool>()) textWidget->setWrap(wrapObj.as<bool>());
            const sol::object overflowObj = node["overflow"];
            if (overflowObj.valid() && overflowObj.get_type() != sol::type::nil) {
                if (overflowObj.get_type() != sol::type::string) {
                    outError = "Text 'overflow' must be 'clip' or 'ellipsis'.";
                    return nullptr;
                }
                TextOverflow overflow = TextOverflow::Clip;
                if (!parseTextOverflow(overflowObj.as<std::string>(), overflow)) {
                    outError = "Unknown Text overflow '" + overflowObj.as<std::string>() + "'.";
                    return nullptr;
                }
                textWidget->setOverflow(overflow);
            }
            const sol::object hAlignObj = node["horizontalAlignment"];
            if (hAlignObj.valid() && hAlignObj.get_type() != sol::type::nil) {
                if (hAlignObj.get_type() != sol::type::string) {
                    outError = "Text 'horizontalAlignment' must be 'start', 'center', or 'end'.";
                    return nullptr;
                }
                TextAlignment align = TextAlignment::Start;
                if (!parseTextAlignment(hAlignObj.as<std::string>(), align)) {
                    outError = "Unknown Text horizontalAlignment '" + hAlignObj.as<std::string>() + "'.";
                    return nullptr;
                }
                textWidget->setHorizontalAlignment(align);
            }
            const sol::object vAlignObj = node["verticalAlignment"];
            if (vAlignObj.valid() && vAlignObj.get_type() != sol::type::nil) {
                if (vAlignObj.get_type() != sol::type::string) {
                    outError = "Text 'verticalAlignment' must be 'start', 'center', or 'end'.";
                    return nullptr;
                }
                TextAlignment align = TextAlignment::Start;
                if (!parseTextAlignment(vAlignObj.as<std::string>(), align)) {
                    outError = "Unknown Text verticalAlignment '" + vAlignObj.as<std::string>() + "'.";
                    return nullptr;
                }
                textWidget->setVerticalAlignment(align);
            }
            const sol::object colorObj = node["color"];
            if (colorObj.valid() && colorObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(colorObj, bgra, outError)) return nullptr;
                textWidget->setColor(bgra);
            }
            widget = std::move(textWidget);
        } else if (typeName == "Button") {
            auto button = std::make_unique<Button>();
            const sol::object labelObj = node["label"];
            if (labelObj.valid() && labelObj.get_type() != sol::type::nil) {
                if (labelObj.get_type() != sol::type::string) {
                    outError = "Button widget 'label' must be a string.";
                    return nullptr;
                }
                button->setLabel(labelObj.as<std::string>());
            }
            int fontSize = 0;
            if (readOptionalInt(node, "fontSize", fontSize)) button->setFontSize(fontSize);
            int fontWeight = 600;
            if (readOptionalInt(node, "fontWeight", fontWeight)) button->setFontWeight(fontWeight);

            int padX = 24;
            int padY = 12;
            bool hasPadding = readOptionalInt(node, "paddingX", padX);
            hasPadding |= readOptionalInt(node, "paddingY", padY);
            if (hasPadding) button->setPadding(padX, padY);

            std::uint32_t normalColor = packBgra(0x0D, 0x94, 0x88, 0xFF);
            std::uint32_t hoverColor = packBgra(0x14, 0xB8, 0xA6, 0xFF);
            std::uint32_t pressedColor = packBgra(0x0F, 0x76, 0x6E, 0xFF);
            bool hasCustomColors = false;
            auto readBtnColor = [&](const char* key, std::uint32_t& dst) -> bool {
                const sol::object obj = node[key];
                if (obj.valid() && obj.get_type() != sol::type::nil) {
                    if (!parseColorObject(obj, dst, outError)) return false;
                    hasCustomColors = true;
                }
                return true;
            };
            if (!readBtnColor("normalColor", normalColor) ||
                !readBtnColor("hoverColor", hoverColor) ||
                !readBtnColor("pressedColor", pressedColor)) {
                return nullptr;
            }
            if (hasCustomColors) button->setColors(normalColor, hoverColor, pressedColor);

            const sol::object textColorObj = node["textColor"];
            if (textColorObj.valid() && textColorObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(textColorObj, bgra, outError)) return nullptr;
                button->setTextColor(bgra);
            }

            float radius = 6.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) button->setBorderRadius(radius);
            float borderWidth = 0.0f;
            std::uint32_t borderColor = 0;
            readOptionalFloat(node, "borderWidth", borderWidth);
            const sol::object borderColorObj = node["borderColor"];
            if (borderColorObj.valid() && borderColorObj.get_type() != sol::type::nil) {
                if (!parseColorObject(borderColorObj, borderColor, outError)) return nullptr;
            }
            if (borderWidth > 0.0f || borderColor != 0) button->setBorder(borderWidth, borderColor);

            const sol::object onClickObj = node["onClick"];
            if (onClickObj.valid() && onClickObj.get_type() != sol::type::nil) {
                if (onClickObj.get_type() != sol::type::function) {
                    outError = "Button 'onClick' must be a function.";
                    return nullptr;
                }
                const std::size_t callbackIndex = callbacks.size();
                callbacks.push_back(onClickObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                button->setOnClick([uiPtr, callbackIndex]() { uiPtr->invokeCallback(callbackIndex); });
            }
            widget = std::move(button);
        } else if (typeName == "Image") {
            auto imageWidget = std::make_unique<ImageWidget>(imageCache);
            const sol::object sourceObj = node["source"];
            if (sourceObj.valid() && sourceObj.get_type() != sol::type::nil) {
                if (sourceObj.get_type() != sol::type::string) {
                    outError = "Image 'source' must be a string path.";
                    return nullptr;
                }
                imageWidget->setSource(sourceObj.as<std::string>());
            }
            const sol::object fitObj = node["fit"];
            if (fitObj.valid() && fitObj.get_type() != sol::type::nil) {
                if (fitObj.get_type() != sol::type::string) {
                    outError = "Image 'fit' must be 'contain', 'cover', or 'stretch'.";
                    return nullptr;
                }
                ImageFit fit = ImageFit::Contain;
                if (!parseImageFit(fitObj.as<std::string>(), fit)) {
                    outError = "Unknown Image fit '" + fitObj.as<std::string>() + "'.";
                    return nullptr;
                }
                imageWidget->setFit(fit);
            }
            int width = 0, height = 0;
            bool hasSize = readOptionalInt(node, "width", width);
            hasSize |= readOptionalInt(node, "height", height);
            if (hasSize) imageWidget->setPreferredSize(width, height);
            widget = std::move(imageWidget);
        } else if (typeName == "List") {
            auto listWidget = std::make_unique<ListWidget>();
            int width = 0, height = 220;
            bool hasSize = readOptionalInt(node, "width", width);
            hasSize |= readOptionalInt(node, "height", height);
            if (hasSize) listWidget->setPreferredSize(width, height);
            int itemHeight = 38;
            if (readOptionalInt(node, "itemHeight", itemHeight)) listWidget->setItemHeight(itemHeight);
            int fontSize = 16;
            if (readOptionalInt(node, "fontSize", fontSize)) listWidget->setFontSize(fontSize);

            std::uint32_t bgColor = packBgra(0x0B, 0x11, 0x20, 0xFF);
            std::uint32_t evenColor = packBgra(0x11, 0x18, 0x27, 0xFF);
            std::uint32_t oddColor = packBgra(0x0F, 0x17, 0x2A, 0xFF);
            std::uint32_t hoverColor = packBgra(0x1E, 0x29, 0x3B, 0xFF);
            std::uint32_t selectedColor = packBgra(0x0D, 0x94, 0x88, 0xFF);
            std::uint32_t textColor = packBgra(0xF8, 0xFA, 0xFC, 0xFF);
            bool hasCustomColors = false;
            auto readListColor = [&](const char* key, std::uint32_t& dst) -> bool {
                const sol::object obj = node[key];
                if (obj.valid() && obj.get_type() != sol::type::nil) {
                    if (!parseColorObject(obj, dst, outError)) return false;
                    hasCustomColors = true;
                }
                return true;
            };
            if (!readListColor("backgroundColor", bgColor) ||
                !readListColor("rowColorEven", evenColor) ||
                !readListColor("rowColorOdd", oddColor) ||
                !readListColor("rowHoverColor", hoverColor) ||
                !readListColor("rowSelectedColor", selectedColor) ||
                !readListColor("textColor", textColor)) {
                return nullptr;
            }
            if (hasCustomColors) {
                listWidget->setColors(bgColor, evenColor, oddColor, hoverColor, selectedColor, textColor);
            }

            const sol::object itemsObj = node["items"];
            if (itemsObj.valid() && itemsObj.get_type() != sol::type::nil) {
                if (itemsObj.get_type() != sol::type::table) {
                    outError = "List 'items' must be an array table of strings.";
                    return nullptr;
                }
                const sol::table itemsTable = itemsObj.as<sol::table>();
                std::vector<std::string> items;
                const std::size_t itemCount = itemsTable.size();
                items.reserve(itemCount);
                for (std::size_t i = 1; i <= itemCount; ++i) {
                    const sol::object entry = itemsTable[i];
                    if (entry.get_type() != sol::type::string) {
                        outError = "List item #" + std::to_string(i) + " must be a string.";
                        return nullptr;
                    }
                    items.push_back(entry.as<std::string>());
                }
                listWidget->setItems(std::move(items));
            }

            int selectedIndex = 0;
            if (readOptionalInt(node, "selectedIndex", selectedIndex)) {
                listWidget->setSelectedIndex(selectedIndex > 0 ? selectedIndex - 1 : -1);
            }

            const sol::object onSelectObj = node["onSelect"];
            if (onSelectObj.valid() && onSelectObj.get_type() != sol::type::nil) {
                if (onSelectObj.get_type() != sol::type::function) {
                    outError = "List 'onSelect' must be a function.";
                    return nullptr;
                }
                const std::size_t callbackIndex = callbacks.size();
                callbacks.push_back(onSelectObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                listWidget->setOnSelect([uiPtr, callbackIndex](int zeroBasedIndex, const std::string& item) {
                    uiPtr->invokeSelectCallback(callbackIndex, zeroBasedIndex + 1, item);
                });
            }
            widget = std::move(listWidget);
        } else if (typeName == "TextInput") {
            auto input = std::make_unique<TextInput>();
            const sol::object textObj = node["text"];
            if (textObj.get_type() == sol::type::string) input->setText(textObj.as<std::string>());
            const sol::object phObj = node["placeholder"];
            if (phObj.get_type() == sol::type::string) input->setPlaceholder(phObj.as<std::string>());
            int fontSize = 16;
            if (readOptionalInt(node, "fontSize", fontSize)) input->setFontSize(fontSize);
            int fontWeight = 400;
            if (readOptionalInt(node, "fontWeight", fontWeight)) input->setFontWeight(fontWeight);
            const sol::object tcObj = node["textColor"];
            if (tcObj.valid() && tcObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(tcObj, c, outError)) return nullptr;
                input->setTextColor(c);
            }
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(bgObj, c, outError)) return nullptr;
                input->setBackgroundColor(c);
            }
            float bw = 1.0f;
            std::uint32_t bc = 0xFF374151u;
            bool hasBorder = readOptionalFloat(node, "borderWidth", bw);
            const sol::object bcObj = node["borderColor"];
            if (bcObj.valid() && bcObj.get_type() != sol::type::nil) {
                if (!parseColorObject(bcObj, bc, outError)) return nullptr;
                hasBorder = true;
            }
            if (hasBorder) input->setBorder(bw, bc);
            const sol::object fbcObj = node["focusBorderColor"];
            if (fbcObj.valid() && fbcObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(fbcObj, c, outError)) return nullptr;
                input->setFocusBorderColor(c);
            }
            float radius = 6.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) input->setBorderRadius(radius);
            int padX = 10, padY = 8;
            if (readOptionalInt(node, "paddingX", padX) | readOptionalInt(node, "paddingY", padY)) {
                input->setPadding(padX, padY);
            }
            const sol::object onEditedObj = node["onEdited"];
            if (onEditedObj.valid() && onEditedObj.get_type() != sol::type::nil) {
                if (onEditedObj.get_type() != sol::type::function) {
                    outError = "TextInput 'onEdited' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(onEditedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                input->setOnEdited([uiPtr, idx](const std::string& text) {
                    uiPtr->invokeTypedCallback(idx, "onEdited", text);
                });
            }
            const sol::object onAcceptedObj = node["onAccepted"];
            if (onAcceptedObj.valid() && onAcceptedObj.get_type() != sol::type::nil) {
                if (onAcceptedObj.get_type() != sol::type::function) {
                    outError = "TextInput 'onAccepted' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(onAcceptedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                input->setOnAccepted([uiPtr, idx](const std::string& text) {
                    uiPtr->invokeTypedCallback(idx, "onAccepted", text);
                });
            }
            widget = std::move(input);
        } else if (typeName == "TextArea") {
            auto area = std::make_unique<TextArea>();
            const sol::object textObj = node["text"];
            if (textObj.get_type() == sol::type::string) area->setText(textObj.as<std::string>());
            const sol::object phObj = node["placeholder"];
            if (phObj.get_type() == sol::type::string) area->setPlaceholder(phObj.as<std::string>());
            int fontSize = 15;
            if (readOptionalInt(node, "fontSize", fontSize)) area->setFontSize(fontSize);
            int fontWeight = 400;
            if (readOptionalInt(node, "fontWeight", fontWeight)) area->setFontWeight(fontWeight);
            const sol::object tcObj = node["textColor"];
            if (tcObj.valid() && tcObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(tcObj, c, outError)) return nullptr;
                area->setTextColor(c);
            }
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(bgObj, c, outError)) return nullptr;
                area->setBackgroundColor(c);
            }
            float bw = 1.0f;
            std::uint32_t bc = 0xFF374151u;
            bool hasBorder = readOptionalFloat(node, "borderWidth", bw);
            const sol::object bcObj = node["borderColor"];
            if (bcObj.valid() && bcObj.get_type() != sol::type::nil) {
                if (!parseColorObject(bcObj, bc, outError)) return nullptr;
                hasBorder = true;
            }
            if (hasBorder) area->setBorder(bw, bc);
            float radius = 6.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) area->setBorderRadius(radius);
            int padX = 10, padY = 8;
            if (readOptionalInt(node, "paddingX", padX) | readOptionalInt(node, "paddingY", padY)) {
                area->setPadding(padX, padY);
            }
            const sol::object onEditedObj = node["onEdited"];
            if (onEditedObj.valid() && onEditedObj.get_type() != sol::type::nil) {
                if (onEditedObj.get_type() != sol::type::function) {
                    outError = "TextArea 'onEdited' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(onEditedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                area->setOnEdited([uiPtr, idx](const std::string& text) {
                    uiPtr->invokeTypedCallback(idx, "onEdited", text);
                });
            }
            widget = std::move(area);
        } else if (typeName == "ToggleSwitch") {
            auto sw = std::make_unique<ToggleSwitch>();
            const sol::object checkedObj = node["checked"];
            if (checkedObj.is<bool>()) sw->setChecked(checkedObj.as<bool>(), false);
            std::uint32_t offColor = 0xFF374151u;
            std::uint32_t onColor = 0xFF3B82F6u;
            bool hasTrack = false;
            const sol::object offObj = node["offColor"];
            if (offObj.valid() && offObj.get_type() != sol::type::nil) {
                if (!parseColorObject(offObj, offColor, outError)) return nullptr;
                hasTrack = true;
            }
            const sol::object onObj = node["onColor"];
            if (onObj.valid() && onObj.get_type() != sol::type::nil) {
                if (!parseColorObject(onObj, onColor, outError)) return nullptr;
                hasTrack = true;
            }
            if (hasTrack) sw->setTrackColors(offColor, onColor);
            const sol::object thumbObj = node["thumbColor"];
            if (thumbObj.valid() && thumbObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(thumbObj, c, outError)) return nullptr;
                sw->setThumbColor(c);
            }
            const sol::object onChangedObj = node["onChanged"];
            if (onChangedObj.valid() && onChangedObj.get_type() != sol::type::nil) {
                if (onChangedObj.get_type() != sol::type::function) {
                    outError = "ToggleSwitch 'onChanged' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(onChangedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                sw->setOnChanged([uiPtr, idx](bool checked) {
                    uiPtr->invokeTypedCallback(idx, "onChanged", checked);
                });
            }
            widget = std::move(sw);
        } else if (typeName == "Slider") {
            auto slider = std::make_unique<Slider>();
            float minVal = 0.0f, maxVal = 100.0f, step = 0.0f;
            readOptionalFloat(node, "min", minVal);
            readOptionalFloat(node, "max", maxVal);
            readOptionalFloat(node, "step", step);
            slider->setRange(minVal, maxVal, step);
            float val = minVal;
            if (readOptionalFloat(node, "value", val)) slider->setValue(val, false);
            const sol::object trackObj = node["trackColor"];
            if (trackObj.valid() && trackObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(trackObj, c, outError)) return nullptr;
                slider->setTrackColor(c);
            }
            const sol::object fillObj = node["fillColor"];
            if (fillObj.valid() && fillObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(fillObj, c, outError)) return nullptr;
                slider->setFillColor(c);
            }
            const sol::object thumbObj = node["thumbColor"];
            if (thumbObj.valid() && thumbObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(thumbObj, c, outError)) return nullptr;
                slider->setThumbColor(c);
            }
            const sol::object onChangedObj = node["onChanged"];
            if (onChangedObj.valid() && onChangedObj.get_type() != sol::type::nil) {
                if (onChangedObj.get_type() != sol::type::function) {
                    outError = "Slider 'onChanged' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(onChangedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                slider->setOnChanged([uiPtr, idx](float value) {
                    uiPtr->invokeTypedCallback(idx, "onChanged", value);
                });
            }
            widget = std::move(slider);
        } else if (typeName == "ResizeHandle") {
            auto handle = std::make_unique<ResizeHandle>();
            std::uint32_t idle = 0xFF374151u;
            std::uint32_t hover = 0xFF60A5FAu;
            bool hasBarColor = false;
            const sol::object idleObj = node["barColor"];
            if (idleObj.valid() && idleObj.get_type() != sol::type::nil) {
                if (!parseColorObject(idleObj, idle, outError)) return nullptr;
                hasBarColor = true;
            }
            const sol::object hoverObj = node["hoverColor"];
            if (hoverObj.valid() && hoverObj.get_type() != sol::type::nil) {
                if (!parseColorObject(hoverObj, hover, outError)) return nullptr;
                hasBarColor = true;
            }
            if (hasBarColor) handle->setBarColor(idle, hover);
            const sol::object movedObj = node["onDragMoved"];
            if (movedObj.valid() && movedObj.get_type() != sol::type::nil) {
                if (movedObj.get_type() != sol::type::function) {
                    outError = "ResizeHandle 'onDragMoved' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(movedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                handle->setOnDragMoved([uiPtr, idx](int deltaY) {
                    uiPtr->invokeTypedCallback(idx, "onDragMoved", deltaY);
                });
            }
            const sol::object finishedObj = node["onDragFinished"];
            if (finishedObj.valid() && finishedObj.get_type() != sol::type::nil) {
                if (finishedObj.get_type() != sol::type::function) {
                    outError = "ResizeHandle 'onDragFinished' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(finishedObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                handle->setOnDragFinished([uiPtr, idx]() { uiPtr->invokeCallback(idx); });
            }
            const sol::object dblObj = node["onDoubleClicked"];
            if (dblObj.valid() && dblObj.get_type() != sol::type::nil) {
                if (dblObj.get_type() != sol::type::function) {
                    outError = "ResizeHandle 'onDoubleClicked' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(dblObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                handle->setOnDoubleClicked([uiPtr, idx]() { uiPtr->invokeCallback(idx); });
            }
            widget = std::move(handle);
        } else if (typeName == "Popup") {
            auto popup = std::make_unique<Popup>();
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t bgra = 0;
                if (!parseColorObject(bgObj, bgra, outError)) return nullptr;
                popup->setBackgroundColor(bgra);
            }
            const sol::object gradObj = node["linearGradient"];
            if (gradObj.valid() && gradObj.get_type() != sol::type::nil) {
                if (gradObj.get_type() != sol::type::table) {
                    outError = "Popup 'linearGradient' must be a table.";
                    return nullptr;
                }
                float angle = 160.0f;
                std::uint32_t s = 0, e = 0;
                if (!parseGradientTable(gradObj.as<sol::table>(), angle, s, e, outError)) return nullptr;
                popup->setLinearGradient(angle, s, e);
            }
            float radius = 10.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) popup->setBorderRadius(radius);
            float bw = 1.0f;
            std::uint32_t bc = 0xFF3E4656u;
            bool hasBorder = readOptionalFloat(node, "borderWidth", bw);
            const sol::object bcObj = node["borderColor"];
            if (bcObj.valid() && bcObj.get_type() != sol::type::nil) {
                if (!parseColorObject(bcObj, bc, outError)) return nullptr;
                hasBorder = true;
            }
            if (hasBorder) popup->setBorder(bw, bc);
            int pad = 12;
            if (readOptionalInt(node, "padding", pad)) popup->setPadding(pad);
            const sol::object dismissOutsideObj = node["dismissOnOutsideClick"];
            if (dismissOutsideObj.is<bool>()) popup->setDismissOnOutsideClick(dismissOutsideObj.as<bool>());
            const sol::object onDismissObj = node["onDismiss"];
            if (onDismissObj.valid() && onDismissObj.get_type() != sol::type::nil) {
                if (onDismissObj.get_type() != sol::type::function) {
                    outError = "Popup 'onDismiss' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(onDismissObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                popup->setOnDismiss([uiPtr, idx]() { uiPtr->invokeCallback(idx); });
            }
            widget = std::move(popup);
        } else if (typeName == "ProgressBar") {
            auto bar = std::make_unique<ProgressBar>();
            float ratio = 0.0f;
            if (readOptionalFloat(node, "ratio", ratio)) bar->setRatio(ratio);
            float radius = 4.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) bar->setBorderRadius(radius);
            const sol::object trackObj = node["trackColor"];
            if (trackObj.valid() && trackObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(trackObj, c, outError)) return nullptr;
                bar->setTrackColor(c);
            }
            const sol::object fillObj = node["fillColor"];
            if (fillObj.valid() && fillObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(fillObj, c, outError)) return nullptr;
                bar->setFillColor(c);
            }
            const sol::object gradObj = node["fillGradient"];
            if (gradObj.valid() && gradObj.get_type() != sol::type::nil) {
                if (gradObj.get_type() != sol::type::table) {
                    outError = "ProgressBar 'fillGradient' must be a table.";
                    return nullptr;
                }
                float angle = 0.0f;
                std::uint32_t s = 0, e = 0;
                if (!parseGradientTable(gradObj.as<sol::table>(), angle, s, e, outError)) return nullptr;
                bar->setFillGradient(angle, s, e);
            }
            widget = std::move(bar);
        } else if (typeName == "TimelineCanvas") {
            auto timeline = std::make_unique<TimelineCanvas>();
            float zoom = 1.0f;
            if (readOptionalFloat(node, "zoomFactor", zoom)) timeline->setZoomFactor(zoom);
            float radius = 8.0f;
            if (readOptionalFloat(node, "borderRadius", radius)) timeline->setBorderRadius(radius);
            const sol::object bgObj = node["backgroundColor"];
            if (bgObj.valid() && bgObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(bgObj, c, outError)) return nullptr;
                timeline->setBackgroundColor(c);
            }
            const sol::object mcObj = node["markerColor"];
            if (mcObj.valid() && mcObj.get_type() != sol::type::nil) {
                std::uint32_t c = 0;
                if (!parseColorObject(mcObj, c, outError)) return nullptr;
                timeline->setMarkerColor(c);
            }
            float bw = 1.0f;
            std::uint32_t bc = 0xFF2D3542u;
            bool hasBorder = readOptionalFloat(node, "borderWidth", bw);
            const sol::object bcObj = node["borderColor"];
            if (bcObj.valid() && bcObj.get_type() != sol::type::nil) {
                if (!parseColorObject(bcObj, bc, outError)) return nullptr;
                hasBorder = true;
            }
            if (hasBorder) timeline->setBorder(bw, bc);
            const sol::object blocksObj = node["blocks"];
            if (blocksObj.valid() && blocksObj.get_type() != sol::type::nil) {
                if (blocksObj.get_type() != sol::type::table) {
                    outError = "TimelineCanvas 'blocks' must be an array table.";
                    return nullptr;
                }
                std::vector<TimelineBlock> blocks;
                if (!parseTimelineBlocks(blocksObj.as<sol::table>(), blocks, outError)) return nullptr;
                timeline->setBlocks(std::move(blocks));
            }
            const sol::object markersObj = node["markers"];
            if (markersObj.valid() && markersObj.get_type() != sol::type::nil) {
                if (markersObj.get_type() != sol::type::table) {
                    outError = "TimelineCanvas 'markers' must be an array table.";
                    return nullptr;
                }
                std::vector<TimelineMarker> markers;
                if (!parseTimelineMarkers(markersObj.as<sol::table>(), markers, outError)) return nullptr;
                timeline->setMarkers(std::move(markers));
            }
            const sol::object hoverObj = node["onBlockHover"];
            if (hoverObj.valid() && hoverObj.get_type() != sol::type::nil) {
                if (hoverObj.get_type() != sol::type::function) {
                    outError = "TimelineCanvas 'onBlockHover' must be a function.";
                    return nullptr;
                }
                const std::size_t idx = callbacks.size();
                callbacks.push_back(hoverObj.as<sol::protected_function>());
                LoadedUi* uiPtr = this;
                timeline->setOnBlockHover([uiPtr, idx](const TimelineBlock* block) {
                    uiPtr->invokeBlockHoverCallback(idx, block);
                });
            }
            widget = std::move(timeline);
        } else {
            outError = "Unknown widget type '" + typeName + "'.";
            return nullptr;
        }

        if (!id.empty()) {
            widget->setId(id);
            widgetsById.emplace(id, widget.get());
        }

        // Common P1.1 layout constraints & visual properties across all widgets.
        int explicitW = 0, explicitH = 0;
        if (typeName != "Image" && typeName != "List") {
            if (readOptionalInt(node, "width", explicitW)) widget->setExplicitWidth(explicitW);
            if (readOptionalInt(node, "height", explicitH)) widget->setExplicitHeight(explicitH);
        } else {
            if (readOptionalInt(node, "width", explicitW)) widget->setExplicitWidth(explicitW);
            if (readOptionalInt(node, "height", explicitH)) widget->setExplicitHeight(explicitH);
        }

        int minW = 0, minH = 0, maxW = 0, maxH = 0;
        bool hasMin = readOptionalInt(node, "minWidth", minW) | readOptionalInt(node, "minHeight", minH);
        bool hasMax = readOptionalInt(node, "maxWidth", maxW) | readOptionalInt(node, "maxHeight", maxH);
        if (hasMin) widget->setMinSize(minW, minH);
        if (hasMax) widget->setMaxSize(maxW, maxH);

        float stretchX = 0.0f, stretchY = 0.0f;
        if (readOptionalFloat(node, "horizontalStretch", stretchX)) widget->setHorizontalStretch(stretchX);
        if (readOptionalFloat(node, "verticalStretch", stretchY)) widget->setVerticalStretch(stretchY);

        const sol::object visibleObj = node["visible"];
        if (visibleObj.is<bool>()) widget->setVisible(visibleObj.as<bool>());

        const sol::object posModeObj = node["position"];
        if (posModeObj.valid() && posModeObj.get_type() != sol::type::nil) {
            if (posModeObj.get_type() != sol::type::string) {
                outError = "Widget 'position' must be 'flow' or 'absolute'.";
                return nullptr;
            }
            const std::string mode = posModeObj.as<std::string>();
            if (mode == "absolute") {
                widget->setPositionMode(PositionMode::Absolute);
            } else if (mode == "flow") {
                widget->setPositionMode(PositionMode::Flow);
            } else {
                outError = "Unknown Widget position mode '" + mode + "'.";
                return nullptr;
            }
        }
        int posX = widget->getPositionX();
        int posY = widget->getPositionY();
        bool hasPos = readOptionalInt(node, "x", posX);
        hasPos |= readOptionalInt(node, "y", posY);
        if (hasPos) widget->setPosition(posX, posY);

        int zIndex = widget->getZIndex();
        if (readOptionalInt(node, "zIndex", zIndex)) widget->setZIndex(zIndex);

        const sol::object tooltipObj = node["tooltip"];
        if (tooltipObj.get_type() == sol::type::string) widget->setTooltip(tooltipObj.as<std::string>());

        float opacity = 1.0f;
        if (readOptionalFloat(node, "opacity", opacity)) widget->setOpacity(opacity);

        float offsetX = 0.0f, offsetY = 0.0f;
        bool hasOffset = readOptionalFloat(node, "offsetX", offsetX);
        hasOffset |= readOptionalFloat(node, "offsetY", offsetY);
        if (hasOffset) widget->setOffset(offsetX, offsetY);

        const sol::object clipObj = node["clip"];
        if (clipObj.is<bool>()) widget->setClipsChildren(clipObj.as<bool>());

        const sol::object childrenObj = node["children"];
        if (childrenObj.valid() && childrenObj.get_type() != sol::type::nil) {
            if (childrenObj.get_type() != sol::type::table) {
                outError = "Widget 'children' field must be an array table.";
                return nullptr;
            }
            const sol::table childrenTable = childrenObj.as<sol::table>();
            const std::size_t childCount = childrenTable.size();
            for (std::size_t i = 1; i <= childCount; ++i) {
                const sol::object childObj = childrenTable[i];
                if (childObj.get_type() != sol::type::table) {
                    outError = "Child #" + std::to_string(i) + " of '" + typeName + "' must be a table.";
                    return nullptr;
                }
                std::unique_ptr<Widget> child = parseWidgetNode(childObj.as<sol::table>(), outError);
                if (!child) return nullptr;
                widget->addChild(std::move(child));
            }
        }

        return widget;
    }
};

UiRuntime::UiRuntime() : imageCache_(std::make_unique<ImageCache>()) {}

UiRuntime::~UiRuntime() {
    unload();
}

void UiRuntime::registerFunction(std::string name, ScriptFunction callback, ScriptFunctionMeta meta) {
    registerFunction("app", std::move(name), std::move(callback), std::move(meta));
}

void UiRuntime::registerFunction(
    std::string tableName,
    std::string name,
    ScriptFunction callback,
    ScriptFunctionMeta meta) {
    for (auto& entry : registeredFunctions_) {
        if (entry.tableName == tableName && entry.name == name) {
            entry.callback = std::move(callback);
            entry.meta = std::move(meta);
            return;
        }
    }
    registeredFunctions_.push_back({std::move(tableName), std::move(name), std::move(callback), std::move(meta)});
}

void UiRuntime::registerValue(std::string name, ScriptValue value, std::string description) {
    registerValue("app", std::move(name), std::move(value), std::move(description));
}

void UiRuntime::registerValue(
    std::string tableName,
    std::string name,
    ScriptValue value,
    std::string description) {
    for (auto& entry : registeredValues_) {
        if (entry.tableName == tableName && entry.name == name) {
            entry.value = std::move(value);
            entry.description = std::move(description);
            return;
        }
    }
    registeredValues_.push_back({std::move(tableName), std::move(name), std::move(value), std::move(description)});
}

void UiRuntime::clearRegistrations() {
    registeredFunctions_.clear();
    registeredValues_.clear();
}

namespace {

std::string inferLuaTypeName(const ScriptValue& value) {
    if (value.isNil()) return "nil";
    if (value.isBool()) return "boolean";
    if (value.isInt()) return "integer";
    if (value.isDouble()) return "number";
    if (value.isString()) return "string";
    if (const ScriptArray* arr = value.asArray()) {
        if (arr->empty()) {
            return "any[]";
        }
        const std::string elemType = inferLuaTypeName((*arr)[0]);
        for (std::size_t i = 1; i < arr->size(); ++i) {
            if (inferLuaTypeName((*arr)[i]) != elemType) {
                return "any[]";
            }
        }
        return elemType + "[]";
    }
    if (value.isMap()) return "table";
    return "any";
}

void appendDocComment(std::ostringstream& oss, const std::string& description) {
    if (description.empty()) {
        return;
    }
    std::istringstream lines(description);
    std::string line;
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        oss << "---" << line << '\n';
    }
}

} // namespace

bool UiRuntime::writeLuaTypeStubs(const std::string& outputPath) const {
    if (outputPath.empty()) {
        return false;
    }

    // Collect distinct table names in stable registration order.
    std::vector<std::string> tables;
    auto addTable = [&](const std::string& name) {
        if (std::find(tables.begin(), tables.end(), name) == tables.end()) {
            tables.push_back(name);
        }
    };
    for (const auto& v : registeredValues_) addTable(v.tableName);
    for (const auto& f : registeredFunctions_) addTable(f.tableName);

    std::ostringstream oss;
    oss << "---@meta\n";
    oss << "-- Auto-generated by Brute from host-registered values and functions.\n";
    oss << "-- Do not edit by hand; re-run your application to regenerate.\n\n";

    for (const std::string& tableName : tables) {
        oss << tableName << " = " << tableName << " or {}\n\n";

        for (const auto& v : registeredValues_) {
            if (v.tableName != tableName) {
                continue;
            }
            appendDocComment(oss, v.description);
            oss << "---@type " << inferLuaTypeName(v.value) << '\n';
            oss << tableName << '.' << v.name << " = nil\n\n";
        }

        for (const auto& f : registeredFunctions_) {
            if (f.tableName != tableName) {
                continue;
            }
            appendDocComment(oss, f.meta.description);
            std::ostringstream paramNames;
            if (!f.meta.params.empty()) {
                for (std::size_t i = 0; i < f.meta.params.size(); ++i) {
                    const auto& p = f.meta.params[i];
                    const std::string pName = p.name.empty() ? ("arg" + std::to_string(i + 1)) : p.name;
                    const std::string pType = p.type.empty() ? "any" : p.type;
                    oss << "---@param " << pName << ' ' << pType << '\n';
                    if (i > 0) paramNames << ", ";
                    paramNames << pName;
                }
            } else if (f.meta.description.empty() && f.meta.returnType == "any") {
                oss << "---@param ... any\n";
                paramNames << "...";
            }
            const std::string retType = f.meta.returnType.empty() ? "any" : f.meta.returnType;
            oss << "---@return " << retType << '\n';
            oss << "function " << tableName << '.' << f.name << '(' << paramNames.str() << ") end\n\n";
        }
    }

    const std::string content = oss.str();
    const std::filesystem::path target(outputPath);

    // Avoid rewriting unchanged files so editor watchers don't flicker.
    if (std::filesystem::exists(target)) {
        std::ifstream existing(target, std::ios::binary);
        if (existing) {
            std::ostringstream cur;
            cur << existing.rdbuf();
            if (cur.str() == content) {
                return true;
            }
        }
    }

    if (target.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(target.parent_path(), ec);
    }

    std::ofstream out(target, std::ios::binary | std::ios::trunc);
    if (!out) {
        logLuaError("writeLuaTypeStubs: failed to open '" + outputPath + "' for writing.");
        return false;
    }
    out.write(content.data(), static_cast<std::streamsize>(content.size()));
    return out.good();
}

void UiRuntime::addModulePath(std::string directoryPath) {
    if (directoryPath.empty()) {
        return;
    }
    modulePaths_.push_back(std::move(directoryPath));
}

void UiRuntime::setBeforeTeardownCallback(BeforeTeardownCallback callback) {
    beforeTeardown_ = std::move(callback);
}

std::unique_ptr<UiRuntime::LoadedUi> UiRuntime::createCandidateState() const {
    auto candidate = std::make_unique<LoadedUi>();
    candidate->imageCache = imageCache_.get();
    candidate->lua.open_libraries(
        sol::lib::base,
        sol::lib::table,
        sol::lib::string,
        sol::lib::math,
        sol::lib::utf8,
        sol::lib::package);

    if (!modulePaths_.empty()) {
        sol::table pkg = candidate->lua["package"];
        std::string path = pkg["path"].get_or<std::string>("");
        for (const std::string& dir : modulePaths_) {
            path = dir + "/?.lua;" + path;
        }
        pkg["path"] = path;
    }

    candidate->registerBuiltInUiApi();

    for (const auto& entry : registeredValues_) {
        sol::table target = getOrCreateNamedTable(candidate->lua, entry.tableName);
        target[entry.name] = scriptValueToLua(candidate->lua, entry.value);
    }

    for (const auto& entry : registeredFunctions_) {
        if (!entry.callback) {
            continue;
        }
        sol::table target = getOrCreateNamedTable(candidate->lua, entry.tableName);
        ScriptFunction fn = entry.callback;
        sol::state* luaPtr = &candidate->lua;
        target[entry.name] = [fn = std::move(fn), luaPtr, fnName = entry.tableName + "." + entry.name](
                                 sol::variadic_args va) -> sol::object {
            std::vector<ScriptValue> args;
            args.reserve(va.size());
            for (const sol::object& arg : va) {
                args.push_back(luaObjectToScriptValue(arg));
            }
            try {
                const ScriptValue result = fn(ScriptArgs(std::move(args)));
                return scriptValueToLua(*luaPtr, result);
            } catch (const std::exception& ex) {
                logLuaError("Host function '" + fnName + "' threw exception: " + ex.what());
                return sol::make_object(*luaPtr, sol::lua_nil);
            } catch (...) {
                logLuaError("Host function '" + fnName + "' threw unknown exception.");
                return sol::make_object(*luaPtr, sol::lua_nil);
            }
        };
    }

    return candidate;
}

bool UiRuntime::parseAndBuildTree(
    LoadedUi& ui,
    const std::string& chunkName,
    const std::string& source,
    bool isFile) {
    sol::protected_function_result result =
        isFile ? ui.lua.safe_script_file(source, sol::script_pass_on_error)
               : ui.lua.safe_script(source, sol::script_pass_on_error, chunkName);

    if (!result.valid()) {
        const sol::error err = result;
        lastError_ = "Failed to execute '" + chunkName + "': " + err.what();
        logLuaError(lastError_);
        return false;
    }

    if (result.return_count() < 1 || result[0].get_type() != sol::type::table) {
        lastError_ = "UI script '" + chunkName + "' must return a root widget table.";
        logLuaError(lastError_);
        return false;
    }

    std::string parseError;
    std::unique_ptr<Widget> root = ui.parseWidgetNode(result[0].as<sol::table>(), parseError);
    if (!root) {
        lastError_ = "Failed to parse UI tree in '" + chunkName + "': " + parseError;
        logLuaError(lastError_);
        return false;
    }

    ui.root = std::move(root);
    return true;
}

bool UiRuntime::commitCandidate(std::unique_ptr<LoadedUi> candidate, const std::string& sourcePath) {
    if (activeUi_ && beforeTeardown_) {
        beforeTeardown_();
    }
    if (activeUi_) {
        activeUi_->teardown();
        activeUi_.reset();
    }

    activeUi_ = std::move(candidate);
    currentFilePath_ = sourcePath;
    lastError_.clear();

    if (activeUi_->root) {
        activeUi_->root->markLayoutDirty();
        activeUi_->root->markPaintDirty();
    }
    return true;
}

bool UiRuntime::loadFile(const std::string& filePath) {
    auto candidate = createCandidateState();
    if (!parseAndBuildTree(*candidate, filePath, filePath, true)) {
        return false;
    }
    return commitCandidate(std::move(candidate), filePath);
}

bool UiRuntime::loadString(const std::string& scriptSource, const std::string& chunkName) {
    auto candidate = createCandidateState();
    if (!parseAndBuildTree(*candidate, chunkName, scriptSource, false)) {
        return false;
    }
    return commitCandidate(std::move(candidate), chunkName);
}

bool UiRuntime::reload() {
    if (currentFilePath_.empty()) {
        return false;
    }
    return loadFile(currentFilePath_);
}

void UiRuntime::unload() {
    if (activeUi_) {
        if (beforeTeardown_) {
            beforeTeardown_();
        }
        activeUi_->teardown();
        activeUi_.reset();
    }
    currentFilePath_.clear();
}

bool UiRuntime::updateAnimations(float deltaSeconds) {
    if (!activeUi_) {
        return false;
    }
    LoadedUi* uiPtr = activeUi_.get();
    const bool animUpdated = activeUi_->animations.update(deltaSeconds, [uiPtr](const std::string& id) -> Widget* {
        const auto it = uiPtr->widgetsById.find(id);
        return it != uiPtr->widgetsById.end() ? it->second : nullptr;
    });
    const bool timerFired = activeUi_->timers.update(deltaSeconds);
    return animUpdated || timerFired;
}

bool UiRuntime::hasActiveAnimations() const {
    return activeUi_ ? activeUi_->animations.hasActiveAnimations() : false;
}

bool UiRuntime::hasActiveTimers() const {
    return activeUi_ ? activeUi_->timers.hasActiveTimers() : false;
}

bool UiRuntime::isLoaded() const {
    return activeUi_ != nullptr && activeUi_->root != nullptr;
}

Widget* UiRuntime::getRoot() const {
    return activeUi_ ? activeUi_->root.get() : nullptr;
}

Widget* UiRuntime::findWidgetById(const std::string& id) const {
    if (!activeUi_) {
        return nullptr;
    }
    const auto it = activeUi_->widgetsById.find(id);
    return it != activeUi_->widgetsById.end() ? it->second : nullptr;
}

const std::string& UiRuntime::getLastError() const {
    return lastError_;
}

const std::string& UiRuntime::getCurrentFilePath() const {
    return currentFilePath_;
}

} // namespace Brute
