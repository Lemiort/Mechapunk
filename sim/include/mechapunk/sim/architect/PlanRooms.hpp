#pragma once

// A habitat's rooms read off its plan (task S5b) and a workplace's (S5c):
// the homes the architect cut become the game's rooms - a plan unit's
// `LabSpace` mapped to an `ApartmentClass` - with the rent and the capacity
// of the old plate rules, and the ground floor's shopfront shops are handed
// back as plan indices for the caller to turn into stores with its own
// draws. A workplace's open zones become `Workspace` rooms of capacity read
// off the zone's area over a desk area. No randomness is drawn here: the
// caller draws before and after this call in the order it always did.

#include <array>
#include <cstdint>
#include <cstddef>
#include <string_view>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {

namespace sim::city_build {

// The demand a generated habitat's plan is cut with (S5b): studio to three
// bedrooms, the knapsack's ask for each. Declared here so the view re-plans
// a generated building with the very demand `MakeHabitat` read (task S6a);
// the definition stays in CityBuildings.cpp.
extern const std::array<std::uint16_t, 4> kHabitatDemand;

}  // namespace sim::city_build

namespace sim::construction {

// A dormitory site is a habitat whose floors are all dorm rooms; its name
// starts with `kDormitoryPrefix` (sim/src/ConstructionRules.hpp), which is
// how `raiseFloor` tells it from a hab block. Declared here so the view
// forces a raised dormitory's interior to the lab's dorm the way the raise
// does (task S6a); the definition stays in ConstructionRules.cpp.
[[nodiscard]] bool IsDormitorySite(const sim::Building& building) noexcept;

}  // namespace sim::construction

// The word a home class's rooms are named with (shared by generation and
// construction; a penthouse names itself, any other class not an apartment
// says "Apartment").
[[nodiscard]] std::string_view HomeLabelOf(sim::ApartmentClass kind) noexcept;

// The market class of a plan home unit: `DormRoom` is a dorm room, studio to
// three bedrooms are the market's Studio to Penthouse; anything else is
// `None` and becomes no room.
[[nodiscard]] sim::ApartmentClass ClassOf(LabSpace space) noexcept;

// The lab style a habitat's interior is read in: a dormitory - its style is
// the lab's own dorm - is the lab's dorm; the skyscraper reads as a point
// tower, whose interior cuts homes (a skyscraper would give office zones and
// no homes); others are the style `PlanStyleOf` gives.
[[nodiscard]] LabStyle HabitatInteriorStyle(const sim::Building& building);

// The kit params a habitat's interior is planned with: `PlanParamsOf` with
// `HabitatInteriorStyle`'s style, clamped, and the homes `demand` asks for
// each type cut against (studio to three bedrooms).
[[nodiscard]] KitParams HabitatPlanParams(const sim::Building& building,
                                          const std::array<std::uint16_t, 4>& demand);

// The home units of one floor of a plan, in plan order, as many as the floor
// holds rooms for: the ground floor's shopfront units are skipped (they stand
// as stores), and no more homes are kept than the view draws frames for - on
// the ground floor one frame per bay of the two arms less the shops standing
// in them, on a home floor one frame per `BaysOf` bays of every side of the
// plate for the class of the floor's first home. A home past those counts
// would stand in no frame and its robot would have no way out, so generation's
// resident read and `RoomsOfPlan` both use this one list.
[[nodiscard]] std::vector<std::pair<std::size_t, sim::ApartmentClass>> HomesOfFloor(
    const sim::Building& building, const LabFloorPlan& plan, std::uint32_t floor);

// The rooms of `building` read off the plan `interior` of `params` (after
// `Clamped`): a home unit on floor `f >= 1` becomes a room of
// `ClassOf`'s class - named with `HomeLabelOf` the way generation names a
// floor's homes, its rent `dormRent + floor/4` for a dorm room and
// `(baseRent + floor) * RentPercent / 100` for the rest, sleeping
// `Sleeps(class)` - in plan order per floor, floor by floor, and only the
// `HomesOfFloor` homes of each floor. The shopfront's shop units of the
// ground floor are returned, in plan order, as indices into its `units`.
// Lobby, shared kitchen, shower room and every other unit becomes no room. No
// draw from any random stream.
// REQ-127
void RoomsOfPlan(const sim::Building& building, const LabInterior& interior,
                 std::uint32_t baseRent, std::uint32_t dormRent,
                 sim::EntityIdAllocator& ids,
                 std::vector<sim::Room>& rooms,
                 std::vector<std::uint32_t>& shopUnits);

// A plan space a workplace works in: offices, workshops, production lines,
// market aisles, pallet racking and hospital wards. Meeting rooms,
// restrooms, stock and plant are not (task S5c).
// REQ-131
[[nodiscard]] constexpr bool IsWorkspaceZone(LabSpace space) {
    return space == LabSpace::Office || space == LabSpace::Workshop ||
           space == LabSpace::Production || space == LabSpace::Market ||
           space == LabSpace::Racks || space == LabSpace::Ward ||
           space == LabSpace::Counters;
}

// The indices of one floor's plan units that are a workplace's open zones
// (`IsWorkspaceZone` with the `LabEnclosure::Open` enclosure), in plan
// order.
[[nodiscard]] std::vector<std::size_t> WorkspaceZonesOfFloor(const LabFloorPlan& plan);

// The workspaces one floor of a workplace holds: the frames the view draws -
// two in an arm of five bays or more, one in a shorter one, none in an empty
// one, none at all on a machine floor (task S5c, the plate-based cap
// `HomesOfFloor` keeps, for the workplaces' rooms). A zone past those would
// stand in no frame and its robots would have no way out.
[[nodiscard]] std::uint32_t WorkspacesOnFloor(const sim::Building& building,
                                              std::uint32_t floor) noexcept;

// The open zones of one floor that become `Workspace` rooms (task S5c):
// `WorkspaceZonesOfFloor`'s list cut to `WorkspacesOnFloor` - the frames the
// view draws. Generation places its rooms from this one list, the
// construction raise reads the same, and the height search (`FloorsFor`)
// sums these zones' capacities, so the three reads agree on what a floor
// holds.
[[nodiscard]] std::vector<std::size_t> WorkspaceRoomsOfFloor(
    const sim::Building& building, const LabFloorPlan& plan);

// The places one open zone holds: its area in m² over `deskArea` (the
// setting `city.deskAreaSquareMeters`), rounded and clamped from 2 to 40.
[[nodiscard]] std::uint32_t WorkspaceCapacity(const LabUnit& zone, std::uint32_t deskArea);

// The kit params a workplace's interior is planned with: `PlanParamsOf` and
// `Clamped`, then the floors forced back to the building's height - the game's
// styles stand taller than the lab's office rule (a 45-floor point tower) and
// the plan is parametric in floors, the dorm-style override's pattern
// (`HabitatPlanParams`). No draw.
[[nodiscard]] KitParams WorkplacePlanParams(const sim::Building& building);

// The jobs a workplace of `floors` floors will have, read off a fixed-seed
// office-tower plan at that height and summed over its open zones - the wage
// estimate of a new corporation (`EmployerForNewWorkplace`) in place of the
// settings product S5c removed. No draw.
[[nodiscard]] std::uint32_t WorkplaceJobsEstimate(std::uint32_t floors,
                                                  std::uint32_t deskArea);

}  // namespace mechapunk
