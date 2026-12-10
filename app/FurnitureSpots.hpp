#pragma once

// Where a room's robots stand once its unit is furnished (task S6, step
// S6c): the spots of a room that saves a plan unit come from the furniture
// pieces the re-plan laid in its unit, not from the plate layout's own
// spots.

#include <cstdint>

#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {

// Replaces the spots of every room of `plan` that saves a plan unit with
// spots on its unit's furniture: lying on the beds, sitting on the seats,
// standing at the working furniture, the room's remaining occupants on the
// unit's free floor 0.6 m apart, and the venue's staff behind its counters
// (the last `staffSpots` spots). A room's spots keep their order - a bed
// first and a seat after, as `homeWalk` and `SpotFor` read them, for a unit
// that holds a bed; a studio whose bed placement failed keeps its seats.
// Rooms without a unit keep the spots the plate layout gave them. `floor` is
// the floor `plan` lays out; the pieces come from the re-plan's read of it,
// and the sim rooms from `building`.
void PatchFloorSpots(FloorPlan& plan, const sim::Building& building,
                     const InteriorReplan& replan, std::uint32_t floor);

}  // namespace mechapunk
