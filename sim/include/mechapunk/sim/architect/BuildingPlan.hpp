#pragma once

// A game building as the building kit's params, and the lot it stands on
// (task S, steps S1 and S4a): the lab's style for the building's kind and
// style, the building's own saved lot, its floors at the game's storey
// height. `LotFor` picks that lot where generation makes a building and
// where construction raises one: the style's rules' least plus a share of
// the corner's room up to 32 m, so every style keeps its corners clear of
// the street and of each other.

#include <cstdint>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

namespace mechapunk {

// The most a corner of a street intersection has room for, in meters
// (task S4): a building's lot never goes past it on either axis.
inline constexpr std::uint32_t kLotCornerMeters = 32;

// The lab style a building is drawn in: a habitat of dorm rooms is a dorm,
// other homes keep their style; offices are office towers, but for sheds
// and skyscrapers.
[[nodiscard]] LabStyle PlanStyleOf(const sim::Building& building);

// The kit's params for a building: the building's own lot, its floors at
// the game's storey height, the kit's own defaults for the rest; the same
// building gives the same params.
[[nodiscard]] KitParams PlanParamsOf(const sim::Building& building);

// A building's lot in whole meters.
struct Lot {
    std::uint32_t width{};  // Along the street.
    std::uint32_t depth{};  // Back from the street.

    bool operator==(const Lot&) const = default;
};

// The lot a building of `kind` and `style` stands on: the style's rules'
// least width and depth plus a share of the room up to `kLotCornerMeters`,
// the share half the building's id's hash (mapped 0 to 1) and half
// `centrality` (0 to 1), rounded to whole meters. Never under the style's
// least and never over the corner's 32 m. `floors` plays no part: a lot is
// read once, where the building is made, and a site's lot must not move
// while its floors rise. The hash is written out, never `std::hash`, so
// one seed gives one city on every machine (rule 1).
[[nodiscard]] Lot LotFor(sim::BuildingKind kind, sim::BuildingStyle style,
                         std::uint32_t floors, sim::EntityId id,
                         double centrality) noexcept;

}  // namespace mechapunk
