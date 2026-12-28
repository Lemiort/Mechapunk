#pragma once

#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk::civic {

// Leaves the core only the tiles behind the entrance hall and its stair.
void KeepCoreBehindTheStair(const KitParams& params, std::vector<char>& shared);
// The parts City Hall's floors are cut into, before zones are cut from what
// stands in each: the wings, front and back, and the strips between them.
[[nodiscard]] std::vector<kit::Rect> Regions(const KitParams& params, const kit::Rect& core);
// What an open zone in one of those parts is for.
[[nodiscard]] LabSpace SpaceOf(const KitParams& params, std::uint32_t floor, const kit::Rect& zone);
// What a tall hall is: the entrance, the council's, for ceremonies, the works of the clock.
[[nodiscard]] LabSpace HallOf(const KitParams& params, const Mass& mass);
// Walls round the halls and the mayor's office, with doors onto the foyers.
void WallRooms(const KitParams& params, LabInterior& interior);

}  // namespace mechapunk::civic
