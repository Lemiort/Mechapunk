#pragma once

// Constants and helpers shared by the source files that implement World.
// Private to the World*.cpp, Behaviour.cpp, Generation.cpp, Residents.cpp,
// Describe.cpp and Validation.cpp parts of World: never include it from
// anywhere else.

#include "mechapunk/sim/World.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <expected>
#include <format>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "Names.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {
namespace world_detail {

// Needs change every this many minutes (task E, step E2). Every need effect
// in the game (activities, venues, clinic wear, mending) is written per ten
// minutes; an update applies `kPeriodScale` times that, so a day's totals
// stay what they were.
// REQ-089
constexpr Tick kNeedPeriod = 30;
constexpr std::int32_t kPeriodScale = static_cast<std::int32_t>(kNeedPeriod / 10);

// REQ-090
// Robots talk every this many minutes, as before task E.
constexpr Tick kSocialPeriod = 10;

// How many minutes the scoring of outings counts effects in.
constexpr Tick kScoringPeriod = 10;

// Need changes per ten minutes of each activity; visits add venue effects.
// Resting at home does not wear a robot down.
constexpr NeedEffects kResting{.charge = 25, .condition = 0, .social = -3,
                               .fun = -2};

// What is left of a visit's gains for a guest the place could not serve.
// REQ-322
constexpr NeedEffects UnservedEffects(NeedEffects effects, std::int64_t percent) {
    for (std::int32_t* gain : {&effects.charge, &effects.condition, &effects.social, &effects.fun}) {
        *gain = *gain > 0 ? static_cast<std::int32_t>(*gain * percent / 100) : *gain;
    }
    return effects;
}

}  // namespace world_detail
using namespace world_detail;

// The lists of the gangs, the chronicle and the projects, checked on load
// (ValidationRecords.cpp).
[[nodiscard]] std::expected<void, std::string> ValidateRecords(const WorldState& state);
// What of a robot can be checked without the city: its days off, needs, body
// and hands (ValidationRobot.cpp).
[[nodiscard]] std::expected<void, std::string> ValidateRobotItself(const Robot& robot);
// Goods, their books and where they are (ValidationTrade.cpp).
[[nodiscard]] std::expected<void, std::string> ValidateTrade(const WorldState& state);
}  // namespace mechapunk::sim
