// What a generated city's workplaces hold (task S5c, split out of
// `BuildingFormTests`): that every floor's rooms are what its plan cut there
// - the homes half unchanged from S5b, the workspaces half restated off the
// plan's open zones - that a workspace's places follow its zone's area over
// the desk area with the clamp's ends, and that a workplace stands at the
// least height whose plan holds the jobs generation asked. The styles are
// in CityStyleTests.cpp.

#include <gtest/gtest.h>

#include <algorithm>

#include <optional>

#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

// The desk area the settings give (city.deskAreaSquareMeters).
constexpr std::uint32_t kDeskArea = 8;

// How much a city of `residents` rises in the middle (City.cpp's city_build
// rule restated): the search that set a workplace's height reads it with
// `sim::CentralityOf`, and this test pins that search's least-height
// property, so it restates the expression here.
double Urbanity(std::uint32_t residents) {
    return std::clamp((static_cast<double>(residents) - 500.0) / (6000.0 - 500.0), 0.0, 1.0);
}

std::uint32_t Lerp(std::uint32_t edge, std::uint32_t central, double centrality) {
    return edge + static_cast<std::uint32_t>(
                      std::lround(static_cast<double>(central - edge) * centrality));
}

// The places a workplace of `floors` floors holds, read the way `FloorsFor`
// reads it: the style that height gets, the lot that style's rules and the
// corner's centrality give, and the plan's open zones summed over their
// capacities. Restated 2026-12-09 (S5c): the search sums the zones cut to
// the frames the view draws (`WorkspaceRoomsOfFloor`), so this sums the same
// capped read - uncapped, `PlacesAt(H - 1)` could reach the capped
// `staffed(H)` and the least-height assertion below would be wrong.
std::uint32_t PlacesAt(const sim::Building& building, std::uint32_t floors,
                       double centrality) {
    const sim::BuildingStyle at = sim::StyleOf(building.kind, building.id, floors);
    sim::Building probe = building;
    probe.style = at;
    const mechapunk::Lot lot = mechapunk::LotFor(probe, centrality);
    probe.floors = floors;
    probe.style = at;
    probe.lotWidth = lot.width;
    probe.lotDepth = lot.depth;
    const mechapunk::LabInterior interior =
        mechapunk::PlanInterior(mechapunk::WorkplacePlanParams(probe));
    std::uint32_t places = 0;
    for (const mechapunk::LabFloorPlan& plan : interior.floors) {
        for (const std::size_t zone : mechapunk::WorkspaceRoomsOfFloor(probe, plan)) {
            places += mechapunk::WorkspaceCapacity(plan.units[zone], kDeskArea);
        }
    }
    return places;
}

}  // namespace

// What a generated city puts on each floor is what that floor's plan cut
// (task S5b for the homes, S5c for the workspaces): never more homes than
// the plan carved, every apartment's class the plan's cut gives, and no
// floor's workspaces holding more places than its open zones do. This test
// is `BuildingForm.GeneratedFloorsHoldWhatTheirPlatesHold` moved here with
// S5c; its workspace half restated off the plan's zones - the plate's
// `WorkspacesOn` count gave way to the plan's open zones, which is what
// `MakeWorkplace` places rooms into.
TEST(City, GeneratedFloorsHoldWhatTheirPlansHold) {
    // The demand a generated habitat's plan reads (task S5b).
    const std::array<std::uint16_t, 4> demand{40, 30, 20, 10};
    for (const std::uint64_t seed : {1ULL, 9ULL}) {
        const sim::City city = Generate(seed, 3000);
        for (const sim::Building& building : city.buildings) {
            std::map<std::uint32_t, std::set<sim::ApartmentClass>> classes;
            std::map<std::uint32_t, std::uint32_t> homes;
            std::map<std::uint32_t, std::uint32_t> workspaces;
            for (const sim::Room& room : building.rooms) {
                if (room.kind == sim::RoomKind::Apartment) {
                    classes[room.floor].insert(room.apartmentClass);
                    ++homes[room.floor];
                } else if (room.kind == sim::RoomKind::Workspace) {
                    workspaces[room.floor] += room.capacity;
                }
            }
            // The homes each floor holds, read the way the building's rooms
            // were read off the plan it was built with (task S5b): the params
            // `MakeHabitat` plans with, a dormitory's read as the lab's dorm,
            // and `HomesOfFloor`'s list - the plan's units kept as the view
            // draws frames for - rather than every unit the cut gives.
            std::map<std::uint32_t, std::uint32_t> held;
            std::map<std::uint32_t, std::set<sim::ApartmentClass>> planned;
            if (!homes.empty()) {
                mechapunk::KitParams plan =
                    mechapunk::HabitatPlanParams(building, demand);
                if (building.name.starts_with("Dormitory")) {
                    plan.style = mechapunk::LabStyle::Dorm;
                    plan = mechapunk::Clamped(plan);
                }
                const mechapunk::LabInterior interior = mechapunk::PlanInterior(plan);
                for (const mechapunk::LabFloorPlan& floorPlan : interior.floors) {
                    const std::uint32_t floor = floorPlan.floor;
                    for (const auto& [unit, kind] : mechapunk::HomesOfFloor(
                             building, floorPlan, floor)) {
                        ++held[floor];
                        planned[floor].insert(kind);
                    }
                }
            }
            for (const auto& [floor, count] : homes) {
                // A floor's home classes fit its floor's plan now, not its
                // plate's bays (task S5b): the plate's `FitClass` heuristic
                // does not constrain the plan's cut, and a skyscraper reads
                // the point tower's interior while its own plate is the
                // machine floors'. `City.HomesStandInTheirPlanUnits` pins
                // the room-to-unit mapping (task S5c removed `FitClass` and
                // `BuildingForm` with them).
                EXPECT_EQ(classes[floor], planned.count(floor) == 0
                                              ? std::set<sim::ApartmentClass>{}
                                              : planned.at(floor))
                    << building.name << " floor " << floor;
                EXPECT_EQ(count, held.count(floor) == 0 ? 0U : held.at(floor))
                    << building.name << " floor " << floor;
            }
            // The workspaces half, restated off the plan (S5c): the rooms
            // are the floor's open zones themselves - one room per zone, in
            // plan order, and no more per floor than the frames the view
            // draws (`WorkspacesOnFloor`) - so a floor's rooms hold no more
            // places than its zones do, and every room's floor has zones in
            // the plan.
            if (building.kind == sim::BuildingKind::Workplace && !workspaces.empty()) {
                const mechapunk::LabInterior interior =
                    mechapunk::PlanInterior(mechapunk::WorkplacePlanParams(building));
                std::map<std::uint32_t, std::uint32_t> zones;
                for (const mechapunk::LabFloorPlan& plan : interior.floors) {
                    std::uint32_t room = 0;
                    for (const std::size_t zone : mechapunk::WorkspaceZonesOfFloor(plan)) {
                        room += mechapunk::WorkspaceCapacity(plan.units[zone], kDeskArea);
                    }
                    zones[plan.floor] = room;
                }
                for (const auto& [floor, places] : workspaces) {
                    EXPECT_GT(zones.count(floor), 0U)
                        << building.name << " floor " << floor << " has no plan";
                    EXPECT_LE(places, zones.count(floor) == 0 ? 0U : zones.at(floor))
                        << building.name << " floor " << floor << " holds more than its zones";
                }
            }
        }
    }
}

// A workspace's places are its zone's area over the desk area, rounded and
// clamped from 2 to 40 however small the zone or generous the setting (task
// S5c, decision 4): the clamp's ends with a custom desk area, and every
// generated workplace's rooms inside it.
// REQ-131
TEST(CityWorkplaces, CapacityFollowsTheZonesArea) {
    const auto zone = [](float width, float depth) {
        mechapunk::LabUnit unit;
        unit.rect = {0.0F, width, 0.0F, depth};
        return unit;
    };
    // 400 m² over 8 m² a desk: 50 places, clamped down to 40.
    EXPECT_EQ(mechapunk::WorkspaceCapacity(zone(20.0F, 20.0F), kDeskArea), 40U);
    // The same zone over 20 m² a desk: 20 places, inside the clamp.
    EXPECT_EQ(mechapunk::WorkspaceCapacity(zone(20.0F, 20.0F), 20), 20U);
    // 4 m² over 4 m² a desk: 1 place, clamped up to 2.
    EXPECT_EQ(mechapunk::WorkspaceCapacity(zone(2.0F, 2.0F), 4), 2U);
    // 12 by 9 over 8: 13.5 rounds to 14.
    EXPECT_EQ(mechapunk::WorkspaceCapacity(zone(12.0F, 9.0F), kDeskArea), 14U);
    // And every generated workplace's rooms stay inside the clamp.
    const sim::City city = Generate(3, 3000);
    std::uint32_t rooms = 0;
    for (const sim::Building& building : city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind != sim::RoomKind::Workspace) {
                continue;
            }
            ++rooms;
            EXPECT_GE(room.capacity, 2U) << room.name;
            EXPECT_LE(room.capacity, 40U) << room.name;
        }
    }
    EXPECT_GT(rooms, 0U);
}

// A workplace's jobs cover what generation asked, and its height is the
// least that covers (task S5c, decisions 5 and 6): the jobs drawn are what
// the height search sought - the size-split loop ends there - so the placed
// rooms, the plan's zones cut to the frames the view draws (the read
// `PlacesAt` sums), cover the least the jobs draw reaches for at the
// building's corner, and no lower height's plan held them - the style and
// the lot each height's plan read are the ones `FloorsFor` probes with,
// restated here.
// REQ-095
TEST(CityWorkplaces, AWorkplacesHeightIsTheLeastThatCovers) {
    constexpr std::uint32_t kResidents = 3000;
    const sim::City city = Generate(5, kResidents);
    std::uint32_t workplaces = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Workplace) {
            continue;
        }
        // A metro depot is a crew room the metro lays out (City.cpp), not a
        // workplace generation makes: no jobs drawn for it, no height search,
        // and its lot is the default, so none of the property below is its
        // (2026-12-09, S5c: the test is about the generated workplaces the
        // height search placed).
        if (sim::IsDepot(building)) {
            continue;
        }
        // A venue workplace carries its type's style and stands between its
        // style's floors (task S8b): its own tests are CityVenueStyleTests.
        if (building.style >= sim::BuildingStyle::Mall &&
            building.style < sim::BuildingStyle::Dorm) {
            continue;
        }
        ++workplaces;
        // The building stands in what its height read: the style and the
        // lot `StyleOf` and `LotFor` give at the corner generation picked.
        // Since task X (step X7c2) the entrance is the nearer end of the
        // street the lot found, up to two streets from that corner, so the
        // corner is the node whose centrality gives the building's lot.
        EXPECT_EQ(building.style, sim::StyleOf(building.kind, building.id, building.floors))
            << building.name;
        std::optional<double> picked;
        for (std::uint32_t node = 0; node < city.nodes.size() && !picked; ++node) {
            const double at = sim::CentralityOf(city, sim::NodeId{node}) * Urbanity(kResidents);
            const mechapunk::Lot lot = mechapunk::LotFor(building, at);
            if (building.lotWidth == lot.width && building.lotDepth == lot.depth) {
                picked = at;
            }
        }
        ASSERT_TRUE(picked.has_value()) << building.name << " has a lot no corner gives";
        const double centrality = *picked;
        // The jobs generation asked reach at least this far at the corner
        // (the draw is between the lerped bounds), and the rooms hold them.
        std::uint32_t staffed = 0;
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Workspace) {
                staffed += room.capacity;
            }
        }
        const std::uint32_t leastJobs =
            Lerp(static_cast<std::uint32_t>(sim::CitySettings{}.minWorkplaceJobs),
                 static_cast<std::uint32_t>(sim::CitySettings{}.minCentralJobs),
                 centrality);
        EXPECT_GE(staffed, leastJobs) << building.name << " lost jobs to its zones";
        EXPECT_GE(PlacesAt(building, building.floors, centrality), staffed)
            << building.name << " holds less than its rooms";
        // And the height is the least that covers: no lower one's plan did.
        for (std::uint32_t floors = 1; floors < building.floors; ++floors) {
            EXPECT_LT(PlacesAt(building, floors, centrality), staffed)
                << building.name << " could have stood at " << floors << " floors";
        }
    }
    EXPECT_GT(workplaces, 0U);
}

// REQ-324: a factory works at the machines of its hall, on the ground floor,
// and its offices make nothing.
TEST(City, FactoriesWorkInTheirMachineHall) {
    int factories = 0;
    for (const std::uint64_t seed : {1ULL, 9ULL}) {
        for (const sim::Building& building : Generate(seed, 10000).buildings) {
            if (building.style != sim::BuildingStyle::Factory) {
                continue;
            }
            ++factories;
            const auto interior = mechapunk::PlanInterior(mechapunk::WorkplacePlanParams(building));
            EXPECT_EQ(std::ranges::count_if(building.rooms, sim::MakesGoods), 1) << building.name;
            for (const sim::Room& room : building.rooms) {
                const auto plan = std::ranges::find(interior.floors, room.floor, &mechapunk::LabFloorPlan::floor);
                ASSERT_NE(plan, interior.floors.end());
                ASSERT_LT(room.unit, plan->units.size());
                const bool hall = plan->units[room.unit].kind == mechapunk::LabSpace::Production;
                EXPECT_EQ(sim::MakesGoods(room), hall) << building.name << ", " << room.name;
                EXPECT_EQ(room.name.starts_with("Works Office"), !hall) << room.name;
                if (hall) {
                    EXPECT_EQ(room.floor, 0U);
                    EXPECT_GE(room.capacity, 20U) << building.name;
                }
            }
        }
    }
    EXPECT_GT(factories, 3);
}
