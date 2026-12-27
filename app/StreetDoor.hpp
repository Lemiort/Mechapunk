#pragma once

// REQ-113
// A game building's params as its outside is drawn: with the front door, and
// those of the ground floor's shops, homes and halls, where the robots of its
// plan step out (PlanWays.hpp), so nobody walks through a wall.

#include "BuildingKit.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

[[nodiscard]] KitParams DrawnParamsOf(const sim::Building& building);

}  // namespace mechapunk
