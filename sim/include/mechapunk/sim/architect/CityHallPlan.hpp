#pragma once

// REQ-304
// City Hall inside, in lot meters (LabPlan.hpp): the entrance hall four floors
// high with the grand stair, and the two halls over the offices of the towers.
// The plan (LabInteriorCivic.cpp), the pieces (LabInteriorCivicRooms.cpp) and
// the robots' ways (PlanWays.cpp) read the same numbers.

#include <cstdint>

#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// The towers' floors of offices end here: over them the council chamber (west)
// and the ceremony hall (east), a foyer between them.
inline constexpr std::uint32_t kCityHallHallFloor = 29;
// The entrance hall reaches up through this many floors.
inline constexpr std::uint32_t kCityHallEntranceFloors = 4;
inline constexpr LabRect kCityHallEntrance{33.0F, 57.0F, 34.0F, 60.0F};
// The mayor's floor: the lowest over the wall with the emblem.
inline constexpr std::uint32_t kCityHallMayorFloor = 8;
// Clerks at the counters of one side of the entrance.
inline constexpr std::uint32_t kCityHallCounters = 12;

// The grand stair: one wide flight from the entrance hall up to a landing level
// with the first floor, and from it a flight to each side up to the second.
struct GrandStair {
    int risers{18};  // Of each flight, one storey high.
    float tread{0.36F};
    LabRect flight{41.0F, 49.0F, 38.0F, 44.48F};   // Its foot at z1.
    LabRect landing{41.0F, 49.0F, 34.0F, 38.0F};
    LabRect west{34.52F, 41.0F, 34.0F, 38.0F};     // Its head at x0.
    LabRect east{49.0F, 55.48F, 34.0F, 38.0F};     // Its head at x1.
    // Where those who take the lift walk past it, on the ground floor.
    float pastX{51.5F};
};
inline constexpr GrandStair kGrandStair{};

}  // namespace mechapunk
