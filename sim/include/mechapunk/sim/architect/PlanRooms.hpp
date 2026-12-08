#pragma once

// A habitat's rooms read off its plan (task S5b): the homes the architect cut
// become the game's rooms - a plan unit's `LabSpace` mapped to an
// `ApartmentClass` - with the rent and the capacity of the old plate rules,
// and the ground floor's shopfront shops are handed back as plan indices for
// the caller to turn into stores with its own draws. No randomness is drawn
// here: the caller draws before and after this call in the order it always
// did.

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
void RoomsOfPlan(const sim::Building& building, const LabInterior& interior,
                 std::uint32_t baseRent, std::uint32_t dormRent,
                 sim::EntityIdAllocator& ids,
                 std::vector<sim::Room>& rooms,
                 std::vector<std::uint32_t>& shopUnits);

}  // namespace mechapunk
