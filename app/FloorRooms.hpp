#pragma once

// A floor's rooms as the view draws them (task S6, steps S6c and S6f): each
// sim room on the unit of the re-plan it stands in, its spots on that unit's
// furniture.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace mechapunk {

// The rooms of `floor` of `building`, in the building's room order, read
// off `replan`: each in the unit `RoomUnitsOf` gives it - its tile the
// unit's rectangle, lot-centred - or, where no unit is left for it, in the
// floor's core. Its spots: lying on the unit's beds, sitting on its seats,
// standing at its working furniture, the room's remaining occupants on the
// unit's free floor 0.6 m apart, and the venue's staff behind its counters
// (the last `staffSpots` spots); in a home a bed at 2i and a
// seat at 2i+1 for its i-th sleeper, as `homeWalk` and `SpotFor` read them
// (REQ-332). Every spot stands on the floor
// the cutaway draws (the kit's massing). A replan read without pieces - a
// building that is not open - gives no spots at all.
[[nodiscard]] std::vector<RoomPlan> RoomsOfFloor(const sim::Building& building,
                                                 const InteriorReplan& replan, std::uint32_t floor);

// The rectangles of the kit's massing that hold `floor` - the floor the
// cutaway draws (S6e) - in lot-centred metres.
[[nodiscard]] std::vector<LabRect> DrawnFloorOf(const sim::Building& building, std::uint32_t floor);

// The way out of `room` on `floor` the view walks (task S6, steps S6d and
// S6f), over `replan`: from spot `spot` of the room - a spot past the last,
// its door - out of the unit it stands in (`WayOut`), or, where no unit is
// left for it, from the spot to its floor's core and on (`WayFromCore`).
// Lot-centred metres. Nothing where the floor holds no plan.
// REQ-098
[[nodiscard]] std::vector<NavPoint> WayOutOf(const InteriorReplan& replan, std::uint32_t floor,
                                             const RoomPlan& room, std::size_t spot);

}  // namespace mechapunk
