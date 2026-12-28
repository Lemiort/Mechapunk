#pragma once

// A robot playing music on the central square of an evening, for whoever is
// there and for tips.
// REQ-312

#include <cstdint>
#include <expected>
#include <string>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

struct WorldState;

struct Performance {
    EntityId performer;  // A robot visiting the square.
    Tick startedAt{};
    Tick endsAt{};
    std::int64_t tips{};  // Credits given to it so far.

    bool operator==(const Performance&) const = default;
};

// Checked on load: the performer is on the square, in dry weather, and the
// music has not ended yet (ValidationCentre.cpp).
[[nodiscard]] std::expected<void, std::string> ValidatePerformance(const WorldState& state);

}  // namespace mechapunk::sim
