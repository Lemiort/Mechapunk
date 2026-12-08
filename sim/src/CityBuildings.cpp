#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/BuildingForm.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk::sim::city_build {

namespace {
constexpr double kTypicalResidents = 45.0;
// Habitats this central or more have penthouses on top.
constexpr double kLuxuryCentrality = 0.3;

template <typename T>
const T& Pick(std::span<const T> items, Pcg32& random) {
    return items[random.UniformInt(0, static_cast<std::uint32_t>(items.size() - 1))];
}

// Store kinds in the order habitats get them, the ones robots cannot do
// without first, so even a small city can repair and charge its robots.
constexpr std::array kStoreOrder{
    RoomKind::RepairShop, RoomKind::ChargingBay, RoomKind::Diner,
    RoomKind::Clinic,     RoomKind::Bar,         RoomKind::Arcade,
    RoomKind::Shop,       RoomKind::BlackMarket};

std::uint32_t RentPercent(ApartmentClass kind) {
    switch (kind) {
        case ApartmentClass::OneBedroom: return 150;
        case ApartmentClass::TwoBedroom: return 240;
        case ApartmentClass::Penthouse: return 600;
        default: return 100;
    }
}

std::string_view RoomLabel(ApartmentClass kind) {
    switch (kind) {
        case ApartmentClass::Dorm: return "Dorm Room";
        case ApartmentClass::Studio: return "Studio";
        case ApartmentClass::OneBedroom: return "Flat";
        case ApartmentClass::TwoBedroom: return "Two-Bedroom Flat";
        case ApartmentClass::Penthouse: return "Penthouse";
        default: return "Apartment";
    }
}
// The height of a workplace of `kind` and `id` that holds `count`
// workspaces: the lowest whose floors, shaped by the style that height gets,
// have room for them all. `perFloor` says how many one floor holds.
template <typename PerFloor>
std::uint32_t FloorsFor(BuildingKind kind, EntityId id, std::size_t count,
                        PerFloor perFloor) {
    // No floor holds more than one with both arms whole does, so the search
    // starts at the height that many would need.
    const std::size_t most =
        std::max<std::size_t>(1, perFloor(FloorPlate{.bays = {6, 6, 3, 3}}));
    const auto lowest = static_cast<std::uint32_t>(std::max<std::size_t>(1, count / most));
    for (std::uint32_t floors = lowest;; ++floors) {
        const BuildingStyle style = StyleOf(kind, id, floors);
        std::size_t room = 0;
        for (std::uint32_t floor = 0; floor < floors; ++floor) {
            room += perFloor(PlateOf(kind, style, id, floors, floor));
        }
        if (room >= count) {
            return floors;
        }
    }
}

// Puts the workspaces, in order, on the floors of `building` (its height and
// style already set), filling each floor before the next.
template <typename PerFloor>
void PlaceWorkspaces(Building& building, std::vector<Room>& workspaces, PerFloor perFloor) {
    std::size_t next = 0;
    for (std::uint32_t floor = 0; floor < building.floors && next < workspaces.size(); ++floor) {
        const std::uint32_t here = perFloor(PlateOf(building, floor));
        for (std::uint32_t index = 0; index < here && next < workspaces.size(); ++index) {
            workspaces[next].floor = floor;
            building.rooms.push_back(std::move(workspaces[next++]));
        }
    }
}
}  // namespace

// Ground-floor stores and homes above. A dormitory is dorm rooms on every
// floor; other habitats have studios low down, flats above, two-bedroom
// flats near the top, and in the middle of the city penthouses on top.
// Store kinds rotate through every venue kind so each city has some of each.
Building MakeHabitat(const CityParams& params, Pcg32& random,
                     std::vector<std::uint32_t>& buildingsAt,
                     EntityIdAllocator& ids, std::uint32_t number,
                     std::uint32_t& storeRotation, bool dormitory) {
    Building building{.id = ids.Allocate(),
                      .name = std::format("{} {}", dormitory ? "Dormitory" : "Hab Block", number),
                      .kind = BuildingKind::Habitat,
                      .entrance = RandomNodeInColumns(params, random, 0,
                                                      dormitory ? params.gridSize / 4
                                                                : params.gridSize / 2,
                                                      buildingsAt),
                      .floors = 1,
                      .shift = {},
                      .rooms = {}};
    const double centrality =
        Centrality(building.entrance, params.gridSize) * Urbanity(params.residents);
    const std::uint32_t floors = random.UniformInt(Lerp(static_cast<std::uint32_t>(params.city.minFloors), static_cast<std::uint32_t>(params.city.minCentralFloors), centrality),
                                                   Lerp(static_cast<std::uint32_t>(params.city.maxFloors), static_cast<std::uint32_t>(params.city.maxCentralFloors), centrality));
    // The style comes first: its plates decide what each floor holds. A
    // generated dormitory keeps `StyleOf`'s style until S6 replaces the
    // plates with the architect's units (task S5a: only the seed dormitory
    // carries `BuildingStyle::Dorm` for now).
    building.floors = floors + 1;
    building.style = StyleOf(building.kind, building.id, building.floors);
    // The lot the style's rules and this corner's centrality give (S4a).
    const Lot lot = LotFor(building.kind, building.style, building.floors,
                           building.id, centrality);
    building.lotWidth = lot.width;
    building.lotDepth = lot.depth;
    std::vector<ApartmentClass> classes;
    std::vector<std::uint32_t> homes;
    const bool luxury = !dormitory && centrality >= kLuxuryCentrality;
    for (std::uint32_t floor = 1; floor <= floors; ++floor) {
        ApartmentClass wanted = ApartmentClass::TwoBedroom;
        if (dormitory) {
            wanted = ApartmentClass::Dorm;
        } else if (luxury && floor + 2 > floors) {
            wanted = ApartmentClass::Penthouse;
        } else if (floor * 3 <= floors) {
            wanted = ApartmentClass::Studio;
        } else if (floor * 3 <= floors * 2) {
            wanted = ApartmentClass::OneBedroom;
        }
        const FloorPlate plate = PlateOf(building, floor);
        classes.push_back(FitClass(plate, wanted));
        homes.push_back(HomesOn(plate, classes.back()));
    }
    std::uint32_t residents = 0;
    for (std::size_t index = 0; index < classes.size(); ++index) {
        residents += homes[index] * Sleeps(classes[index]);
    }
    const std::uint32_t stores = random.UniformInt(static_cast<std::uint32_t>(params.city.minStores), static_cast<std::uint32_t>(params.city.maxStores)) +
                                 (residents >= static_cast<std::uint32_t>(params.city.residentsForExtraStore) ? 1 : 0);
    const double kAverageStores = (static_cast<std::uint32_t>(params.city.minStores) + static_cast<std::uint32_t>(params.city.maxStores)) / 2.0;
    const double capacityScale =
        std::max(1.0, (static_cast<double>(residents) * kAverageStores) /
                          (kTypicalResidents * static_cast<double>(stores)));
    // The ground floor has room for so many side by side; the draws above are
    // made all the same.
    const std::uint32_t opened = std::min(stores, StoresOn(PlateOf(building, 0)));
    for (std::uint32_t store = 0; store < opened; ++store) {
        const RoomKind kind = kStoreOrder.at(storeRotation++ % kStoreOrder.size());
        const VenueRules& rules = *FindVenueRules(kind);
        const std::uint32_t capacity =
            random.UniformInt(rules.minCapacity, rules.maxCapacity);
        building.rooms.push_back(
            {.id = ids.Allocate(),
             .name = std::string{Pick(VenueNames(kind), random)},
             .kind = kind,
             .floor = 0,
             .capacity = static_cast<std::uint32_t>(
                 std::lround(static_cast<double>(capacity) * capacityScale))});
    }
    const std::uint32_t baseRent = random.UniformInt(static_cast<std::uint32_t>(params.city.minBaseRent), static_cast<std::uint32_t>(params.city.maxBaseRent));
    for (std::uint32_t floor = 1; floor <= floors; ++floor) {
        const ApartmentClass kind = classes[floor - 1];
        const std::uint32_t perFloor = homes[floor - 1];
        for (std::uint32_t index = 0; index < perFloor; ++index) {
            building.rooms.push_back(
                {.id = ids.Allocate(),
                 .name = perFloor == 1 ? std::format("{} {}", RoomLabel(kind), floor)
                                       : std::format("{} {}-{:02}", RoomLabel(kind), floor, index + 1),
                 .kind = RoomKind::Apartment,
                 .floor = floor,
                 .capacity = Sleeps(kind),
                 .rent = kind == ApartmentClass::Dorm
                             ? static_cast<std::uint32_t>(params.city.dormRent) + (floor / 4)
                             : (baseRent + floor) * RentPercent(kind) / 100,
                 .apartmentClass = kind});
        }
    }
    return building;
}

Building MakeWorkplace(const CityParams& params, Pcg32& random,
                       std::vector<std::uint32_t>& buildingsAt,
                       EntityIdAllocator& ids,
                       std::array<std::uint32_t, kWorkplaceTypes.size()>& counts) {
    const std::uint32_t typeIndex = random.UniformInt(
        0, static_cast<std::uint32_t>(kWorkplaceTypes.size() - 1));
    const WorkplaceType& type = kWorkplaceTypes.at(typeIndex);
    Building building{
        .id = ids.Allocate(),
        .name = std::format("{} {}", type.name, ++counts.at(typeIndex)),
        .kind = BuildingKind::Workplace,
        .entrance = RandomNodeInColumns(params, random, params.gridSize / 2,
                                        params.gridSize - 1, buildingsAt),
        .floors = 1,
        .shift = type.shift,
        .rooms = {}};
    const double centrality =
        Centrality(building.entrance, params.gridSize) * Urbanity(params.residents);
    const std::uint32_t jobs =
        random.UniformInt(Lerp(static_cast<std::uint32_t>(params.city.minWorkplaceJobs), static_cast<std::uint32_t>(params.city.minCentralJobs), centrality),
                          Lerp(static_cast<std::uint32_t>(params.city.maxWorkplaceJobs), static_cast<std::uint32_t>(params.city.maxCentralJobs), centrality));
    std::vector<Room> workspaces;
    std::uint32_t staffed = 0;
    for (std::uint32_t index = 0; staffed < jobs; ++index) {
        const std::uint32_t size = std::min(
            jobs - staffed,
            random.UniformInt(static_cast<std::uint32_t>(params.city.minWorkspaceSize), static_cast<std::uint32_t>(params.city.maxWorkspaceSize)));
        workspaces.push_back({.id = ids.Allocate(),
                              .name = std::format("{} {}", type.workspace, index + 1),
                              .kind = RoomKind::Workspace,
                              .floor = 0,
                              .capacity = size});
        staffed += size;
    }
    // An office tower gives each workspace a whole wing; other workplaces
    // put as many on a floor as it holds, up to the setting.
    const bool tower = jobs >= static_cast<std::uint32_t>(params.city.towerJobs);
    const auto perFloor = [&](const FloorPlate& plate) {
        return tower ? WingsOn(plate)
                     : std::min(WorkspacesOn(plate),
                                static_cast<std::uint32_t>(params.city.workspacesPerFloor));
    };
    building.floors = FloorsFor(building.kind, building.id, workspaces.size(), perFloor);
    building.style = StyleOf(building.kind, building.id, building.floors);
    // The lot the style's rules and this corner's centrality give (S4a).
    const Lot lot = LotFor(building.kind, building.style, building.floors,
                           building.id, centrality);
    building.lotWidth = lot.width;
    building.lotDepth = lot.depth;
    PlaceWorkspaces(building, workspaces, perFloor);
    return building;
}

Building MakeSeedDormitory(const CityParams& params, Pcg32& random,
                           std::vector<std::uint32_t>& buildingsAt,
                           EntityIdAllocator& ids, NodeId node) {
    ++buildingsAt.at(node.value);
    const auto floors = static_cast<std::uint32_t>(params.city.seedDormFloors);
    Building building{.id = ids.Allocate(),
                      .name = "Dormitory 1",
                      .kind = BuildingKind::Habitat,
                      .entrance = node,
                      .floors = floors + 1,
                      .shift = {},
                      .rooms = {}};
    for (const RoomKind kind : {RoomKind::ChargingBay, RoomKind::Diner}) {
        const VenueRules& rules = *FindVenueRules(kind);
        building.rooms.push_back(
            {.id = ids.Allocate(),
             .name = std::string{Pick(VenueNames(kind), random)},
             .kind = kind,
             .floor = 0,
             .capacity = random.UniformInt(rules.minCapacity, rules.maxCapacity)});
    }
    // A new town's first block is a dormitory (task S5a): its beds are
    // counted on twelve dorm rooms a floor.
    building.style = BuildingStyle::Dorm;
    for (std::uint32_t floor = 1; floor <= floors; ++floor) {
        const std::uint32_t rooms = HomesOn(PlateOf(building, floor), ApartmentClass::Dorm);
        for (std::uint32_t index = 0; index < rooms; ++index) {
            building.rooms.push_back(
                {.id = ids.Allocate(),
                 .name = std::format("{} {}-{:02}", RoomLabel(ApartmentClass::Dorm), floor,
                                     index + 1),
                 .kind = RoomKind::Apartment,
                 .floor = floor,
                 .capacity = Sleeps(ApartmentClass::Dorm),
                 .rent = static_cast<std::uint32_t>(params.city.dormRent) + (floor / 4),
                 .apartmentClass = ApartmentClass::Dorm});
        }
    }
    return building;
}

Building MakeSeedWorkshop(const CityParams& params, Pcg32& random,
                          std::vector<std::uint32_t>& buildingsAt,
                          EntityIdAllocator& ids, NodeId node) {
    ++buildingsAt.at(node.value);
    // An assembly line: the plainest of the workplace types.
    constexpr std::size_t kWorkshopType = 1;
    const WorkplaceType& type = kWorkplaceTypes.at(kWorkshopType);
    Building building{.id = ids.Allocate(),
                      .name = "Workshop 1",
                      .kind = BuildingKind::Workplace,
                      .entrance = node,
                      .floors = 1,
                      .shift = type.shift,
                      .rooms = {}};
    const auto count = static_cast<std::uint32_t>(params.city.seedWorkspaces);
    std::vector<Room> workspaces;
    for (std::uint32_t index = 0; index < count; ++index) {
        workspaces.push_back({.id = ids.Allocate(),
                              .name = std::format("{} {}", type.workspace, index + 1),
                              .kind = RoomKind::Workspace,
                              .floor = 0,
                              .capacity = random.UniformInt(
                                  static_cast<std::uint32_t>(params.city.minWorkspaceSize),
                                  static_cast<std::uint32_t>(params.city.maxWorkspaceSize))});
    }
    const auto perFloor = [&](const FloorPlate& plate) {
        return std::min(WorkspacesOn(plate),
                        static_cast<std::uint32_t>(params.city.workspacesPerFloor));
    };
    building.floors = FloorsFor(building.kind, building.id, workspaces.size(), perFloor);
    building.style = StyleOf(building.kind, building.id, building.floors);
    // The lot the style's rules and the seed town's corner give, by the
    // same expression the generators use for their centrality (S4a).
    const double centrality =
        Centrality(node, params.gridSize) * Urbanity(params.residents);
    const Lot lot = LotFor(building.kind, building.style, building.floors,
                           building.id, centrality);
    building.lotWidth = lot.width;
    building.lotDepth = lot.depth;
    PlaceWorkspaces(building, workspaces, perFloor);
    return building;
}

}  // namespace mechapunk::sim::city_build
