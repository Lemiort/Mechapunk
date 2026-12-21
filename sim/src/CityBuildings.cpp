#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim::city_build {

// The homes a generated habitat's plan cuts, studio to three bedrooms (S5b).
// The public architect header declares it `extern const` (task S6a) so the
// view re-plans a generated building with the very demand generation cut
// with; this definition gives it external linkage.
// REQ-130
constexpr std::array<std::uint16_t, 4> kHabitatDemand{40, 30, 20, 10};

namespace {
constexpr double kTypicalResidents = 45.0;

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

// The least height of a workplace of `kind` and `id` whose plan holds `jobs`
// places (task S5c): from one floor up, the style that height gets, the lot
// that style's rules and the corner's centrality give, and the plan read at
// that (style, lot, height) - its zones' capacities summed, only as many
// zones per floor as the view draws frames for (`WorkspaceRoomsOfFloor`), a
// zone past them would stand in no frame - the same read the building takes
// when the search stops, so the style and lot the winning height gets are
// the ones the building stands in. No draw: the style and the lot are
// hashes, and the plan reads no random stream.
//
// The search ends past the tallest height any massing allows (`StyleOf`'s
// thousand floors): taller than that a workplace stands as a slab block and
// its plan is no fuller, so no height past the bound holds more than the
// bound did. A job count past what any plan's zones can hold - the
// settings' limits can draw one, and a plan's floors stop at the lab's office
// rule however tall the building asks - is held by no height at all; then
// the workplace stands at the height that held the most places, the most a
// plan gives it, rather than climbing forever.
// REQ-095
std::uint32_t FloorsFor(BuildingKind kind, EntityId id, std::uint32_t jobs,
                        BuildingStyle& style, Lot& lot, double centrality,
                        std::uint32_t deskArea, const VenueLook* venue = nullptr) {
    // The tallest height any massing allows (CityStyle.cpp's ranges): past
    // it `StyleOf` falls back to a slab block.
    constexpr std::uint32_t kTallestMassing = 1000;
    std::uint32_t most = 0;
    std::uint32_t fullest = 1;
    BuildingStyle fullestStyle = BuildingStyle::Slab;
    Lot fullestLot{};
    // A venue stands in its own style at the floors the lab's rules give it.
    const std::uint32_t lowest = venue ? venue->minFloors : 1;
    const std::uint32_t highest = venue ? venue->maxFloors : kTallestMassing;
    if (venue) {
        // Should no height hold a place (a corner shop's plan may cut none),
        // the venue stands at its least in its own style all the same.
        fullest = lowest;
        fullestStyle = venue->style;
        fullestLot = LotFor(Building{.id = id, .kind = kind, .style = venue->style}, centrality);
    }
    for (std::uint32_t floors = lowest; floors <= highest; ++floors) {
        const BuildingStyle at = venue ? venue->style : StyleOf(kind, id, floors);
        const Lot there = LotFor(Building{.id = id, .kind = kind, .style = at}, centrality);
        const auto probe = Building{.id = EntityId{id.value},
                                    .name = "Workplace",
                                    .kind = kind,
                                    .floors = floors,
                                    .style = at,
                                    .lotWidth = there.width,
                                    .lotDepth = there.depth};
        const LabInterior interior = PlanInterior(WorkplacePlanParams(probe));
        std::uint32_t room = 0;
        for (const LabFloorPlan& plan : interior.floors) {
            for (const std::size_t zone : WorkspaceRoomsOfFloor(probe, plan)) {
                room += WorkspaceCapacity(plan.units[zone], deskArea);
            }
        }
        if (room >= jobs) {
            style = at;
            lot = there;
            return floors;
        }
        if (room > most) {
            most = room;
            fullest = floors;
            fullestStyle = at;
            fullestLot = there;
        }
    }
    style = fullestStyle;
    lot = fullestLot;
    return fullest;
}

// Puts the workspaces on the plan's open zones (task S5c): one room per
// zone, in plan order, of the zone's capacity - and only as many zones per
// floor as the view draws frames for (`WorkspaceRoomsOfFloor`). The search
// that set the height summed the same read to at least the jobs, so the
// rooms together cover what generation asked.
void PlaceWorkspaces(Building& building, std::string_view workspace,
                     EntityIdAllocator& ids, std::uint32_t deskArea) {
    std::uint32_t named = 0;
    const LabInterior interior = PlanInterior(WorkplacePlanParams(building));
    // The plan holds the floors with rooms only (a machine floor's are not
    // there), so each plan carries the floor it stands on.
    for (const LabFloorPlan& plan : interior.floors) {
        for (const std::size_t zone : WorkspaceRoomsOfFloor(building, plan)) {
            building.rooms.push_back({.id = ids.Allocate(),
                                      .name = std::format("{} {}", workspace, ++named),
                                      .kind = RoomKind::Workspace,
                                      .floor = plan.floor,
                                      .capacity = WorkspaceCapacity(plan.units[zone], deskArea)});
        }
    }
}

// A mall's venues (task Z, step Z3): every shop unit of its plan, and every
// kiosk of its food court, opens as a store, the kinds taken in
// `kStoreOrder` from a place the building's id picks, so the malls of a city
// differ; the capacity is drawn within the kind's rules, as a habitat's
// shopfront stores are.
// REQ-176
void PlaceMallStores(Building& building, Pcg32& random, EntityIdAllocator& ids) {
    const LabInterior interior = PlanInterior(WorkplacePlanParams(building));
    std::size_t rotation = static_cast<std::size_t>(building.id.value % kStoreOrder.size());
    for (const LabFloorPlan& plan : interior.floors) {
        for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
            const LabSpace space = plan.units[unit].kind;
            if (!IsShop(space) && space != LabSpace::Kiosk) {
                continue;
            }
            const RoomKind kind = kStoreOrder.at(rotation++ % kStoreOrder.size());
            const VenueRules& rules = *FindVenueRules(kind);
            building.rooms.push_back(
                {.id = ids.Allocate(),
                 .name = std::string{Pick(VenueNames(kind), random)},
                 .kind = kind,
                 .floor = plan.floor,
                 .capacity = random.UniformInt(rules.minCapacity, rules.maxCapacity),
                 .unit = static_cast<std::uint32_t>(unit)});
        }
    }
}

// The corners a building is tried at before generation calls the land
// full (task X, step X8b): `OutOfLand` then makes the city grow.
// REQ-171
constexpr std::uint32_t kPicksPerBuilding = 200;

// Puts the building on the street `FindFrontage` finds near its corner
// (task X, step X4): the frontage and the lot's rectangle taken on the
// land, so no later building's lot stands on it. The building stands where
// `EntranceOf` puts it - the edge end nearer the lot (task X, step X7c2),
// so the entrance follows the frontage whether the lot stands near the
// picked corner or far along the edge. False when no frontage fits the lot
// within `reach` edge hops; the caller then picks another corner.
// REQ-166
bool StandOnStreet(const City& city, LandMap& land, Building& building,
                   std::uint32_t reach,
                   const std::function<bool(const CityEdge&)>& street = {}) {
    const NodeId corner = building.entrance;
    const std::optional<Frontage> frontage =
        FindFrontage(city, land, corner, building.lotWidth,
                     building.lotDepth, reach, street);
    if (!frontage.has_value()) {
        return false;
    }
    building.entrance = EntranceOf(city, *frontage, building.lotWidth);
    building.frontage = *frontage;
    land.Take(LotRect(city, building.frontage, building.lotWidth,
                      building.lotDepth));
    return true;
}
}  // namespace

// Ground-floor stores and homes read off the architect's plan (S5b): the
// plan's home units become the rooms and the ground floor's shopfront units
// the stores, a dormitory's plan being dorm rooms. Store kinds rotate
// through every venue kind so each city has some of each.
Building MakeHabitat(const CityParams& params, Pcg32& random, const City& city,
                     LandMap& land,
                     EntityIdAllocator& ids, std::uint32_t number,
                     std::uint32_t& storeRotation, bool dormitory) {
    Building building{.id = ids.Allocate(),
                      .name = std::format("{} {}", dormitory ? "Dormitory" : "Hab Block", number),
                      .kind = BuildingKind::Habitat,
                      .floors = 1,
                      .shift = {},
                      .rooms = {}};
    // The corner is picked, the building's height, style and lot read off
    // it, and the building stood on the street `FindFrontage` finds near
    // it (task X, step X4), where `EntranceOf` puts it. When no frontage
    // fits the lot there the picked corner is full (task X, step X7c2) and
    // another is picked.
    for (std::uint32_t pick = 0;; ++pick) {
        if (pick == kPicksPerBuilding) {
            throw OutOfLand{};
        }
        building.entrance = RandomNodeInColumns(params, random, 0,
                                                dormitory ? params.gridSize / 4
                                                          : params.gridSize / 2);
        const double centrality =
            CentralityOf(city, building.entrance) * Urbanity(params.residents);
        const std::uint32_t floors = random.UniformInt(Lerp(static_cast<std::uint32_t>(params.city.minFloors), static_cast<std::uint32_t>(params.city.minCentralFloors), centrality),
                                                       Lerp(static_cast<std::uint32_t>(params.city.maxFloors), static_cast<std::uint32_t>(params.city.maxCentralFloors), centrality));
        // The style comes first: its plates decide what each floor holds. A
        // generated dormitory keeps `StyleOf`'s style until S6 replaces the
        // plates with the architect's units (task S5a: only the seed dormitory
        // carries `BuildingStyle::Dorm` for now).
        // REQ-125
        building.floors = floors + 1;
        building.style = StyleOf(building.kind, building.id, building.floors);
        // The lot the style's rules and this corner's centrality give (S4a).
        const Lot lot = LotFor(building, centrality);
        building.lotWidth = lot.width;
        building.lotDepth = lot.depth;
        if (StandOnStreet(city, land, building, 2)) {
            break;
        }
    }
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
    // REQ-129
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

Building MakeWorkplace(const CityParams& params, Pcg32& random, const City& city,
                       LandMap& land,
                       EntityIdAllocator& ids,
                       std::array<std::uint32_t, kWorkplaceTypes.size()>& counts) {
    const std::uint32_t typeIndex = random.UniformInt(
        0, static_cast<std::uint32_t>(kWorkplaceTypes.size() - 1));
    const WorkplaceType& type = kWorkplaceTypes.at(typeIndex);
    Building building{
        .id = ids.Allocate(),
        .name = std::format("{} {}", type.name, ++counts.at(typeIndex)),
        .kind = BuildingKind::Workplace,
        .floors = 1,
        .shift = type.shift,
        .rooms = {}};
    // The corner is picked, the jobs, height, style and lot read off it,
    // and the building stood on the street `FindFrontage` finds near it
    // (task X, step X4), where `EntranceOf` puts it; when no frontage fits
    // the lot there the picked corner is full (task X, step X7c2) and
    // another is picked, as in `MakeHabitat`.
    for (std::uint32_t pick = 0;; ++pick) {
        if (pick == kPicksPerBuilding) {
            throw OutOfLand{};
        }
        building.entrance = RandomNodeInColumns(params, random, params.gridSize / 2,
                                                params.gridSize - 1);
        const double centrality =
            CentralityOf(city, building.entrance) * Urbanity(params.residents);
        const std::uint32_t jobs =
            random.UniformInt(Lerp(static_cast<std::uint32_t>(params.city.minWorkplaceJobs), static_cast<std::uint32_t>(params.city.minCentralJobs), centrality),
                              Lerp(static_cast<std::uint32_t>(params.city.maxWorkplaceJobs), static_cast<std::uint32_t>(params.city.maxCentralJobs), centrality));
        // The size-split loop's draws stay (task S5c, decision 6): generation
        // always drew a size per workspace until the jobs were covered, and the
        // draws are made all the same, in the order generation always made them
        // - but the sizes no longer set capacity, the plan's zones do, so no
        // room is made of them.
        std::uint32_t staffed = 0;
        while (staffed < jobs) {
            staffed += std::min(
                jobs - staffed,
                random.UniformInt(static_cast<std::uint32_t>(params.city.minWorkspaceSize), static_cast<std::uint32_t>(params.city.maxWorkspaceSize)));
        }
        // The height, style and lot the least height that holds the jobs comes
        // with (S5c): the plan's open zones are the workspaces' places, so the
        // search reads the plan - the jobs are what the least height must hold -
        // and the building stands in what the winning height read.
        Lot lot{};
        building.floors = FloorsFor(building.kind, building.id, jobs,
                                    building.style, lot, centrality,
                                    static_cast<std::uint32_t>(params.city.deskAreaSquareMeters),
                                    type.venue ? &*type.venue : nullptr);
        building.lotWidth = lot.width;
        building.lotDepth = lot.depth;
        if (StandOnStreet(city, land, building, 2)) {
            break;
        }
    }
    // A mall's plan is shops and a food court, not workspaces (task Z, step
    // Z3): its shop and kiosk units open as venues robots visit, and its jobs
    // are their staff.
    if (type.venue && type.venue->style == BuildingStyle::Mall) {
        PlaceMallStores(building, random, ids);
    } else {
        PlaceWorkspaces(building, type.workspace, ids,
                        static_cast<std::uint32_t>(params.city.deskAreaSquareMeters));
    }
    return building;
}

// A cinema or a theater standing on its own lot (task S8c). The venue's
// rooms are the plan's halls: a cinema's screens (`LabSpace::Cinema`), a
// theater's auditorium (`LabSpace::Auditorium`; the stage behind it is
// scenery nobody visits), each in the plan unit it stands in, seating one
// guest for every ten square meters of it within the kind's capacities.
// The height is drawn within the style's floors, the lot is the style's
// least: the lab's rules.
Building MakeVenueBuilding(const CityParams& params, Pcg32& random,
                           const City& city, LandMap& land,
                           EntityIdAllocator& ids, RoomKind kind,
                           std::uint32_t number) {
    const bool cinema = kind == RoomKind::Cinema;
    const VenueRules& rules = *FindVenueRules(kind);
    Building building{.id = ids.Allocate(),
                      .name = std::format("{} {}", Pick(VenueNames(kind), random), number),
                      .kind = BuildingKind::Venue,
                      .floors = 1,
                      .style = cinema ? BuildingStyle::Cinema : BuildingStyle::Theater,
                      .shift = {},
                      .rooms = {}};
    // The corner is picked, the height drawn within the style's floors, the
    // lot the style's least, and the building stood on the street
    // `FindFrontage` finds near it (task X, step X4), where `EntranceOf`
    // puts it; when no frontage fits the lot there the picked corner is full
    // (task X, step X7c2) and another is picked, as in `MakeHabitat`.
    for (std::uint32_t pick = 0;; ++pick) {
        if (pick == kPicksPerBuilding) {
            throw OutOfLand{};
        }
        building.entrance = RandomNodeInColumns(params, random, 0, params.gridSize - 1);
        building.floors = cinema ? random.UniformInt(3, 4) : random.UniformInt(4, 6);
        const double centrality =
            CentralityOf(city, building.entrance) * Urbanity(params.residents);
        const Lot lot = LotFor(building, centrality);
        building.lotWidth = lot.width;
        building.lotDepth = lot.depth;
        if (StandOnStreet(city, land, building, 2)) {
            break;
        }
    }
    const LabSpace hall = cinema ? LabSpace::Cinema : LabSpace::Auditorium;
    std::uint32_t named = 0;
    const LabInterior interior = PlanInterior(WorkplacePlanParams(building));
    for (const LabFloorPlan& plan : interior.floors) {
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
            building.rooms.push_back(
                {.id = ids.Allocate(),
                 .name = std::format("{} Hall {}", building.name, ++named),
                 .kind = kind,
                 .floor = plan.floor,
                 .capacity = std::clamp(static_cast<std::uint32_t>(std::lround(seats)),
                                        rules.minCapacity, rules.maxCapacity),
                 .unit = static_cast<std::uint32_t>(unit)});
        }
    }
    return building;
}

Building MakeSeedDormitory(const CityParams& params, Pcg32& random,
                           const City& city, LandMap& land,
                           EntityIdAllocator& ids, NodeId node) {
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
    // The seed town stands on the street `FindFrontage` finds near its
    // corner (task X, step X4), on the lot's default 26 by 22 metres. The
    // dormitory keeps the corner task S5a gives it - the seed town's two
    // buildings stand where they are placed - so only a frontage whose
    // nearer end is that corner stands; when no frontage fits, the
    // dormitory keeps its corner and stands with no frontage set: the seed
    // town is one block, and never lacks land.
    if (const std::optional<Frontage> frontage =
            FindFrontage(city, land, node, building.lotWidth,
                         building.lotDepth, 2);
        frontage.has_value() &&
        EntranceOf(city, *frontage, building.lotWidth) == node) {
        building.frontage = *frontage;
        land.Take(LotRect(city, building.frontage, building.lotWidth,
                          building.lotDepth));
    }
    return building;
}

Building MakeSeedWorkshop(const CityParams& params, Pcg32& random,
                          const City& city, LandMap& land,
                          EntityIdAllocator& ids, NodeId node) {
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
    // The size draws stay (task S5c, decision 6): the workshop always drew a
    // size per seed workspace, and their sum is the jobs the height search
    // wants - but its rooms are the plan's zones, not the sizes.
    const auto count = static_cast<std::uint32_t>(params.city.seedWorkspaces);
    std::uint32_t staffed = 0;
    for (std::uint32_t index = 0; index < count; ++index) {
        staffed += random.UniformInt(
            static_cast<std::uint32_t>(params.city.minWorkspaceSize),
            static_cast<std::uint32_t>(params.city.maxWorkspaceSize));
    }
    // The height, style and lot the least height that holds the drawn sizes'
    // sum comes with (S5c), by the same expression the generators use for
    // their centrality (S4a).
    const double centrality =
        CentralityOf(city, node) * Urbanity(params.residents);
    Lot lot{};
    building.floors = FloorsFor(building.kind, building.id, staffed,
                                building.style, lot, centrality,
                                static_cast<std::uint32_t>(params.city.deskAreaSquareMeters));
    building.lotWidth = lot.width;
    building.lotDepth = lot.depth;
    PlaceWorkspaces(building, type.workspace, ids,
                    static_cast<std::uint32_t>(params.city.deskAreaSquareMeters));
    // The seed town stands on the street `FindFrontage` finds near its
    // corner (task X, step X4). The workshop keeps the corner task S5a
    // gives it, so only a frontage whose nearer end is that corner stands;
    // when no frontage fits, the workshop keeps its corner and stands with
    // no frontage set - the seed town is one block, and never lacks land.
    if (const std::optional<Frontage> frontage =
            FindFrontage(city, land, node, building.lotWidth,
                         building.lotDepth, 2);
        frontage.has_value() &&
        EntranceOf(city, *frontage, building.lotWidth) == node) {
        building.frontage = *frontage;
        land.Take(LotRect(city, building.frontage, building.lotWidth,
                          building.lotDepth));
    }
    return building;
}

}  // namespace mechapunk::sim::city_build
