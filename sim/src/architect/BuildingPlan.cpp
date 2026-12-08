// A game building as the building kit's params, and its lot. See
// BuildingPlan.hpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk {
namespace {

// The game's storey height, in meters: what the view's kFloorHeight and
// the old floor plans' kFloorHeightMeters carry (task S4a keeps the number
// here, with the plan it belongs to).
constexpr float kPlanFloorHeight = 3.2F;

bool HasDorms(const sim::Building& building) {
    return std::ranges::any_of(building.rooms, [](const sim::Room& room) {
        return room.floor == 1 && room.apartmentClass == sim::ApartmentClass::Dorm;
    });
}

// The lab style whose rules a building's lot is read from: PlanStyleOf's
// mapping, but without the rooms' dorm check, which LotFor cannot see - a
// dorm habitat's style is still a home style until task S5a makes dorms a
// style of their own.
LabStyle RulesStyleOf(sim::BuildingKind kind, sim::BuildingStyle style) noexcept {
    using enum sim::BuildingStyle;
    if (kind == sim::BuildingKind::Workplace) {
        switch (style) {
            case Shed: return LabStyle::Shed;
            case Skyscraper: return LabStyle::Skyscraper;
            default: return LabStyle::OfficeTower;
        }
    }
    switch (style) {
        case Slab: return LabStyle::Slab;
        case Setback: return LabStyle::Setback;
        case Terraced: return LabStyle::Terraced;
        case Gallery: return LabStyle::Gallery;
        case PointTower: return LabStyle::PointTower;
        case Skyscraper: return LabStyle::Skyscraper;
        case TwinTowers: return LabStyle::TwinTowers;
        case Shed: return LabStyle::Slab;  // A habitat is never a shed.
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

LabStyle PlanStyleOf(const sim::Building& building) {
    if (building.kind == sim::BuildingKind::Workplace) {
        using enum sim::BuildingStyle;
        switch (building.style) {
            case Shed: return LabStyle::Shed;
            case Skyscraper: return LabStyle::Skyscraper;
            default: return LabStyle::OfficeTower;
        }
    }
    if (HasDorms(building)) {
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
    params.podiumFloors = std::min(params.podiumFloors, std::max(1U, params.floors / 3));
    params.interiors = false;
    // doorX stays unset: the kit centres the portal on the front block.
    return params;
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
    const auto side = [share](int least) {
        const int most = std::max(least, static_cast<int>(kLotCornerMeters));
        const int pick = static_cast<int>(
            std::lround(static_cast<double>(least) +
                        share * static_cast<double>(most - least)));
        return std::clamp(pick, least, most);
    };
    return {.width = static_cast<std::uint32_t>(side(rules.minWidth)),
            .depth = static_cast<std::uint32_t>(side(rules.minDepth))};
}

}  // namespace mechapunk
