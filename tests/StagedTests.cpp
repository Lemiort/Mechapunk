// The staged world builder (task Z, step Z4): a stage built by hand
// validates, runs, and gives the same outcome on every seed.

#include <gtest/gtest.h>

#include <cstdint>

#include "Staged.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// A home, an office and three workers: the stage validates, its economy is
// founded on it, and a day runs with the money adding up.
TEST(Staged, AStageValidatesAndRunsADay) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed);
        const sim::EntityId home = stage.Home(4);
        const sim::EntityId office = stage.Workspace(4);
        for (int robot = 0; robot != 3; ++robot) {
            stage.Robot({.home = home, .job = office});
        }
        sim::World world = stage.Build();
        ASSERT_EQ(world.State().robots.size(), 3U);
        ASSERT_EQ(world.State().city.buildings.size(), 2U);
        EXPECT_TRUE(world.State().gangs.empty());
        world.RunFor(sim::kMinutesPerDay);
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
        EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
    });
}

// A healthy worker with no days off clocks in on time, on every seed: its
// commute is planned from the walk the stage fixes, so the runtime stream
// only moves when it sets off, never whether it is late.
TEST(Staged, AHealthyWorkerClocksInOnTime) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed);
        const sim::EntityId home = stage.Home(1);
        const sim::EntityId office = stage.Workspace(1);
        const sim::EntityId worker = stage.Robot({.home = home, .job = office});
        sim::World world = stage.Build();
        std::uint32_t clockedIn = 0;
        world.SetEventSink([&](const sim::SimEvent& event) {
            if (event.kind == sim::EventKind::ClockedIn && event.robot == worker) {
                ++clockedIn;
                EXPECT_EQ(event.room, office);
                EXPECT_EQ(event.minutes, 0U) << "minutes late";
            }
        });
        world.RunFor(sim::kMinutesPerDay);
        EXPECT_EQ(clockedIn, 1U);
    });
}

