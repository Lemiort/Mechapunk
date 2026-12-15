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

// The capital a venue needs: three days of its staff's base wages, as a new
// corporation of industry asks (Corporations.cpp).
inline constexpr std::int64_t kCapitalDays = 3;
inline constexpr std::int64_t kCreditsPerShare = 10;

inline std::int64_t CapitalFor(const Room& room, RoomKind kind) {
    const VenueRules* rules = FindVenueRules(kind);
    if (rules == nullptr) {
        return 0;
    }
    const std::int64_t perShift =
        std::max<std::int64_t>(1, room.capacity / std::max<std::uint32_t>(1, rules->staff.guestsPerWorker));
    return kCapitalDays * perShift * rules->staff.shifts * rules->staff.wage;
}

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

}  // namespace economy_detail
using namespace economy_detail;
}  // namespace mechapunk::sim
