#pragma once

#include <Brute/Export.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace Brute {

struct ScriptValue;
using ScriptArray = std::vector<ScriptValue>;
using ScriptMap = std::unordered_map<std::string, ScriptValue>;

// Scripting-engine-agnostic value type used to exchange data between the host
// C++ application and UI scripts without exposing Lua or sol2 headers.
struct BRUTE_API ScriptValue {
    using Storage = std::variant<
        std::monostate,
        bool,
        std::int64_t,
        double,
        std::string,
        ScriptArray,
        ScriptMap>;

    Storage data;

    ScriptValue() = default;
    ScriptValue(std::nullptr_t) : data(std::monostate{}) {}
    ScriptValue(bool value) : data(value) {}
    ScriptValue(int value) : data(static_cast<std::int64_t>(value)) {}
    ScriptValue(std::int64_t value) : data(value) {}
    ScriptValue(double value) : data(value) {}
    ScriptValue(float value) : data(static_cast<double>(value)) {}
    ScriptValue(const char* value) : data(std::string(value ? value : "")) {}
    ScriptValue(std::string value) : data(std::move(value)) {}
    ScriptValue(ScriptArray value) : data(std::move(value)) {}
    ScriptValue(ScriptMap value) : data(std::move(value)) {}

    bool isNil() const { return std::holds_alternative<std::monostate>(data); }
    bool isBool() const { return std::holds_alternative<bool>(data); }
    bool isInt() const { return std::holds_alternative<std::int64_t>(data); }
    bool isDouble() const { return std::holds_alternative<double>(data); }
    bool isNumber() const { return isInt() || isDouble(); }
    bool isString() const { return std::holds_alternative<std::string>(data); }
    bool isArray() const { return std::holds_alternative<ScriptArray>(data); }
    bool isMap() const { return std::holds_alternative<ScriptMap>(data); }

    bool asBool(bool fallback = false) const {
        if (const auto* v = std::get_if<bool>(&data)) return *v;
        return fallback;
    }

    std::int64_t asInt(std::int64_t fallback = 0) const {
        if (const auto* v = std::get_if<std::int64_t>(&data)) return *v;
        if (const auto* v = std::get_if<double>(&data)) return static_cast<std::int64_t>(*v);
        return fallback;
    }

    double asDouble(double fallback = 0.0) const {
        if (const auto* v = std::get_if<double>(&data)) return *v;
        if (const auto* v = std::get_if<std::int64_t>(&data)) return static_cast<double>(*v);
        return fallback;
    }

    std::string asString(const std::string& fallback = {}) const {
        if (const auto* v = std::get_if<std::string>(&data)) return *v;
        return fallback;
    }

    const ScriptArray* asArray() const {
        return std::get_if<ScriptArray>(&data);
    }

    const ScriptMap* asMap() const {
        return std::get_if<ScriptMap>(&data);
    }
};

// Bounds-checked argument list passed into host-registered ScriptFunction callbacks.
class BRUTE_API ScriptArgs {
public:
    ScriptArgs() = default;
    explicit ScriptArgs(std::vector<ScriptValue> values) : values_(std::move(values)) {}

    std::size_t size() const { return values_.size(); }
    bool empty() const { return values_.empty(); }

    const ScriptValue& get(std::size_t index) const {
        static const ScriptValue kNil{};
        return index < values_.size() ? values_[index] : kNil;
    }

    bool getBool(std::size_t index, bool fallback = false) const {
        return get(index).asBool(fallback);
    }

    std::int64_t getInt(std::size_t index, std::int64_t fallback = 0) const {
        return get(index).asInt(fallback);
    }

    double getDouble(std::size_t index, double fallback = 0.0) const {
        return get(index).asDouble(fallback);
    }

    std::string getString(std::size_t index, const std::string& fallback = {}) const {
        return get(index).asString(fallback);
    }

    const ScriptArray* getArray(std::size_t index) const {
        return get(index).asArray();
    }

    const ScriptMap* getMap(std::size_t index) const {
        return get(index).asMap();
    }

private:
    std::vector<ScriptValue> values_;
};

// Host C++ callback callable from UI scripts without exposing Lua or sol2 types.
using ScriptFunction = std::function<ScriptValue(const ScriptArgs&)>;

// Optional parameter metadata used when auto-generating LuaLS `---@meta` stubs.
struct BRUTE_API ScriptParam {
    std::string name;
    std::string type = "any";
};

// Optional function metadata used when auto-generating LuaLS `---@meta` stubs.
struct BRUTE_API ScriptFunctionMeta {
    std::string description;
    std::vector<ScriptParam> params;
    std::string returnType = "any";
};

} // namespace Brute
