#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "FloorRooms.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "PlanWays.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"

namespace sim = mechapunk::sim;
using mechapunk::kChest;
using mechapunk::ChestWallsOf;
using mechapunk::Crosses;
using mechapunk::NavPoint;
using mechapunk::RoomPlan;
using mechapunk::SourceOf;
using mechapunk::WayOf;
using mechapunk::WaySource;

namespace {

// The lot's half-extents a read's plan metres stand off the lot centre by,
// the way the way's points are centred (PlanWays.cpp's LotShift,
// InteriorCut.cpp's UnitRectOf): the plan's raw metres become lot-centred
// ones when `shift` is subtracted from them.
glm::vec3 LotShiftOf(const mechapunk::InteriorRead& read) {
    return {static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F,
            static_cast<float>(read.params.lotDepth) * 0.5F};
}

// Whether the straight line from `a` to `b` (lot-centred metres, the way's
// points' space) leaves `unit` through its door opening: where the line
// crosses the unit's door wall - the edge of its `rect` on the
// `doorOnPlusZ` side, x and z swapped for a turned unit, the way
// PlanWays.cpp's `DoorPointOf` derives it (LabUnit's comment in LabPlan.hpp)
// - the crossing point stands within half a door width of the unit's
// `doorX` (kDoorWidth as LabInteriorWalls.cpp cuts it, plus a little slack).
bool ExitsThroughTheDoor(const glm::vec3& a, const glm::vec3& b,
                         const mechapunk::LabUnit& unit, const glm::vec3& shift) {
    constexpr float kDoorWidth = 0.9F;  // As LabInteriorWalls.cpp cuts it.
    constexpr float kSlack = 0.05F;
    const float band = (kDoorWidth * 0.5F) + kSlack;
    const float plane =
        unit.turned ? (unit.doorOnPlusZ ? unit.rect.x1 : unit.rect.x0) - shift.x
                    : (unit.doorOnPlusZ ? unit.rect.z1 : unit.rect.z0) - shift.z;
    const float across = unit.turned ? b.x - a.x : b.z - a.z;
    if (std::abs(across) < 1e-6F) {
        return false;  // The line runs along the door wall's plane.
    }
    const float t = (plane - (unit.turned ? a.x : a.z)) / across;
    if (t < 0.0F || t > 1.0F) {
        return false;  // The door wall stands off the line's span.
    }
    // A turned unit's doorX is its door's z (LabUnit); else its door's x.
    const float door = unit.turned ? unit.doorX - shift.z : unit.doorX - shift.x;
    const float at = unit.turned ? a.z + ((b.z - a.z) * t) : a.x + ((b.x - a.x) * t);
    return std::abs(at - door) <= band;
}

// Whether the straight line from `a` to `b` (lot-centred metres, the way's
// points' space) leaves `unit` through an edge of its rect that carries no
// chest-height geometry: the rect's four edge lines - the lot-centred rect
// ExitsThroughTheDoor converts, which stands in lot metres between the lines
// of its walls (LabUnit, LabPlan.hpp), so the same four lines whatever the
// unit's `turned` flag - the smallest crossing within [0, 1] whose crossing
// coordinate stands inside that edge's span is the exit (the bed stands
// strictly inside - FloorRooms.cpp insets 0.35 - so one edge matches in
// practice; a corner exit may take either edge), and along the exit edge's
// line, half a door width plus slack either side of the exit point (the
// constants of ExitsThroughTheDoor), unclamped to the edge's span -
// conservative at corners, where a perpendicular wall's chest geometry then
// stands in the band, which is right - no piece of `pieces` crosses the
// band segment (Crosses' footprints
// with a centimeter of slack: a band running along a box face does not
// graze it). A gap narrower than the unit's own door band means the line
// slipped past a modelled wall - the defect class the check exists for - so
// it must fail; a designed opening (facade door or balcony, curtain wall,
// setback void) the plan read models with no chest geometry passes.
bool ExitsThroughAnOpenEdge(const glm::vec3& a, const glm::vec3& b,
                            const mechapunk::LabUnit& unit,
                            const glm::vec3& shift,
                            const std::vector<const mechapunk::KitPiece*>& pieces) {
    constexpr float kDoorWidth = 0.9F;  // As LabInteriorWalls.cpp cuts it.
    constexpr float kSlack = 0.05F;
    const float band = (kDoorWidth * 0.5F) + kSlack;
    const float rx0 = unit.rect.x0 - shift.x;
    const float rx1 = unit.rect.x1 - shift.x;
    const float rz0 = unit.rect.z0 - shift.z;
    const float rz1 = unit.rect.z1 - shift.z;
    const float dx = b.x - a.x;
    const float dz = b.z - a.z;
    // Where the line leaves the rect: the smallest crossing of the four edge
    // lines within [0, 1] whose crossing coordinate stands inside that edge's
    // span. edge: 0 x0, 1 x1, 2 z0, 3 z1; -1 where none matches.
    float tExit = 0.0F;
    int edge = -1;
    for (int side = 0; side < 4; ++side) {
        const bool holdsX = side < 2;  // The edge line holds x (else z) fixed.
        const float delta = holdsX ? dx : dz;
        if (std::abs(delta) < 1e-6F) {
            continue;  // The line runs parallel to the edge.
        }
        const float line = holdsX ? (side == 0 ? rx0 : rx1) : (side == 2 ? rz0 : rz1);
        const float t = (line - (holdsX ? a.x : a.z)) / delta;
        if (t < 0.0F || t > 1.0F) {
            continue;  // The edge stands off the line's span.
        }
        const float across = holdsX ? a.z + ((b.z - a.z) * t) : a.x + ((b.x - a.x) * t);
        const float spanLo = holdsX ? rz0 : rx0;
        const float spanHi = holdsX ? rz1 : rx1;
        if (across < spanLo || across > spanHi) {
            continue;  // The crossing stands off the edge's span.
        }
        if (edge < 0 || t < tExit) {
            tExit = t;
            edge = side;
        }
    }
    if (edge < 0) {
        return false;  // The line never leaves the rect.
    }
    // The band: along the exit edge's line, centred on the exit point.
    const float ex = a.x + (dx * tExit);
    const float ez = a.z + (dz * tExit);
    const glm::vec3 bandA =
        edge < 2 ? glm::vec3{ex, 0.0F, ez - band} : glm::vec3{ex - band, 0.0F, ez};
    const glm::vec3 bandB =
        edge < 2 ? glm::vec3{ex, 0.0F, ez + band} : glm::vec3{ex + band, 0.0F, ez};
    return !std::ranges::any_of(pieces, [&](const mechapunk::KitPiece* piece) {
        return Crosses(bandA, bandB, piece->minimum, piece->maximum);
    });
}
}  // namespace

// From every spot of every room, and from every room's door, the way out
// passes walls only through doors and ends on the pavement of the ground
// floor, changing floor one flight at a time. The rooms and their ways are
// the view's (`RoomsOfFloor`, `WayOutOf`, task S6, step S6f), and the walls
// a way passes are the plan's pieces.
TEST(Layout, WaysOutPassThroughDoors) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    std::size_t ways = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        if (!mechapunk::HasKit(building.style)) {
            continue;  // The station has no plan of rooms.
        }
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            // The walls of every floor a way from this floor can walk on: a
            // way's tail reaches the ground floor, and its legs are checked
            // against the walls of the floor the leg itself stands on (the
            // read `WayOut` routes with holds them all), after PlanWaysTests.
            std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf(building.floors);
            if (floor < replan.floorRead.size()) {
                const mechapunk::InteriorRead& read =
                    replan.reads.at(replan.floorRead.at(floor));
                for (std::uint32_t f = 0; f < building.floors; ++f) {
                    wallsOf.at(f) = ChestWallsOf(read, f);
                }
            }
            for (const RoomPlan& room : mechapunk::RoomsOfFloor(building, replan, floor)) {
                const WaySource source = SourceOf(replan, floor, room);
                for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                    const std::vector<NavPoint> way = WayOf(replan, floor, room, spot);
                    ++ways;
                    ASSERT_GE(way.size(), 2U);
                    if (room.home && spot == 0 && floor > 0 && source.unit != nullptr) {
                        // Straight from the bed to the street would go
                        // through walls, which the check must notice: against
                        // the plan's pieces, or against the unit's door
                        // opening - a bed the placer centred on its door band
                        // exits through the opening without crossing a wall,
                        // the line leaving the unit where the door wall
                        // stands - or against an edge that carries no chest
                        // geometry at all: an opening the plan read models
                        // with none (facade door or balcony, curtain wall,
                        // setback void), ExitsThroughAnOpenEdge.
                        EXPECT_TRUE(
                            std::ranges::any_of(wallsOf.at(floor),
                                                [&](const mechapunk::KitPiece* piece) {
                                                    return Crosses(way.front().position,
                                                                   way.back().position,
                                                                   piece->minimum,
                                                                   piece->maximum);
                                                }) ||
                            ExitsThroughTheDoor(way.front().position, way.back().position,
                                                *source.unit, LotShiftOf(*source.read)) ||
                            ExitsThroughAnOpenEdge(way.front().position, way.back().position,
                                                   *source.unit, LotShiftOf(*source.read),
                                                   wallsOf.at(floor)))
                            << building.name << " floor " << floor;
                    }
                    EXPECT_EQ(way.front().floor, floor);
                    EXPECT_TRUE(way.back().outside);
                    EXPECT_EQ(way.back().floor, 0U);
                    for (std::size_t index = 1; index < way.size(); ++index) {
                        const NavPoint& a = way[index - 1];
                        const NavPoint& b = way[index];
                        if (a.floor != b.floor) {
                            EXPECT_EQ(a.floor, b.floor + 1) << building.name;
                            continue;  // On the stairs.
                        }
                        for (const mechapunk::KitPiece* piece : wallsOf.at(a.floor)) {
                            EXPECT_FALSE(
                                Crosses(a.position, b.position, piece->minimum, piece->maximum))
                                << building.name << " floor " << a.floor << " room "
                                << room.room.value << " spot " << spot << " leg " << index
                                << " (" << a.position.x << ", " << a.position.z << ") -> ("
                                << b.position.x << ", " << b.position.z << ")";
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 1000U);
}

// A venue opened in a workplace's ground floor has its own street door: from
// every spot the way out passes walls only through doors. The rooms and
// their ways are the view's (`RoomsOfFloor`, `WayOutOf`), over the plan.
TEST(Layout, VenuesInWorkplacesHaveStreetDoors) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    std::size_t checked = 0;
    for (sim::Building building : world.State().city.buildings) {
        if (building.kind != sim::BuildingKind::Workplace) {
            continue;
        }
        for (sim::Room& room : building.rooms) {
            if (room.floor == 0) {
                room.kind = sim::RoomKind::Bar;
                room.capacity = 20;
                break;
            }
        }
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        // The walls of the ground floor the ways walk on, from the read
        // `WayOut` routes with (PlanWaysTests' ChestWallsOf).
        std::vector<const mechapunk::KitPiece*> walls;
        if (0U < replan.floorRead.size()) {
            walls = ChestWallsOf(replan.reads.at(replan.floorRead.at(0)), 0);
        }
        for (const RoomPlan& room : mechapunk::RoomsOfFloor(building, replan, 0)) {
            for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                const std::vector<NavPoint> way = WayOf(replan, 0, room, spot);
                ASSERT_GE(way.size(), 2U);
                EXPECT_TRUE(way.back().outside);
                for (std::size_t index = 1; index < way.size(); ++index) {
                    for (const mechapunk::KitPiece* piece : walls) {
                        EXPECT_FALSE(Crosses(way[index - 1].position, way[index].position,
                                             piece->minimum, piece->maximum))
                            << building.name << " spot " << spot;
                    }
                }
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 20U);
}

// A building's lift shafts (step O6a, restated over the plan in S6f): every
// floor whose core holds shafts has a door point and a car place for each,
// the door point clear of every wall at chest height, the car's place inside
// its shaft and off the door point; a building the simulation gives cars
// has a shaft on its floors, or the core's hall the elevator walk falls back
// to (`CorePoint`).
TEST(Layout, ShaftsFollowTheCarsOfTheBuilding) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 600});
    std::size_t tall = 0;
    std::size_t shafts = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        const std::uint32_t cars = sim::CarsOf(building.floors, sim::ElevatorRules{});
        const mechapunk::InteriorReplan replan =
            mechapunk::ReplanInterior(building, {}, false);
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            if (mechapunk::FloorPlanOf(replan, floor) == nullptr) {
                continue;
            }
            const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
            const std::vector<NavPoint> doors =
                mechapunk::LiftDoors(read.params, read.interior, floor);
            const std::vector<NavPoint> places =
                mechapunk::LiftCars(read.params, read.interior, floor);
            ASSERT_EQ(doors.size(), places.size()) << building.name;
            shafts += doors.size();
            // A cinema's ground floor is halls and a foyer with no core (task
            // S8d): its screens hold the only rooms, and nobody rides up.
            // So are the floors over City Hall's top halls: only their air and the clock's works.
            const bool coreless = (building.style == sim::BuildingStyle::Cinema && floor == 0) ||
                                  (building.style == sim::BuildingStyle::CityHall &&
                                   floor > mechapunk::kCityHallHallFloor);
            if (cars > 0 && doors.empty() && !coreless) {
                EXPECT_TRUE(mechapunk::CorePoint(read.params, read.interior, floor).has_value())
                    << building.name << " floor " << floor;
            }
            for (std::size_t car = 0; car < doors.size(); ++car) {
                EXPECT_EQ(doors[car].floor, floor);
                EXPECT_GT(glm::length(doors[car].position - places[car].position), 0.3F)
                    << building.name;
            }
        }
        tall += cars == 2 ? 1 : 0;
    }
    EXPECT_GT(shafts, 0U);
    EXPECT_GT(tall, 0U) << "no building of 11 floors in the test city";
}

// The stair part of a way out (after the plate's `Flights`, restated over
// the plan in S6f): a unit's way out of an upper floor and the way from its
// floor's core (`WayFromCore`) end alike - from the core's hall down every
// flight to the pavement - so a room with no unit left walks the same stairs
// as its neighbours, and the core's hall is `CorePoint`.
TEST(Layout, WaysFromTheCoreShareTheStairsOfAWayOut) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    std::size_t checked = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        if (building.floors < 4) {
            continue;
        }
        const mechapunk::InteriorReplan replan =
            mechapunk::ReplanInterior(building, {}, false);
        const mechapunk::LabFloorPlan* plan = mechapunk::FloorPlanOf(replan, 3);
        if (plan == nullptr || plan->units.empty()) {
            continue;
        }
        const mechapunk::InteriorRead& read = replan.reads.at(replan.floorRead.at(3));
        const std::vector<NavPoint> fromCore =
            mechapunk::WayFromCore(read.params, read.interior, 3);
        ASSERT_GE(fromCore.size(), 2U) << building.name;
        EXPECT_EQ(fromCore.front().floor, 3U);
        EXPECT_TRUE(fromCore.back().outside);
        EXPECT_EQ(fromCore.back().floor, 0U);
        if (const auto hall = mechapunk::CorePoint(read.params, read.interior, 3)) {
            EXPECT_LT(glm::length(fromCore.front().position -
                                  (hall->position - LotShiftOf(read))),
                      0.01F)
                << building.name;
        }
        // Both take the same stair: every point of the flights from floor 3
        // down (`StairPoints`, the plan's raw metres) stands on both ways,
        // and both end on the pavement.
        const std::vector<NavPoint> out =
            mechapunk::WayOut(read.params, read.interior, 3, plan->units.front(), std::nullopt);
        ASSERT_GE(out.size(), 2U) << building.name;
        const mechapunk::Stair stair = mechapunk::StairOf(read.params, read.interior);
        const auto holds = [&](const std::vector<NavPoint>& way, const NavPoint& point) {
            return std::ranges::any_of(way, [&](const NavPoint& other) {
                return other.floor == point.floor &&
                       glm::length(other.position - (point.position - LotShiftOf(read))) < 0.01F;
            });
        };
        // City Hall's lead to its grand stair, which has a test of its own.
        const std::uint32_t last = building.kind == sim::BuildingKind::Civic ? 1U : 0U;
        for (const NavPoint& point : mechapunk::StairPoints(stair, 3, last)) {
            EXPECT_TRUE(holds(out, point)) << building.name;
            EXPECT_TRUE(holds(fromCore, point)) << building.name;
        }
        EXPECT_TRUE(out.back().outside) << building.name;
        EXPECT_EQ(out.back().floor, 0U) << building.name;
        ++checked;
    }
    EXPECT_GT(checked, 0U) << "no building of four floors in the test city";
}
