// The rooms of workplaces, malls, cinemas and theaters. See CityFitOut.hpp.

#include "CityFitOut.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <string>

#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim::city_build {

void PlaceWorkspaces(Building& building, std::string_view workspace,
                     EntityIdAllocator& ids, std::uint32_t deskArea) {
    std::uint32_t named = 0;
    std::uint32_t offices = 0;
    const LabInterior interior = PlanInterior(WorkplacePlanParams(building));
    // The plan holds the floors with rooms only (a machine floor's are not
    // there), so each plan carries the floor it stands on.
    for (const LabFloorPlan& plan : interior.floors) {
        for (const std::size_t zone : WorkspaceRoomsOfFloor(building, plan)) {
            // A factory's lines stand in its machine hall, its offices make nothing.
            // REQ-324
            const bool office = building.style == BuildingStyle::Factory && plan.units[zone].kind != LabSpace::Production;
            building.rooms.push_back({.id = ids.Allocate(),
                                      .name = office ? std::format("Works Office {}", ++offices) : std::format("{} {}", workspace, ++named),
                                      .kind = RoomKind::Workspace,
                                      .floor = plan.floor,
                                      .capacity = WorkspaceCapacity(plan.units[zone], deskArea),
                                      .unit = static_cast<std::uint32_t>(zone)});
        }
    }
}

std::vector<MallStore> MallStoresOf(const Building& building) {
    std::vector<MallStore> stores;
    std::size_t rotation = static_cast<std::size_t>(building.id.value % kStoreOrder.size());
    for (const LabFloorPlan& plan : PlanInterior(WorkplacePlanParams(building)).floors) {
        for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
            const LabSpace space = plan.units[unit].kind;
            if (IsShop(space) || space == LabSpace::Kiosk) {
                stores.push_back({.floor = plan.floor,
                                  .unit = static_cast<std::uint32_t>(unit),
                                  .kind = kStoreOrder.at(rotation++ % kStoreOrder.size())});
            }
        }
    }
    return stores;
}

void PlaceMallStores(Building& building, Pcg32& random, EntityIdAllocator& ids) {
    for (const MallStore& store : MallStoresOf(building)) {
        const VenueRules& rules = *FindVenueRules(store.kind);
        const auto names = VenueNames(store.kind);
        building.rooms.push_back(
            {.id = ids.Allocate(),
             .name = std::string{names[random.UniformInt(0, static_cast<std::uint32_t>(names.size() - 1))]},
             .kind = store.kind,
             .floor = store.floor,
             .capacity = random.UniformInt(rules.minCapacity, rules.maxCapacity),
             .unit = store.unit});
    }
}

std::vector<Room> VenueHallsOf(const Building& building, RoomKind kind, EntityIdAllocator& ids) {
    const VenueRules& rules = *FindVenueRules(kind);
    const LabSpace hall = kind == RoomKind::Cinema ? LabSpace::Cinema : LabSpace::Auditorium;
    std::vector<Room> halls;
    for (const LabFloorPlan& plan : PlanInterior(WorkplacePlanParams(building)).floors) {
        if (plan.floor >= building.floors) {
            continue;  // A hall under the roof, past the building's floors.
        }
        for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
            const LabUnit& space = plan.units[unit];
            if (space.kind != hall || space.enclosure != LabEnclosure::Open) {
                continue;
            }
            const double seats = static_cast<double>(space.rect.Width()) *
                                 static_cast<double>(space.rect.Depth()) / 10.0;
            halls.push_back({.id = ids.Allocate(),
                             .name = std::format("{} Hall {}", building.name, halls.size() + 1),
                             .kind = kind,
                             .floor = plan.floor,
                             .capacity = std::clamp(static_cast<std::uint32_t>(std::lround(seats)),
                                                    rules.minCapacity, rules.maxCapacity),
                             .unit = static_cast<std::uint32_t>(unit)});
        }
    }
    return halls;
}

}  // namespace mechapunk::sim::city_build
