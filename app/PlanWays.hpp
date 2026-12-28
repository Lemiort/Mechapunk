#pragma once

// The ways through a building's plan (task S6, step S6d): the points of a
// floor's stair and of its lift doors, and the way out of a unit, as pure
// geometry over the lab plan the cutaway draws - lot-centred metres with
// y = 0 on the floor.

#include <cstdint>
#include <optional>
#include <vector>

#include "Interior.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

// The stair points between two floors, down from the first to the second or
// up from it, over the plan's stair (`StairOf`): onto the stair at each
// floor, down each flight to the half landing east of the run and back to
// the floor below.
// Nothing when the floors are the same or the stair has no flight.
[[nodiscard]] std::vector<NavPoint> StairPoints(const Stair& stair, std::uint32_t from,
                                                std::uint32_t to);

// The point before each lift door of a floor, from the plan's shafts at the
// core's east end (LabInteriorWalls.cpp `Core`): one point per shaft that
// fits between the core's east wall and the stair's landing, in front of
// its door's gap toward the hall. Empty where the floor's core is too
// narrow for any shaft. A car clamps to them: `CityRoutes` already takes
// `std::min(step.car, cars - 1U)`.
[[nodiscard]] std::vector<NavPoint> LiftDoors(const KitParams& params, const LabInterior& interior,
                                              std::uint32_t floor);

// The middle of each lift's car on a floor, in the order of `LiftDoors` and
// in the same raw lot metres: where a robot riding it stands.
[[nodiscard]] std::vector<NavPoint> LiftCars(const KitParams& params, const LabInterior& interior,
                                             std::uint32_t floor);

// Where the ground floor's way from the core to the street door goes round what
// stands between them, in the same raw metres, from the core out: past City
// Hall's grand stair. Nothing in any other building.
// REQ-304
[[nodiscard]] std::vector<NavPoint> PastTheStair(const KitParams& params);

// The ground floor's way from a lift to just inside the street door, for a
// robot whose room is on `floor`, in the same raw metres: out of the core on
// its open side and round it, as those on the stairs walk.
// REQ-113
[[nodiscard]] std::vector<NavPoint> LiftWayOut(const KitParams& params, const LabInterior& interior,
                                               std::uint32_t floor);

// The hall of a floor's core, in the plan's raw lot metres (as `LiftDoors`):
// just inside the core on its corridor's side, or by an open floor's core's
// open +z side. Nothing where the floor has no plan or no core. A lift door
// stands here where the core holds no shaft.
[[nodiscard]] std::optional<NavPoint> CorePoint(const KitParams& params, const LabInterior& interior,
                                                std::uint32_t floor);

// The way out of `unit` on `floor`: from `from` (unset, the unit's door -
// its point `kDoorInside` into the unit from the middle of its `doorOnPlusZ`
// wall, turned units and all) through the floor's openings to the core,
// down the stair to the ground floor (LabInteriorWalls.cpp `LayOut` cuts
// the openings the way follows), and out to the pavement: the last point
// just outside the plan's `inside` at +z, the street face, `outside` true,
// floor 0. Ground shops leave through their own street frontage; deck
// access (a gallery) walks the deck to the core's door. Nothing when the
// floor has no plan. Every leg is split so no step is 2 m or more long.
// REQ-137
[[nodiscard]] std::vector<NavPoint> WayOut(const KitParams& params, const LabInterior& interior,
                                           std::uint32_t floor, const LabUnit& unit,
                                           std::optional<glm::vec3> from);

// Where along the street a building's front door stands, in raw lot metres: by
// the lobby where the ground floor has one, else before the core, in the glass
// of the nearest bay. Every way that leaves by the core ends here. Nothing
// where the ground floor has no core.
// REQ-113
[[nodiscard]] std::optional<float> StreetDoorOf(const KitParams& params, const LabInterior& interior);

// The way out of a room the plan has no unit for (`RoomUnitsOf` left it
// none): from the hall of `floor`'s core (`CorePoint`) down the stair and
// out the way `WayOut` leaves the core, in the same lot-centred metres. A
// floor with no core walks from its middle straight to the pavement.
// Nothing when the floor has no plan.
[[nodiscard]] std::vector<NavPoint> WayFromCore(const KitParams& params, const LabInterior& interior,
                                                std::uint32_t floor);

}  // namespace mechapunk