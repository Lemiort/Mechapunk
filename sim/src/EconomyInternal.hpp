#pragma once

// Constants and helpers shared by the source files that implement the economy.
// Private to the source files that implement the economy (Economy.cpp,
// Money.cpp, Founding.cpp, VenueFirms.cpp, Units.cpp, Property.cpp,
// Settlement.cpp, EconomyStatistics.cpp): never include it from anywhere else.

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace economy_detail {

// "noodle diner" -> "Noodle Diner".
inline std::string Title(std::string_view label) {
    std::string text{label};
    bool start = true;
    for (char& letter : text) {
        if (start) {
            letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        }
        start = letter == ' ';
    }
    return text;
}

inline constexpr std::int64_t kCreditsPerShare = 10;

std::int64_t CapitalFor(const Room& room, RoomKind kind);  // VenueFirms.cpp

}  // namespace economy_detail
using namespace economy_detail;
}  // namespace mechapunk::sim
