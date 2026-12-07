#pragma once

// A game building as the building kit's params (task S, step S1): the lab's
// style for the building's kind and style, the game's 26 by 22 m lot, its
// floors at the game's storey height and the front door at the lobby.

#include "BuildingKit.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// The lab style a building is drawn in: a habitat of dorm rooms is a dorm,
// other homes keep their style; offices are office towers, but for sheds
// and skyscrapers.
[[nodiscard]] LabStyle LabStyleOf(const sim::Building& building);
// The kit's params for a building; the same building gives the same params.
[[nodiscard]] KitParams KitOf(const sim::Building& building);

}  // namespace mechapunk
