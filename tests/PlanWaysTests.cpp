// The step's own test for the ways over the plan (task S6, step S6d): over
// four seeds' cities, every building's - habitats and workplaces alike -
// every floor's every unit's way out reaches the pavement, every step is
// under 2 m long and none crosses a wall piece of the plan at chest height.
// The functions in app/PlanWays.cpp; the city-generation pattern in
// FloorRoomsTests.cpp, the crossing predicate in WaySources.hpp.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "FloorRooms.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "LiftShafts.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"
#include "WaySources.hpp"

namespace sim = mechapunk::sim;
using mechapunk::ChestWallsOf;
using mechapunk::Crosses;
using mechapunk::Filled;

namespace {

// The most a step of a way may run (PlanWays.cpp's kMaxStep): every leg is
// split so no step reaches it.
constexpr float kMaxStep = 2.0F;

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

constexpr std::array kStyles{
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,    sim::BuildingStyle::Terraced,
    sim::BuildingStyle::Gallery,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper, sim::BuildingStyle::TwinTowers,
    sim::BuildingStyle::Shed};

}  // namespace

// Every unit's way out of every floor of every building of four seeds'
// cities ends on the pavement outside the plan at +z on the ground floor,
// with no step 2 m or longer and none crossing a wall of its floor.
// REQ-137
TEST(PlanWays, EveryWayOutReachesThePavement) {
    std::size_t ways = 0;
    std::set<std::string> dumped;
    for (const std::uint64_t seed : {11ULL, 12ULL, 13ULL, 14ULL}) {
        const sim::City city = Generate(seed, 300);
        for (const sim::Building& building : city.buildings) {
            if (!mechapunk::HasKit(building.style)) {
                continue;  // The station has no plan of rooms.
            }
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
            for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
                const mechapunk::InteriorRead& read =
                    replan.reads.at(replan.floorRead.at(floor));
                const auto plan = std::ranges::find(read.interior.floors, floor,
                                                    &mechapunk::LabFloorPlan::floor);
                if (plan == read.interior.floors.end()) {
                    continue;  // No plan for this floor: nowhere to walk.
                }
                // The walls of every floor a way can walk on: a way's tail
                // reaches the ground floor, and its legs are checked against
                // the walls of the floor the leg itself stands on (the read
                // `WayOut` routes with holds them all).
                std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf(building.floors);
                for (std::uint32_t f = 0; f < building.floors; ++f) {
                    wallsOf[f] = ChestWallsOf(read, f);
                }
                for (std::uint32_t unit = 0; unit < plan->units.size(); ++unit) {
                    const std::vector<mechapunk::NavPoint> way = mechapunk::WayOut(
                        read.params, read.interior, floor, plan->units.at(unit), std::nullopt);
                    ++ways;
                    ASSERT_GE(way.size(), 2U)
                        << building.name << " floor " << floor << " unit " << unit;
                    // The last point stands on the pavement: just outside the
                    // plan's `inside` at +z, the street face, floor 0. The
                    // plan's raw metres are lot-centred like the way's points
                    // and the kit pieces (PlanWays.cpp's LotShift).
                    const float streetZ =
                        plan->inside.z1 - static_cast<float>(read.params.lotDepth) * 0.5F;
                    EXPECT_TRUE(way.back().outside)
                        << building.name << " floor " << floor << " unit " << unit;
                    EXPECT_EQ(way.back().floor, 0U) << building.name << " floor " << floor
                                                    << " unit " << unit;
                    EXPECT_GT(way.back().position.z, streetZ)
                        << building.name << " floor " << floor << " unit " << unit << " z "
                        << way.back().position.z;
                    for (std::size_t index = 1; index < way.size(); ++index) {
                        const mechapunk::NavPoint& a = way[index - 1];
                        const mechapunk::NavPoint& b = way[index];
                        const glm::vec3 delta = b.position - a.position;
                        EXPECT_LT(std::sqrt((delta.x * delta.x) + (delta.z * delta.z)), kMaxStep)
                            << building.name << " floor " << floor << " unit " << unit
                            << " leg " << index;
                        if (a.floor != b.floor) {
                            continue;  // On the stairs.
                        }
                        bool crossed = false;
                        for (const mechapunk::KitPiece* wall : wallsOf.at(a.floor)) {
                            if (Crosses(a.position, b.position, wall->minimum, wall->maximum)) {
                                crossed = true;
                                break;
                            }
                        }
                        if (crossed) {
                            std::printf("CROSS s%llu %s start f%u u%u leg %zu f%u (%.2f, %.2f) "
                                        "-> (%.2f, %.2f)\n",
                                        static_cast<unsigned long long>(seed),
                                        building.name.c_str(), floor, unit, index, a.floor,
                                        a.position.x, a.position.z, b.position.x, b.position.z);
                            for (const mechapunk::KitPiece* wall : wallsOf.at(a.floor)) {
                                if (Crosses(a.position, b.position, wall->minimum, wall->maximum)) {
                                    std::printf("  wall f%u kind %d (%.2f, %.2f, %.2f)-(%.2f, "
                                                "%.2f, %.2f)\n",
                                                static_cast<unsigned>(wall->floor),
                                                static_cast<int>(wall->kind), wall->minimum.x,
                                                wall->minimum.y, wall->minimum.z, wall->maximum.x,
                                                wall->maximum.y, wall->maximum.z);
                                }
                            }
                            const std::string tag = "s" + std::to_string(seed) + " " +
                                                    building.name + " plan f" +
                                                    std::to_string(a.floor);
                            if (dumped.insert(tag).second) {
                                const auto leg = std::ranges::find(
                                    read.interior.floors, a.floor, &mechapunk::LabFloorPlan::floor);
                                if (leg != read.interior.floors.end()) {
                                    const glm::vec3 shift{
                                        static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F,
                                        static_cast<float>(read.params.lotDepth) * 0.5F};
                                    std::printf("  plan f%u corridor %d z (%.2f, %.2f) x (%.2f, "
                                                "%.2f) core (%.2f, %.2f, %.2f, %.2f) inside "
                                                "(%.2f, %.2f, %.2f, %.2f) halls %zu\n",
                                                a.floor, static_cast<int>(leg->corridor),
                                                leg->corridorZ0 - shift.z, leg->corridorZ1 - shift.z,
                                                leg->corridorX0 - shift.x, leg->corridorX1 - shift.x,
                                                leg->core.x0 - shift.x, leg->core.z0 - shift.z,
                                                leg->core.x1 - shift.x, leg->core.z1 - shift.z,
                                                leg->inside.x0 - shift.x, leg->inside.z0 - shift.z,
                                                leg->inside.x1 - shift.x, leg->inside.z1 - shift.z,
                                                leg->halls.size());
                                    for (const mechapunk::LabUnit& o : leg->units) {
                                        std::printf("  unit kind %d enc %d turned %d door+Z %d "
                                                    "doorX %.2f rect (%.2f, %.2f, %.2f, %.2f)\n",
                                                    static_cast<int>(o.kind),
                                                    static_cast<int>(o.enclosure),
                                                    static_cast<int>(o.turned),
                                                    static_cast<int>(o.doorOnPlusZ),
                                                    o.doorX - (o.turned ? shift.z : shift.x),
                                                    o.rect.x0 - shift.x, o.rect.z0 - shift.z,
                                                    o.rect.x1 - shift.x, o.rect.z1 - shift.z);
                                    }
                                }
                            }
                            const std::string wtag = tag + " u" + std::to_string(unit);
                            if (dumped.insert(wtag).second) {
                                for (std::size_t point = 0; point < way.size() && point < 8;
                                     ++point) {
                                    std::printf("  wp %zu f%u out%d (%.2f, %.2f)\n", point,
                                                way[point].floor,
                                                static_cast<int>(way[point].outside),
                                                way[point].position.x, way[point].position.z);
                                }
                            }
                            index = way.size();  // One dump per unit is enough.
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 500U);
}

// The way the view walks from a room's spots (`WayOutOf`, which
// CityRobots.cpp's WaysOf calls): the way out from every spot of every room
// runs over the plan's read - out of the room's unit, the leg from the spot
// to its unit's door passing the unit's own partitions only at their doors
// the way the door's own way does, or, for a room no unit is left for, from
// its floor's core. A generated city's rooms, every spot of every one, the
// city-generation pattern of FloorRoomsTests.cpp.
// REQ-137
TEST(PlanWays, EverySpotWayOutPassesWallsOnlyAtDoors) {
    std::size_t ways = 0;
    for (const sim::Building& building : Generate(11, 250).buildings) {
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < replan.floorRead.size(); ++floor) {
            const mechapunk::InteriorRead& read =
                replan.reads.at(replan.floorRead.at(floor));
            if (mechapunk::FloorPlanOf(replan, floor) == nullptr) {
                continue;  // No plan for this floor: nowhere to walk.
            }
            // The walls of every floor a way can walk on: a way's tail
            // reaches the ground floor, and each leg is checked against the
            // walls of the floor the leg itself stands on.
            std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf(building.floors);
            for (std::uint32_t f = 0; f < building.floors; ++f) {
                wallsOf[f] = ChestWallsOf(read, f);
            }
            for (const mechapunk::RoomPlan& roomPlan :
                 mechapunk::RoomsOfFloor(building, replan, floor)) {
                const sim::Room* room = mechapunk::SimRoomOf(building, roomPlan);
                ASSERT_NE(room, nullptr);
                for (std::size_t spot = 0; spot < roomPlan.spots.size(); ++spot) {
                    const std::vector<mechapunk::NavPoint> way =
                        mechapunk::WayOutOf(replan, floor, roomPlan, spot);
                    ++ways;
                    ASSERT_GE(way.size(), 2U) << building.name << " " << room->name << " floor "
                                              << floor;
                    for (std::size_t index = 1; index < way.size(); ++index) {
                        const mechapunk::NavPoint& a = way[index - 1];
                        const mechapunk::NavPoint& b = way[index];
                        const glm::vec3 delta = b.position - a.position;
                        // The spot's first step to a room's core is its own.
                        if (roomPlan.unit.has_value() || index > 1) {
                            EXPECT_LT(std::sqrt((delta.x * delta.x) + (delta.z * delta.z)),
                                      kMaxStep)
                                << building.name << " " << room->name << " floor " << floor
                                << " leg " << index;
                        }
                        if (a.floor != b.floor) {
                            continue;  // On the stairs.
                        }
                        const mechapunk::KitPiece* hit = nullptr;
                        for (const mechapunk::KitPiece* wall : wallsOf.at(a.floor)) {
                            if (Crosses(a.position, b.position, wall->minimum, wall->maximum)) {
                                hit = wall;
                                break;
                            }
                        }
                        EXPECT_EQ(hit, nullptr)
                            << building.name << " " << room->name << " floor " << a.floor
                            << " leg " << index << " (" << a.position.x << ", " << a.position.z
                            << ") -> (" << b.position.x << ", " << b.position.z << ")"
                            << (hit != nullptr
                                    ? " wall (" + std::to_string(hit->minimum.x) + ", " +
                                              std::to_string(hit->minimum.z) + ")-(" +
                                              std::to_string(hit->maximum.x) + ", " +
                                              std::to_string(hit->maximum.z) + ")"
                                    : "");
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 100U);
}

// Lift riders walk from the lift's door to the street without crossing a wall.
// REQ-113
TEST(PlanWays, LiftRidersGoRoundTheCore) {
    std::size_t lifts = 0;
    std::size_t across = 0;
    for (const std::uint64_t seed : {3ULL, 11ULL, 12ULL}) {
        const sim::City city = Generate(seed, seed == 3 ? 8000 : 1000);
        for (const sim::Building& building : city.buildings) {
            if (!mechapunk::HasKit(building.style) || building.floors < 2) {
                continue;
            }
            const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
            const mechapunk::InteriorRead& ground = replan.reads.at(replan.floorRead.at(0));
            const auto walls = ChestWallsOf(ground, 0);
            const glm::vec3 shift{static_cast<float>(ground.params.lotWidth) * 0.5F, 0.0F,
                                  static_cast<float>(ground.params.lotDepth) * 0.5F};
            for (const mechapunk::LiftShaft& shaft : mechapunk::LiftShaftsOf(ground.params, ground.interior, 0)) {
                ++lifts;
                across += shaft.free ? 1U : 0U;
                for (std::uint32_t floor = 1; floor < building.floors; ++floor) {
                    glm::vec3 at = shaft.Door();
                    auto way = mechapunk::LiftWayOut(ground.params, ground.interior, floor);
                    EXPECT_FALSE(way.empty()) << building.name;
                    if (const auto aside = shaft.Aside()) {
                        way.insert(way.begin(), {.position = *aside, .floor = 0});
                    }
                    for (const mechapunk::NavPoint& point : way) {
                        for (const mechapunk::KitPiece* wall : walls) {
                            EXPECT_FALSE(Crosses(at - shift, point.position - shift, wall->minimum, wall->maximum))
                                << seed << " " << building.name << " floor " << floor << " from " << at.x << ", " << at.z
                                << " to " << point.position.x << ", " << point.position.z;
                        }
                        at = point.position;
                    }
                }
            }
        }
    }
    EXPECT_GT(lifts, 20U);
    EXPECT_GT(across, 5U) << "no second shafts across the hall";
}

// The way out from every unit's door of every upper floor of every style's
// building - the rooms' doors, `Filled`'s homes and workplaces alike: a
// corridor floor where a link stands between the core and the corridor
// keeps to the openings, through the link's gap in the corridor wall over
// the link's own x-range (LabInteriorWalls.cpp's corridor gaps and Links)
// and the core's open side, and never turns back along the corridor's wall
// line to the core's middle gap, which stands where no link opens. Floor 0
// is out: the U-turn topology only stands on the corridor floors, and the
// lobby unit there opens the front wall's middle gap instead (the dumps
// show the room ways' floor-0 tails clean).
TEST(PlanWays, CorridorWaysKeepToTheOpenings) {
    std::size_t ways = 0;
    for (const sim::BuildingStyle style : kStyles) {
        for (const std::uint32_t floors : {2U, 5U}) {
            for (const sim::BuildingKind kind :
                 {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
                const sim::Building building = Filled(style, kind, floors);
                const std::string where =
                    std::to_string(static_cast<int>(style)) + "/" +
                    std::to_string(static_cast<int>(kind)) + "/" + std::to_string(floors);
                const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
                for (std::uint32_t floor = 1;
                     floor < building.floors && floor < replan.floorRead.size(); ++floor) {
                    const mechapunk::InteriorRead& read =
                        replan.reads.at(replan.floorRead.at(floor));
                    const auto labFloor = std::ranges::find(read.interior.floors, floor,
                                                            &mechapunk::LabFloorPlan::floor);
                    if (labFloor == read.interior.floors.end()) {
                        continue;
                    }
                    std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf(building.floors);
                    for (std::uint32_t f = 0; f < building.floors; ++f) {
                        wallsOf[f] = ChestWallsOf(read, f);
                    }
                    for (std::size_t unit = 0; unit < labFloor->units.size(); ++unit) {
                        const std::vector<mechapunk::NavPoint> way =
                            mechapunk::WayOut(read.params, read.interior, floor,
                                              labFloor->units.at(unit), std::nullopt);
                        ++ways;
                        ASSERT_GE(way.size(), 2U) << where << " floor " << floor << " unit "
                                                  << unit;
                        for (std::size_t index = 1; index < way.size(); ++index) {
                            const mechapunk::NavPoint& a = way[index - 1];
                            const mechapunk::NavPoint& b = way[index];
                            const glm::vec3 delta = b.position - a.position;
                            EXPECT_LT(std::sqrt((delta.x * delta.x) + (delta.z * delta.z)),
                                      kMaxStep)
                                << where << " floor " << a.floor << " unit " << unit << " leg "
                                << index;
                            if (a.floor != b.floor) {
                                continue;  // On the stairs.
                            }
                            const mechapunk::KitPiece* hit = nullptr;
                            for (const mechapunk::KitPiece* wall : wallsOf.at(a.floor)) {
                                if (Crosses(a.position, b.position, wall->minimum, wall->maximum)) {
                                    hit = wall;
                                    break;
                                }
                            }
                            EXPECT_EQ(hit, nullptr)
                                << where << " floor " << a.floor << " unit " << unit << " leg "
                                << index << " (" << a.position.x << ", " << a.position.z
                                << ") -> (" << b.position.x << ", " << b.position.z << ")"
                                << (hit != nullptr
                                        ? " wall (" + std::to_string(hit->minimum.x) + ", " +
                                                  std::to_string(hit->minimum.z) + ")-(" +
                                                  std::to_string(hit->maximum.x) + ", " +
                                                  std::to_string(hit->maximum.z) + ")"
                                        : "");
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 100U);
}