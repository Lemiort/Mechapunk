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

namespace mechapunk {

// The plan unit one room of a floor stands in (task S6, step S6f): none
// where the floor holds no unit for it.
struct RoomUnit {
    sim::EntityId room;
    std::optional<std::uint32_t> unit;
};

// The unit each room of `plan`'s floor stands in, in the building's room
// order. A room's saved `unit` is kept when its space fits the room - a home
// unit for an apartment, a shop or an open workspace zone for any other room
// - and no earlier room of the floor holds it already. Every other room - a
// workplace's workspaces, crew rooms and site offices save none, and a
// ground-floor room keeps a stale index through the kind changes of
// `CloseUnit`/`OpenUnit` - takes the floor's next free open zone
// (`WorkspaceZonesOfFloor`'s order), then its next free shop, in room order:
// a workplace's workspaces stand in the zones `WorkspaceRoomsOfFloor` cut
// them from, in order. An apartment takes no unit but its own. No save
// change: everything is read off the saved rooms and the re-plan.
[[nodiscard]] std::vector<RoomUnit> RoomUnitsOf(const sim::Building& building,
                                                const LabFloorPlan& plan);

// The rooms of `floor` of `building`, in the building's room order, read
// off `replan`: each in the unit `RoomUnitsOf` gives it - its tile the
// unit's rectangle, lot-centred - or, where no unit is left for it, in the
// floor's core. Its spots: lying on the unit's beds, sitting on its seats,
// standing at its working furniture, the room's remaining occupants on the
// unit's free floor 0.6 m apart, and the venue's staff behind its counters
// (the last `staffSpots` spots); a bed first and a seat after, as
// `homeWalk` and `SpotFor` read them, for a unit that holds a bed - a studio
// whose bed placement failed keeps its seats. Every spot stands on the floor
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
