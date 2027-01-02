// The walks kept while a step lasts: the same points as those built anew at
// any minute of it, and gone when the route or a building changes.
// REQ-363
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "StepWays.hpp"

namespace sim = mechapunk::sim;
using mechapunk::KeptWay;
using mechapunk::StepWays;
using mechapunk::WalkPoint;

namespace {

const sim::EntityId kRobot{7};
const sim::EntityId kHome{3};

std::vector<sim::RouteStep> Route() {
    return {{.kind = sim::StepKind::Indoors, .starts = 10.0, .ends = 11.0, .building = kHome},
            {.kind = sim::StepKind::Elevator, .starts = 11.0, .ends = 14.0, .building = kHome, .toFloor = 3},
            {.kind = sim::StepKind::Street, .starts = 14.0, .ends = 20.0}};
}

WalkPoint At(float x, sim::EntityId building, std::uint32_t floor) {
    return {.position = {x, 0.0F, 2.0F * x}, .spread = 0.0F, .building = building, .floor = floor};
}

KeptWay Way() {
    KeptWay way{.route = Route(), .step = 1, .departs = 10, .arrives = 20, .buildings = {kHome}};
    way.walk = {At(1.0F, kHome, 2), At(4.0F, kHome, 5)};
    return way;
}

}  // namespace

TEST(StepWays, AKeptWalkIsFoundOnlyForTheStepItWasBuiltFor) {
    StepWays ways;
    ways.Keep(kRobot, Way());
    std::vector<sim::RouteStep> route = Route();
    const KeptWay* entry = ways.Find(kRobot, route, 1, 10, 20);
    ASSERT_NE(entry, nullptr);
    EXPECT_EQ(entry->walk.size(), 2U);
    EXPECT_EQ(ways.Find(sim::EntityId{8}, route, 1, 10, 20), nullptr);
    EXPECT_EQ(ways.Find(kRobot, route, 2, 10, 20), nullptr);  // The next step.
    EXPECT_EQ(ways.Find(kRobot, route, 1, 10, 21), nullptr);  // Another trip.
    // A car came to the call: its boarding minute, its car, the place in it.
    route[1].boards = 11.5;
    EXPECT_EQ(ways.Find(kRobot, route, 1, 10, 20), nullptr);
    route = Route();
    route[1].car = 1;
    EXPECT_EQ(ways.Find(kRobot, route, 1, 10, 20), nullptr);
    route = Route();
    route.pop_back();
    EXPECT_EQ(ways.Find(kRobot, route, 1, 10, 20), nullptr);
}

TEST(StepWays, ABuildingPlannedAnewTakesItsWalksWithIt) {
    StepWays ways;
    ways.Keep(kRobot, Way());
    ways.Drop(sim::EntityId{99});
    EXPECT_EQ(ways.Size(), 1U);
    ways.Drop(kHome);
    EXPECT_EQ(ways.Size(), 0U);
    ways.Keep(kRobot, Way());
    ways.Clear();
    EXPECT_EQ(ways.Size(), 0U);
}

