// The rows of the robot page's route (task O, step O11), from the routes of the
// walking robots of a generated city.
#include <gtest/gtest.h>

#include <cstddef>
#include <memory>

#include "RouteLists.hpp"
#include "SimulationHost.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// REQ-087
TEST(RouteLists, EveryStepOfAWalkingRobotsRouteGetsARow) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 2000});
    std::size_t checked = 0;
    std::size_t withCurrent = 0;
    for (int sample = 0; sample < 6 && checked < 200; ++sample) {
        for (std::uint32_t minute = 0; minute < sim::kMinutesPerDay / 4; ++minute) {
            world.Step();
        }
        const double now = static_cast<double>(world.State().tick);
        for (const sim::Robot& robot : world.State().robots) {
            if (robot.activity != sim::RobotActivity::Walking || robot.route.empty()) {
                continue;
            }
            mechapunk::RobotFrame frame{.id = robot.id};
            frame.route = std::make_shared<const std::vector<sim::RouteStep>>(robot.route);
            const auto rows = mechapunk::RouteRows(frame, world.State().city, now);
            ASSERT_EQ(rows.size(), robot.route.size());
            std::size_t current = 0;
            for (std::size_t index = 0; index < rows.size(); ++index) {
                EXPECT_FALSE(rows[index].text.empty());
                EXPECT_EQ(rows[index].kind, robot.route[index].kind);
                EXPECT_EQ(rows[index].starts, robot.route[index].starts);
                current += rows[index].current ? 1U : 0U;
                if (robot.route[index].kind == sim::StepKind::Ride) {
                    EXPECT_TRUE(rows[index].line.has_value());
                }
            }
            EXPECT_LE(current, 1U);
            withCurrent += current;
            ++checked;
        }
    }
    EXPECT_GT(checked, 0U);
    EXPECT_GT(withCurrent, 0U);
}

// REQ-087
TEST(RouteLists, ARobotWithoutARouteHasNoRows) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 50});
    const mechapunk::RobotFrame frame{};
    EXPECT_TRUE(mechapunk::RouteRows(frame, world.State().city, 0.0).empty());
}
