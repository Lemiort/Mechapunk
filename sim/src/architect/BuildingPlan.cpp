// A game building as the building kit's params, and its lot. See
// BuildingPlan.hpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk {
namespace {

// The game's storey height, in meters: what the view's kFloorHeight and
// the old floor plans' kFloorHeightMeters carry (task S4a keeps the number
// here, with the plan it belongs to).
constexpr float kPlanFloorHeight = 3.2F;

// The lab style whose rules a building's lot is read from: PlanStyleOf's
// mapping, which LotFor cannot see the rooms of.
LabStyle RulesStyleOf(sim::BuildingKind kind, sim::BuildingStyle style) noexcept {
    using enum sim::BuildingStyle;
    // The venue buildings' styles (task S8c) stand under the venue kind.
    if (style == Cinema) {
        return LabStyle::Cinema;
    }
    if (style == Theater) {
        return LabStyle::Theater;
    }
    if (style == CityHall) {
        return LabStyle::CityHall;
    }
    if (kind == sim::BuildingKind::Workplace) {
        switch (style) {
            case Shed: return LabStyle::Shed;
            case Skyscraper: return LabStyle::Skyscraper;
            case Mall: return LabStyle::Mall;
            case MiniMarket: return LabStyle::MiniMarket;
            case PoliceStation: return LabStyle::PoliceStation;
            case Hospital: return LabStyle::Hospital;
            case Warehouse: return LabStyle::Warehouse;
            case Factory: return LabStyle::Factory;
            default: return LabStyle::OfficeTower;
        }
    }
    switch (style) {
        case Dorm: return LabStyle::Dorm;
        case Slab: return LabStyle::Slab;
        case Setback: return LabStyle::Setback;
        case Terraced: return LabStyle::Terraced;
        case Gallery: return LabStyle::Gallery;
        case PointTower: return LabStyle::PointTower;
        case Skyscraper: return LabStyle::Skyscraper;
        case TwinTowers: return LabStyle::TwinTowers;
        // A habitat is never a shed or a venue.
        case Shed:
        case Mall:
        case MiniMarket:
        case PoliceStation:
        case Hospital:
        case Warehouse:
        case Cinema:
        case Theater:
        case CityHall:
        case CentralStation:
        case Square:
        case Factory: return LabStyle::Slab;
    }
    return LabStyle::Slab;
}

// A hash of the building's id, written out rather than taken from
// `std::hash` - the number must be the same on every machine - in the
// manner of StyleHash in CityStyle.cpp.
std::uint64_t LotHash(sim::EntityId id) noexcept {
    std::uint64_t hash = id.value;
    hash = (hash ^ 0x9e3779b97f4a7c15ull) * 0xbf58476dca4e78bcull;
    hash ^= hash >> 33;
    hash ^= hash >> 11;
    return hash;
}

}  // namespace

// REQ-112
LabStyle PlanStyleOf(const sim::Building& building) {
    if (building.kind == sim::BuildingKind::Workplace) {
        using enum sim::BuildingStyle;
        return RulesStyleOf(building.kind, building.style);
    }
    // A dormitory wears the dorm style (task S5a), and so does a habitat
    // named a dormitory whatever its height chose: its rooms are planned as
    // the lab's dorm (`HabitatPlanParams` and the dormitory override), so its
    // shell must be the dorm's too, or the rooms stand outside a stepped or
    // towered shell (PlanFitsShellTests).
    if (building.style == sim::BuildingStyle::Dorm || sim::construction::IsDormitorySite(building)) {
        return LabStyle::Dorm;
    }
    return RulesStyleOf(building.kind, building.style);
}

// REQ-111
KitParams PlanParamsOf(const sim::Building& building) {
    KitParams params = DefaultsOf(PlanStyleOf(building));
    params.lotWidth = static_cast<int>(building.lotWidth);
    params.lotDepth = static_cast<int>(building.lotDepth);
    params.floors = std::max(1U, building.floors);
    params.seed = building.id.value;
    params.floorHeight = kPlanFloorHeight;
    params.interiors = false;
    // doorX stays unset here: the interior is planned from these params, and the
    // view sets the door by that plan (DrawnParamsOf in app/StreetDoor.hpp).
    // The lab's own params, clamped as the lab clamps them (the podium, the
    // wings): the city draws the building the lab designs, and the plan its
    // rooms are read from (`HabitatPlanParams`) stands in the same massing.
    return Clamped(params);
}

LotRange LotRangeOf(const sim::Building& building) {
    // Without a kit there are no rules to read: one size each (Centre.hpp).
    if (!HasKit(building.style)) {
        const bool square = building.style == sim::BuildingStyle::Square;
        const std::uint32_t width = square ? sim::kSquareLotMeters : sim::kStationWidthMeters;
        const std::uint32_t depth = square ? sim::kSquareLotMeters : sim::kStationDepthMeters;
        return {.minWidth = width, .maxWidth = width, .minDepth = depth, .maxDepth = depth};
    }
    const StyleRules& drawn = RulesOf(PlanStyleOf(building));
    int minWidth = drawn.minWidth;
    int maxWidth = drawn.maxWidth;
    int minDepth = drawn.minDepth;
    int maxDepth = drawn.maxDepth;
    if (building.kind == sim::BuildingKind::Habitat) {
        const StyleRules& planned = RulesOf(HabitatInteriorStyle(building));
        minWidth = std::max(minWidth, planned.minWidth);
        maxWidth = std::min(maxWidth, planned.maxWidth);
        minDepth = std::max(minDepth, planned.minDepth);
        maxDepth = std::min(maxDepth, planned.maxDepth);
    }
    return {.minWidth = static_cast<std::uint32_t>(minWidth),
            .maxWidth = static_cast<std::uint32_t>(std::max(minWidth, maxWidth)),
            .minDepth = static_cast<std::uint32_t>(minDepth),
            .maxDepth = static_cast<std::uint32_t>(std::max(minDepth, maxDepth))};
}

// REQ-149
// REQ-172
Lot LotFor(const sim::Building& building, double centrality) {
    const LotRange range = LotRangeOf(building);
    const double share =
        (static_cast<double>(LotHash(building.id)) /
             static_cast<double>(std::numeric_limits<std::uint64_t>::max())) *
            0.5 +
        centrality * 0.5;
    // One axis of the lot: the least, plus the share of the room up to the
    // most (task X, decision D4 of X8: no corner cap; a mini-market never
    // grows past its 18 x 14 m, a point tower may stand on its full plot).
    const auto side = [share](std::uint32_t least, std::uint32_t most) {
        const auto pick = static_cast<std::uint32_t>(
            std::lround(static_cast<double>(least) + share * static_cast<double>(most - least)));
        return std::clamp(pick, least, most);
    };
    return {.width = side(range.minWidth, range.maxWidth), .depth = side(range.minDepth, range.maxDepth)};
}

}  // namespace mechapunk
