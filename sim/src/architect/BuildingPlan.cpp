// A game building as the building kit's params, and its lot. See
// BuildingPlan.hpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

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
        case Factory: return LabStyle::Slab;
    }
    return LabStyle::Slab;
}

// The eight venue styles of the lab (task S8b).
bool IsVenueStyle(LabStyle style) noexcept {
    switch (style) {
        case LabStyle::Mall:
        case LabStyle::MiniMarket:
        case LabStyle::Cinema:
        case LabStyle::Theater:
        case LabStyle::PoliceStation:
        case LabStyle::Hospital:
        case LabStyle::Warehouse:
        case LabStyle::Factory: return true;
        default: return false;
    }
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

KitParams PlanParamsOf(const sim::Building& building) {
    KitParams params = DefaultsOf(PlanStyleOf(building));
    params.lotWidth = static_cast<int>(building.lotWidth);
    params.lotDepth = static_cast<int>(building.lotDepth);
    params.floors = std::max(1U, building.floors);
    params.seed = building.id.value;
    params.floorHeight = kPlanFloorHeight;
    params.interiors = false;
    // doorX stays unset: the kit centres the portal on the front block.
    // The lab's own params, clamped as the lab clamps them (the podium, the
    // wings): the city draws the building the lab designs, and the plan its
    // rooms are read from (`HabitatPlanParams`) stands in the same massing.
    return Clamped(params);
}

Lot LotFor(sim::BuildingKind kind, sim::BuildingStyle style,
           std::uint32_t /*floors*/, sim::EntityId id,
           double centrality) noexcept {
    const StyleRules& rules = RulesOf(RulesStyleOf(kind, style));
    const double share =
        (static_cast<double>(LotHash(id)) /
             static_cast<double>(std::numeric_limits<std::uint64_t>::max())) *
            0.5 +
        centrality * 0.5;
    // One axis of the lot: the style's least, plus the share of the room
    // left up to the corner's most. A style whose least is already past
    // the corner (the game's styles never are) keeps its least.
    // The venue styles (task S8b) also keep to their own most: a mini-market
    // never grows past its 18 x 14 m, a police station is one fixed lot. The
    // home and office styles keep the corner's most as ever.
    const bool venue = IsVenueStyle(RulesStyleOf(kind, style));
    const auto side = [share, venue](int least, int ownMost) {
        const int corner = static_cast<int>(kLotCornerMeters);
        const int most = std::max(least, venue ? std::min(ownMost, corner) : corner);
        const int pick = static_cast<int>(
            std::lround(static_cast<double>(least) +
                        share * static_cast<double>(most - least)));
        return std::clamp(pick, least, most);
    };
    return {.width = static_cast<std::uint32_t>(side(rules.minWidth, rules.maxWidth)),
            .depth = static_cast<std::uint32_t>(side(rules.minDepth, rules.maxDepth))};
}

}  // namespace mechapunk
