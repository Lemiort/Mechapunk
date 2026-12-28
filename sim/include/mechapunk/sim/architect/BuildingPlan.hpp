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

// The lab style a building is drawn in: a habitat of dorm rooms is a dorm,
// other homes keep their style; offices are office towers, but for sheds
// and skyscrapers.
[[nodiscard]] LabStyle PlanStyleOf(const sim::Building& building);

// Whether the building kit draws and plans this style. The central station and
// the square are drawn by files of their own, and everything that reads a kit
// or a plan passes them by.
// REQ-304
[[nodiscard]] constexpr bool HasKit(sim::BuildingStyle style) noexcept {
    return style != sim::BuildingStyle::CentralStation && style != sim::BuildingStyle::Square;
}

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

// The least and the most lot a building may stand on, in whole meters: its
// drawn style's rules (`PlanStyleOf`) and, for a habitat, its interior's
// too (`HabitatInteriorStyle`: a dormitory plans as the lab's dorm, a
// skyscraper's homes as a point tower), so the plan always stands inside
// the shell drawn round it. Where the two disagree the overlap is taken,
// and an overlap that is empty keeps the larger least.
struct LotRange {
    std::uint32_t minWidth{};
    std::uint32_t maxWidth{};
    std::uint32_t minDepth{};
    std::uint32_t maxDepth{};
};
[[nodiscard]] LotRange LotRangeOf(const sim::Building& building);

// The lot `building` stands on, read off its id, kind, style and name (a
// dormitory's name makes it one): `LotRangeOf`'s least width and depth plus
// a share of the room up to its most (task X, decision D4 of X8), the share
// half the building's id's hash (mapped 0 to 1) and half `centrality` (0 to
// 1), rounded to whole meters. Its floors and lot play no part: a lot is read
// once, where the building is made, and a site's lot must not move while its
// floors rise. The hash is written out, never `std::hash`, so one seed gives
// one city on every machine (rule 1).
// REQ-123
// REQ-172
[[nodiscard]] Lot LotFor(const sim::Building& building, double centrality);

}  // namespace mechapunk
