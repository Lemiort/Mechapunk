// A game building as the building kit's params. See GameKit.hpp.

#include "GameKit.hpp"

#include <algorithm>

#include "Interior.hpp"
#include "Plates.hpp"
#include "mechapunk/sim/BuildingForm.hpp"

namespace mechapunk {
namespace {

// The game's lot: 26 m along the street, 22 m back from it (the plates of
// Plates.hpp, centred on the building).
constexpr int kLotWidth = 26;
constexpr int kLotDepth = 22;

bool HasDorms(const sim::Building& building) {
    return std::ranges::any_of(building.rooms, [](const sim::Room& room) {
        return room.floor == 1 && room.apartmentClass == sim::ApartmentClass::Dorm;
    });
}

}  // namespace

LabStyle LabStyleOf(const sim::Building& building) {
    using enum sim::BuildingStyle;
    if (building.kind == sim::BuildingKind::Workplace) {
        switch (building.style) {
            case Shed: return LabStyle::Shed;
            case Skyscraper: return LabStyle::Skyscraper;
            default: return LabStyle::OfficeTower;
        }
    }
    if (HasDorms(building)) {
        return LabStyle::Dorm;
    }
    switch (building.style) {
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

KitParams KitOf(const sim::Building& building) {
    KitParams params = DefaultsOf(LabStyleOf(building));
    params.lotWidth = kLotWidth;
    params.lotDepth = kLotDepth;
    params.floors = std::max(1U, building.floors);
    params.seed = building.id.value;
    params.floorHeight = kFloorHeightMeters;
    params.podiumFloors = std::min(params.podiumFloors, std::max(1U, params.floors / 3));
    params.interiors = false;
    // The lobby door of the game's floor plans, from the plate's middle to
    // the lot's west end.
    params.doorX = CoreMiddle(sim::CoreOf(building.style)) + (static_cast<float>(kLotWidth) * 0.5F);
    return params;
}

}  // namespace mechapunk
