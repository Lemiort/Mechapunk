#pragma once

// REQ-113
// Where a door can stand in a building's street wall: clear of the pillars
// between its bays. The robots' ways out (PlanWays.hpp) and the drawn wall
// (BuildingDoors.cpp) both go by it. Raw lot meters.

#include <cstdint>
#include <span>
#include <vector>

#include "BuildingKit.hpp"

namespace mechapunk {

// Half the width a door takes with its frame: a shop's or a home's one leaf,
// the front door's two.
inline constexpr float kDoorHalf = 0.55F;
inline constexpr float kFrontDoorHalf = 1.0F;

struct StreetSpot {
    float x{};     // The middle of the door.
    float line{};  // The outer face of the wall it is in.
};

// The spot nearest `want` for a door `half` wide each side of its middle.
[[nodiscard]] StreetSpot StreetSpotFor(const KitParams& params, float want, float half);

// The pieces with floor `open`'s panes parted at the doors in them, for the
// cutaway: a door's glass stands whole with it, that beside it is cut low.
[[nodiscard]] std::vector<KitPiece> PartedAtDoors(std::span<const KitPiece> pieces, std::uint32_t open);

}  // namespace mechapunk
