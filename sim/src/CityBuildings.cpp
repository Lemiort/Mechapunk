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
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim::city_build {

namespace {
constexpr double kTypicalResidents = 45.0;
// The homes a generated habitat's plan cuts, studio to three bedrooms (S5b).
constexpr std::array<std::uint16_t, 4> kHabitatDemand{40, 30, 20, 10};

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

// Ground-floor stores and homes read off the architect's plan (S5b): the
// plan's home units become the rooms and the ground floor's shopfront units
// the stores, a dormitory's plan being dorm rooms. Store kinds rotate
// through every venue kind so each city has some of each.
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
    // The plan the homes and the ground floor's shops are read off (S5b). A
    // dormitory's floors are dorm rooms, so its plan is the lab's dorm; a
    // skyscraper's lab interior is offices with no homes at all, so the point
    // tower's interior - which cuts homes - is read instead. The building
    // keeps its own style for the lot and the view; only this read changes.
    KitParams plan = HabitatPlanParams(building, kHabitatDemand);
    if (dormitory) {
        plan.style = LabStyle::Dorm;
        plan = Clamped(plan);
    }
    const LabInterior interior = PlanInterior(plan);
    // The residents the plan's homes sleep and the ground floor's shop units,
    // read off the plan before the draws below: the store count follows the
    // residents and the stores open on the shop units. The homes are the very
    // `HomesOfFloor` homes `RoomsOfPlan` makes after the draws - the plan can
    // pack more units on a floor than the view draws frames for, and a room
    // the view cannot draw has no way for its robot.
    std::uint32_t residents = 0;
    std::vector<std::uint32_t> shopUnits;
    for (std::size_t index = 0; index < interior.floors.size(); ++index) {
        const LabFloorPlan& floorPlan = interior.floors[index];
        if (index == 0) {
            for (std::size_t unit = 0; unit < floorPlan.units.size(); ++unit) {
                if (IsShop(floorPlan.units[unit].kind)) {
                    shopUnits.push_back(static_cast<std::uint32_t>(unit));
                }
            }
        }
        for (const auto& home : HomesOfFloor(building, floorPlan,
                                             static_cast<std::uint32_t>(index))) {
            residents += Sleeps(home.second);
        }
    }
    const std::uint32_t stores = random.UniformInt(static_cast<std::uint32_t>(params.city.minStores), static_cast<std::uint32_t>(params.city.maxStores)) +
                                 (residents >= static_cast<std::uint32_t>(params.city.residentsForExtraStore) ? 1 : 0);
    const double kAverageStores = (static_cast<std::uint32_t>(params.city.minStores) + static_cast<std::uint32_t>(params.city.maxStores)) / 2.0;
    const double capacityScale =
        std::max(1.0, (static_cast<double>(residents) * kAverageStores) /
                          (kTypicalResidents * static_cast<double>(stores)));
    // The ground floor's shopfront units are the stores' rooms; the draws
    // above are made all the same.
    const std::uint32_t opened =
        std::min(stores, static_cast<std::uint32_t>(shopUnits.size()));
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
                 std::lround(static_cast<double>(capacity) * capacityScale)),
             .unit = shopUnits.at(store)});
    }
    // The shopfront units the stores did not take stand empty, as `CloseUnit`
    // leaves a closed venue (Units.cpp).
    for (std::size_t store = opened; store < shopUnits.size(); ++store) {
        building.rooms.push_back(
            {.id = ids.Allocate(),
             .name = "Empty Unit",
             .kind = RoomKind::VacantStore,
             .floor = 0,
             .unit = shopUnits.at(store)});
    }
    const std::uint32_t baseRent = random.UniformInt(static_cast<std::uint32_t>(params.city.minBaseRent), static_cast<std::uint32_t>(params.city.maxBaseRent));
    // The homes read off the plan (S5b): no draw - every draw above is made,
    // in the order generation has always made them. `RoomsOfPlan` hands back
    // the shopfront units too; the read above already collected them.
    std::vector<std::uint32_t> groundFloorShops;
    RoomsOfPlan(building, interior, baseRent,
                static_cast<std::uint32_t>(params.city.dormRent), ids,
                building.rooms, groundFloorShops);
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
    // A new town's first block is a dormitory (task S5a); its beds are read
    // off the lab's dorm plan (S5b), which the building's own `Dorm` style
    // selects - the demand is the habitats', which a dorm's plan ignores. The
    // ground floor's shopfront units stand empty: the seed town has its
    // charging bay and diner, no shops. No market rent is drawn - a dorm
    // room's rent is the housing office's.
    building.style = BuildingStyle::Dorm;
    const LabInterior interior =
        PlanInterior(HabitatPlanParams(building, kHabitatDemand));
    std::vector<std::uint32_t> shopUnits;
    RoomsOfPlan(building, interior, 0,
                static_cast<std::uint32_t>(params.city.dormRent), ids,
                building.rooms, shopUnits);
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
