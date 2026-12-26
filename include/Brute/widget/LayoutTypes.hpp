#pragma once

#include <string_view>

namespace Brute {

// Main-axis alignment modes shared by box layout containers.
enum class MainAxisAlignment {
    Start,
    Center,
    End,
    SpaceBetween,
    SpaceAround,
};

inline bool parseMainAxisAlignment(std::string_view name, MainAxisAlignment& outAlignment) {
    if (name == "start") {
        outAlignment = MainAxisAlignment::Start;
        return true;
    }
    if (name == "center") {
        outAlignment = MainAxisAlignment::Center;
        return true;
    }
    if (name == "end") {
        outAlignment = MainAxisAlignment::End;
        return true;
    }
    if (name == "spaceBetween") {
        outAlignment = MainAxisAlignment::SpaceBetween;
        return true;
    }
    if (name == "spaceAround") {
        outAlignment = MainAxisAlignment::SpaceAround;
        return true;
    }
    return false;
}

} // namespace Brute
