#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Interior.hpp"
#include "mechapunk/sim/BuildingForm.hpp"
#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::FloorPlan;
using mechapunk::NavPoint;
using mechapunk::RoomPlan;
using mechapunk::WallBox;

namespace {
// Chest height: above window sills, below door tops.
constexpr float kChest = 1.2F;

// Whether the segment from a to b on the floor crosses the footprint of
// `box`, shrunk by a centimeter so grazing a door frame is fine.
bool Crosses(glm::vec3 a, glm::vec3 b, const WallBox& box) {
    constexpr float kSlack = 0.01F;
    float enter = 0.0F;
    float exit = 1.0F;
    for (const int axis : {0, 2}) {
        const float low = box.minimum[axis] + kSlack;
        const float high = box.maximum[axis] - kSlack;
        const float delta = b[axis] - a[axis];
        if (std::abs(delta) < 1e-6F) {
            if (a[axis] <= low || a[axis] >= high) {
                return false;
            }
            continue;
        }
        float near = (low - a[axis]) / delta;
        float far = (high - a[axis]) / delta;
        if (near > far) {
            std::swap(near, far);
        }
        enter = std::max(enter, near);
        exit = std::min(exit, far);
        if (enter >= exit) {
            return false;
        }
    }
    return true;
}

bool IsWallAtChest(const WallBox& box) {
    return box.minimum.y <= kChest && box.maximum.y >= kChest;
}
}  // namespace

// From every spot of every room, and from every room's door, the way out
// passes walls only through doors and ends on the pavement of the ground
// floor, changing floor one flight at a time.
TEST(Layout, WaysOutPassThroughDoors) {
    const sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    std::size_t ways = 0;
    for (const sim::Building& building : world.State().city.buildings) {
        std::vector<FloorPlan> plans;
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            plans.push_back(mechapunk::PlanFloor(building, floor));
        }
        for (std::uint32_t floor = 0; floor < building.floors; ++floor) {
            for (const RoomPlan& room : plans[floor].rooms) {
                for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                    const std::vector<NavPoint> way =
                        mechapunk::WayOut(room, spot, floor, sim::CoreOf(building.style));
                    ++ways;
                    ASSERT_GE(way.size(), 2U);
                    if (room.home && spot == 0 && floor > 0) {
                        // Straight from the bed to the street would go
                        // through walls, which the check must notice.
                        EXPECT_TRUE(std::ranges::any_of(
                            plans[floor].boxes, [&](const WallBox& box) {
                                return IsWallAtChest(box) &&
                                       Crosses(way.front().position, way.back().position, box);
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
    EXPECT_GT(ways, 1000U);
}

// A venue opened in a workplace's ground floor has its own street door: from
// every spot the way out passes walls only through doors.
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
        const FloorPlan plan = mechapunk::PlanFloor(building, 0);
        for (const RoomPlan& room : plan.rooms) {
            for (std::size_t spot = 0; spot <= room.spots.size(); ++spot) {
                const std::vector<NavPoint> way =
                    mechapunk::WayOut(room, spot, 0, sim::CoreOf(building.style));
                ASSERT_GE(way.size(), 2U);
                EXPECT_TRUE(way.back().outside);
                for (std::size_t index = 1; index < way.size(); ++index) {
                    for (const WallBox& box : plan.boxes) {
                        if (IsWallAtChest(box)) {
                            EXPECT_FALSE(Crosses(way[index - 1].position, way[index].position, box))
                                << building.name << " spot " << spot;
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
                    mechapunk::ElevatorDoor(cars, car, floor, sim::CoreOf(building.style));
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
    constexpr sim::CorePlace kWest = sim::CorePlace::West;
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
            sim::CoreOf(building.style) != kWest) {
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
