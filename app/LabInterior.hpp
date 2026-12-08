#pragma once

// Turning a lab interior's plan (LabPlan.hpp) into the building lab's
// pieces (BuildingKit.hpp): the walls and the core on every floor, and the
// furniture of every room.

#include <vector>

#include "BuildingKit.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// Its walls, doors, stairs, lifts and floor finishes, in lot meters; the
// furniture too when the params' `ornaments` are on.
void BuildInterior(const KitParams& params, const LabInterior& interior, std::vector<KitPiece>& pieces);
// The furniture of every room (LabInteriorRooms.cpp).
void FurnishInterior(const KitParams& params, const LabInterior& interior, std::vector<KitPiece>& pieces);

}  // namespace mechapunk