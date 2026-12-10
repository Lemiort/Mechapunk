#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "FurnitureSpots.hpp"
#include "Interior.hpp"
#include "InteriorCut.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::kChest;
using mechapunk::ChestWallsOf;
using mechapunk::Crosses;
using mechapunk::FloorPlan;
using mechapunk::NavPoint;
using mechapunk::RoomPlan;
using mechapunk::SourceOf;
using mechapunk::WallBox;
using mechapunk::WayOf;
using mechapunk::WaySource;

namespace {
bool IsWallAtChest(const WallBox& box) {
    return box.minimum.y <= kChest && box.maximum.y >= kChest;
}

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
// strictly inside - PatchFloorSpots insets 0.35 - so one edge matches in
// practice; a corner exit may take either edge), and along the exit edge's
// line, half a door width plus slack either side of the exit point (the
// constants of ExitsThroughTheDoor), unclamped to the edge's span -
// conservative at corners, where a perpendicular wall's chest geometry then
// stands in the band, which is right - no piece of `pieces` and no
// chest-height box of `boxes` crosses the band segment (Crosses' footprints
// with a centimeter of slack: a band running along a box face does not
// graze it). A gap narrower than the unit's own door band means the line
// slipped past a modelled wall - the defect class the check exists for - so
// it must fail; a designed opening (facade door or balcony, curtain wall,
// setback void) that neither source models with chest geometry passes, the
// shell being massing's domain until S6e models it in the plan read.
bool ExitsThroughAnOpenEdge(const glm::vec3& a, const glm::vec3& b,
                            const mechapunk::LabUnit& unit,
                            const glm::vec3& shift,
                            const std::vector<const mechapunk::KitPiece*>& pieces,
                            const std::vector<WallBox>& boxes) {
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
           }) &&
           !std::ranges::any_of(boxes, [&](const WallBox& box) {
               return IsWallAtChest(box) && Crosses(bandA, bandB, box);
           });
}
}  // namespace

// From every spot of every room, and from every room's door, the way out
// passes walls only through doors and ends on the pavement of the ground
// floor, changing floor one flight at a time. The ways run over the
// building's plan where the room saves a plan unit (task S6, step S6d), the
// old plate way for the rest; the walls a way passes are the plan's pieces
// or the plate's boxes, after its own source.
TEST(Layout, WaysOutPassThroughDoors) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    std::size_t ways = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        const mechapunk::InteriorReplan replan = mechapunk::ReplanInterior(building, {});
        std::vector<FloorPlan> plans;
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            FloorPlan plan = mechapunk::PlanFloor(building, floor);
            mechapunk::PatchFloorSpots(plan, building, replan, floor);
            plans.push_back(std::move(plan));
        }
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            // The walls of every floor a way from this floor can walk on: a
            // way's tail reaches the ground floor, and its legs are checked
            // against the walls of the floor the leg itself stands on (the
            // read `WayOut` routes with holds them all), after PlanWaysTests.
            std::vector<std::vector<const mechapunk::KitPiece*>> wallsOf;
            if (floor < replan.floorRead.size()) {
                const mechapunk::InteriorRead& read =
                    replan.reads.at(replan.floorRead.at(floor));
                wallsOf.resize(building.floors);
                for (std::uint32_t f = 0; f < building.floors; ++f) {
                    wallsOf.at(f) = ChestWallsOf(read, f);
                }
            }
            for (const RoomPlan& room : plans[floor].rooms) {
                const sim::Room* simRoom = nullptr;
                for (const sim::Room& candidate : building.rooms) {
                    if (candidate.id == room.room) {
                        simRoom = &candidate;
                    }
                }
                const WaySource source = SourceOf(replan, floor, simRoom);
                for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                    const std::vector<NavPoint> way =
                        WayOf(simRoom, replan, floor, room, spot,
                              mechapunk::CoreOf(building.style));
                    ++ways;
                    ASSERT_GE(way.size(), 2U);
                    if (room.home && spot == 0 && floor > 0) {
                        // Straight from the bed to the street would go
                        // through walls, which the check must notice. Where
                        // the room saves a plan unit it notices them against
                        // the plan's pieces - and against the plate's boxes
                        // too, the plan read modelling no shell (the
                        // architect emits no PieceKind::Wall), the plate
                        // boxes standing in for it until S6e - or against the
                        // unit's door opening: a bed the placer centred on
                        // its door band exits through the opening without
                        // crossing a wall, the line leaving the unit where
                        // the door wall stands - or against an edge that
                        // carries no chest geometry at all: an opening
                        // neither source models (facade door or balcony,
                        // curtain wall, setback void), ExitsThroughAnOpenEdge.
                        EXPECT_TRUE(source.unit != nullptr
                                        ? std::ranges::any_of(
                                              wallsOf.at(floor),
                                              [&](const mechapunk::KitPiece* piece) {
                                                  return Crosses(way.front().position,
                                                                 way.back().position,
                                                                 piece->minimum,
                                                                 piece->maximum);
                                              }) ||
                                              std::ranges::any_of(
                                                  plans[floor].boxes,
                                                  [&](const WallBox& box) {
                                                      return IsWallAtChest(box) &&
                                                             Crosses(way.front().position,
                                                                     way.back().position,
                                                                     box);
                                                  }) ||
                                              ExitsThroughTheDoor(way.front().position,
                                                                  way.back().position,
                                                                  *source.unit,
                                                                  LotShiftOf(*source.read)) ||
                                              ExitsThroughAnOpenEdge(way.front().position,
                                                                     way.back().position,
                                                                     *source.unit,
                                                                     LotShiftOf(*source.read),
                                                                     wallsOf.at(floor),
                                                                     plans[floor].boxes)
                                        : std::ranges::any_of(
                                              plans[floor].boxes,
                                              [&](const WallBox& box) {
                                                  return IsWallAtChest(box) &&
                                                         Crosses(way.front().position,
                                                                 way.back().position,
                                                                 box);
                                              }));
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
                        const std::vector<const mechapunk::KitPiece*>* walls =
                            source.unit != nullptr ? &wallsOf.at(a.floor) : nullptr;
                        if (walls != nullptr) {
                            for (const mechapunk::KitPiece* piece : *walls) {
                                EXPECT_FALSE(Crosses(a.position, b.position, piece->minimum,
                                                     piece->maximum))
                                    << building.name << " floor " << a.floor << " room "
                                    << room.room.value << " spot " << spot << " leg "
                                    << index << " (" << a.position.x << ", "
                                    << a.position.z << ") -> (" << b.position.x << ", "
                                    << b.position.z << ")";
                            }
                        } else {
                            for (const WallBox& box : plans[a.floor].boxes) {
                                if (IsWallAtChest(box)) {
                                    EXPECT_FALSE(Crosses(a.position, b.position, box))
                                        << building.name << " floor " << a.floor << " room "
                                        << room.room.value << " spot " << spot << " leg "
                                        << index << " (" << a.position.x << ", "
                                        << a.position.z << ") -> (" << b.position.x << ", "
                                        << b.position.z << ")";
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    EXPECT_GT(ways, 1000U);
}

// A venue opened in a workplace's ground floor has its own street door: from
// every spot the way out passes walls only through doors. The way runs over
// the building's plan where the room saves a plan unit (task S6, step S6d),
// the old plate way for the rest.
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
        FloorPlan plan = mechapunk::PlanFloor(building, 0);
        mechapunk::PatchFloorSpots(plan, building, replan, 0);
        // The walls of the ground floor the ways walk on, from the read
        // `WayOut` routes with (PlanWaysTests' ChestWallsOf).
        std::vector<const mechapunk::KitPiece*> walls;
        if (0U < replan.floorRead.size()) {
            walls = ChestWallsOf(replan.reads.at(replan.floorRead.at(0)), 0);
        }
        for (const RoomPlan& room : plan.rooms) {
            const sim::Room* simRoom = nullptr;
            for (const sim::Room& candidate : building.rooms) {
                if (candidate.id == room.room) {
                    simRoom = &candidate;
                }
            }
            const WaySource source = SourceOf(replan, 0, simRoom);
            for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                const std::vector<NavPoint> way =
                    WayOf(simRoom, replan, 0, room, spot,
                          mechapunk::CoreOf(building.style));
                ASSERT_GE(way.size(), 2U);
                EXPECT_TRUE(way.back().outside);
                for (std::size_t index = 1; index < way.size(); ++index) {
                    if (source.unit != nullptr) {
                        for (const mechapunk::KitPiece* piece : walls) {
                            EXPECT_FALSE(Crosses(way[index - 1].position, way[index].position,
                                                 piece->minimum, piece->maximum))
                                << building.name << " spot " << spot;
                        }
                    } else {
                        for (const WallBox& box : plan.boxes) {
                            if (IsWallAtChest(box)) {
                                EXPECT_FALSE(
                                    Crosses(way[index - 1].position, way[index].position, box))
                                    << building.name << " spot " << spot;
                            }
                        }
                    }
                }
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 20U);
}

// Step O6a: a building has as many shafts and elevator doors as the simulation
// gives it cars, the stair points of a way out are the ones between floors, and
// the point before a car's doors stands in the core, clear of its shaft.
TEST(Layout, ShaftsFollowTheCarsOfTheBuilding) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 600});
    std::size_t tall = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        const std::uint32_t cars = sim::CarsOf(building.floors, sim::ElevatorRules{});
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            const FloorPlan plan = mechapunk::PlanFloor(building, floor);
            EXPECT_EQ(plan.elevatorCars, cars);
            const auto doors = static_cast<std::uint32_t>(std::ranges::count_if(
                plan.props, [](const mechapunk::PlacedProp& prop) {
                    return prop.kind == mechapunk::PropKind::ElevatorDoors;
                }));
            EXPECT_EQ(doors, cars) << building.name;
            for (std::uint32_t car = 0; car < cars; ++car) {
                const NavPoint front =
                    mechapunk::ElevatorDoor(cars, car, floor, mechapunk::CoreOf(building.style));
                for (const WallBox& box : plan.boxes) {
                    const bool inside = front.position.x > box.minimum.x &&
                                        front.position.x < box.maximum.x &&
                                        front.position.z > box.minimum.z &&
                                        front.position.z < box.maximum.z &&
                                        box.maximum.y > kChest;
                    EXPECT_FALSE(inside && box.color.x == 0.2F) << building.name;
                }
            }
        }
        tall += cars == 2 ? 1 : 0;
    }
    EXPECT_GT(tall, 0U) << "no building of 11 floors in the test city";
}

TEST(Layout, FlightsAreTheStairPartOfAWayOut) {
    constexpr mechapunk::CorePlace kWest = mechapunk::CorePlace::West;
    EXPECT_TRUE(mechapunk::Flights(2, 2, kWest).empty());
    const std::vector<NavPoint> down = mechapunk::Flights(3, 0, kWest);
    const std::vector<NavPoint> up = mechapunk::Flights(0, 3, kWest);
    ASSERT_EQ(down.size(), up.size());
    for (std::size_t index = 0; index < down.size(); ++index) {
        EXPECT_EQ(down[index].position, up[down.size() - 1 - index].position);
        EXPECT_EQ(down[index].floor, up[down.size() - 1 - index].floor);
    }
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    for (const sim::Building& building : world.State().city.buildings) {
        if (building.floors < 4 || building.kind != sim::BuildingKind::Habitat ||
            mechapunk::CoreOf(building.style) != kWest) {
            continue;
        }
        const FloorPlan plan = mechapunk::PlanFloor(building, 3);
        for (const RoomPlan& room : plan.rooms) {
            const std::vector<NavPoint> way = mechapunk::WayOut(room, 0, 3, kWest);
            const std::vector<NavPoint> toCore = mechapunk::WayToCore(room, 0, 3, kWest);
            ASSERT_GE(way.size(), toCore.size() + down.size() + 2);
            for (std::size_t index = 0; index < down.size(); ++index) {
                EXPECT_EQ(way[toCore.size() + index].position, down[index].position);
                EXPECT_EQ(way[toCore.size() + index].floor, down[index].floor);
            }
            return;
        }
    }
    ADD_FAILURE() << "no home of four floors in the test city";
}
