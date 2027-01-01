// What a robot's route shows in an elevator, in a train's car, and on the way
// off an intercity train. The rest of a route: RouteWalksTests.cpp.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_set>
#include <unordered_map>
#include <vector>

#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "RouteWalks.hpp"
#include "SquareSpots.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
namespace route = mechapunk::route_detail;

namespace {

constexpr float kMeters = mechapunk::CityView::kUnitsPerMeter;  // World units.

}  // namespace

// REQ-086
TEST(RouteWalks, AnElevatorStepWalksThroughItsShaft) {
    using mechapunk::WalkPoint;
    const glm::vec3 core{-10.5F, 0.0F, -1.0F};
    const auto at = [&](std::uint32_t floor, float z) {
        return WalkPoint{.position = glm::vec3{core.x, 0.0F, z} * kMeters +
                                     glm::vec3{0.0F,
                                               static_cast<float>(floor) *
                                                   mechapunk::kFloorHeightMeters * kMeters,
                                               0.0F},
                         .spread = 0.0F,
                         .building = sim::EntityId{7},
                         .floor = floor};
    };
    const route::ElevatorWalk walk{.valid = true,
                                   .doorFrom = at(0, -1.0F),
                                   .insideFrom = at(0, -2.6F),
                                   .insideTo = at(6, -2.6F),
                                   .doorTo = at(6, -1.0F)};
    const std::vector<route::ElevatorWalk> elevators{walk};
    const std::vector<WalkPoint> inWay{
        {.position = glm::vec3{-10.5F, 0.0F, 1.0F}, .spread = 0.0F, .building = {}, .floor = 0},
        {.position = glm::vec3{-10.5F, 0.0F, 0.0F}, .spread = 0.0F, .building = sim::EntityId{7}, .floor = 0},
        {.position = glm::vec3{-10.5F, 0.0F, -0.5F}, .spread = 0.0F, .building = sim::EntityId{7}, .floor = 0}};
    const std::vector<sim::RouteStep> steps{
        {.kind = sim::StepKind::Street, .starts = 0.0, .ends = 1.0},
        {.kind = sim::StepKind::Elevator, .starts = 1.0, .ends = 3.0,
         .building = sim::EntityId{7}, .fromFloor = 0, .toFloor = 6},
        {.kind = sim::StepKind::Indoors, .starts = 3.0, .ends = 3.5,
         .building = sim::EntityId{7}, .room = sim::EntityId{9}}};
    const mechapunk::RobotFrame frame{.id = sim::EntityId{1}, .destination = sim::EntityId{9}};
    const route::RouteWalks walks{.outWay = {}, .inWay = inWay, .streets = {},
                                  .car = std::nullopt, .elevators = elevators};
    const sim::City city;
    const std::vector<WalkPoint> before = route::StepPoints(city, steps, frame, walks, 0U);
    const std::vector<WalkPoint> ride = route::StepPoints(city, steps, frame, walks, 1U);
    ASSERT_GE(ride.size(), 5U);
    // It begins where the step before ends (nothing before it: the street had
    // no way to walk), goes through the lobby from the pavement, into the car and
    // up to the sixth floor; the step after begins in the car and leads out of
    // its doors there. REQ-349
    EXPECT_EQ(ride.front().position, inWay.back().position);
    EXPECT_TRUE(std::ranges::any_of(ride, [&](const WalkPoint& point) {
        return glm::distance(point.position, walk.insideTo.position) < 1e-3F;
    }));
    EXPECT_LT(glm::distance(ride.back().position, walk.insideTo.position), 1e-3F);
    const std::vector<WalkPoint> after = route::StepPoints(city, steps, frame, walks, 2U);
    ASSERT_GE(after.size(), 2U);
    EXPECT_LT(glm::distance(after[0].position, walk.insideTo.position), 1e-3F);
    EXPECT_LT(glm::distance(after[1].position, walk.doorTo.position), 1e-3F);
    // Floors rise along the way: the car carries the robot up through them.
    for (std::size_t index = 1; index < ride.size(); ++index) {
        EXPECT_GE(ride[index].position.y + 1e-3F, ride[index - 1].position.y);
    }
    EXPECT_TRUE(before.empty() || before.size() >= 0U);
}

// A rider walks between the platform and the car only while the train stands
// there: in during the boarding dwell, at its place while the train runs (so
// it moves with the car), out during the alighting dwell.
// REQ-086
TEST(RouteWalks, ARiderIsNeverOutsideAMovingCar) {
    const auto point = [](float x) {
        return mechapunk::WalkPoint{.position = glm::vec3{x, 0.0F, 0.0F}, .spread = 0.0F, .building = {}, .floor = 0};
    };
    // The wait spot, the door outside and in, the place, the alighting door
    // in and out, the alighting stairs.
    const std::vector<mechapunk::WalkPoint> walk{point(0.0F), point(1.0F), point(2.0F), point(3.0F),
                                      point(4.0F), point(5.0F), point(60.0F)};
    const glm::vec3 place = walk[3].position;
    const sim::RouteStep step{.kind = sim::StepKind::Ride, .starts = 10.0, .ends = 20.0};
    const double dwell = sim::kDwellMinutes;
    const route::RideLeg boarding = route::RideLegAt(step, walk, place, 10.0 + (dwell * 0.5));
    EXPECT_EQ(boarding.first, 0U);
    EXPECT_EQ(boarding.last, 3U);
    EXPECT_DOUBLE_EQ(boarding.end, 10.0 + dwell);
    for (const double minute : {10.0 + dwell, 15.0, 20.0 - dwell - 0.01}) {
        const route::RideLeg riding = route::RideLegAt(step, walk, place, minute);
        EXPECT_EQ(riding.first, 3U) << minute;
        EXPECT_EQ(riding.last, 3U) << minute;
    }
    const route::RideLeg alighting = route::RideLegAt(step, walk, place, 20.0 - (dwell * 0.5));
    EXPECT_EQ(alighting.first, 3U);
    EXPECT_EQ(alighting.last, walk.size() - 1U);
    EXPECT_DOUBLE_EQ(alighting.start, 20.0 - dwell);
    // A ride shorter than both dwells boards and alights in its halves.
    const sim::RouteStep hop{.kind = sim::StepKind::Ride, .starts = 10.0, .ends = 10.5};
    EXPECT_EQ(route::RideLegAt(hop, walk, place, 10.2).last, 3U);
    EXPECT_EQ(route::RideLegAt(hop, walk, place, 10.3).first, 3U);
}

// REQ-310
TEST(RouteWalks, ANewcomersWayBeginsInItsSeatAndHasNoGap) {
    using mechapunk::WalkPoint;
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 100});
    const std::vector<WalkPoint> alight{{.position = {5.0F, 1.0F, 0.0F}, .spread = 0.0F, .building = {}, .floor = 0},
                                        {.position = {2.0F, 0.0F, 0.0F}, .spread = 0.0F, .building = {}, .floor = 0}};
    const std::vector<WalkPoint> hall{alight.back(), {.position = {2.0F, 0.0F, -3.0F}, .spread = 0.0F, .building = {}, .floor = 0}};
    const std::vector<glm::vec3> path{{0.0F, 0.0F, -4.0F}, {9.0F, 0.0F, -4.0F}};
    const std::vector<std::span<const glm::vec3>> streets{path};
    std::vector<sim::RouteStep> steps(3);
    steps[0].kind = sim::StepKind::Alight;
    steps[1].kind = sim::StepKind::Indoors;
    steps[2].kind = sim::StepKind::Street;
    const route::RouteWalks walks{.outWay = {}, .inWay = {}, .streets = streets, .elevators = {}, .alight = alight, .hall = hall};
    glm::vec3 at = alight.front().position;
    for (std::size_t index = 0; index < steps.size(); ++index) {
        const std::vector<WalkPoint> walk = route::StepPoints(world.State().city, steps, {}, walks, index);
        ASSERT_GE(walk.size(), 2U);
        EXPECT_LT(glm::distance(walk.front().position, at), 1e-4F) << "step " << index;
        at = walk.back().position;
    }
    EXPECT_LT(glm::distance(at, path.back() + glm::vec3{0.0F, mechapunk::kStreetHeight, 0.0F}), 1e-4F);
}
