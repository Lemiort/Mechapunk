#pragma once

// What the places of a room are before: a machine, a bench, a counter, a bed or
// a desk. Pure.
// REQ-366

#include <span>

#include "BuildingKit.hpp"
#include "Interior.hpp"

namespace mechapunk {

// Sets the `task` of each spot by the piece within an arm's length before it; at a
// desk only on the side its screen faces.
void FindTasks(std::span<Spot> spots, std::span<const KitPiece* const> furniture);

}  // namespace mechapunk
