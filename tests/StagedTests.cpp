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

namespace {

// Settings where every pair in a room talks, and the crime rule under test
// always fires once it is asked: the outcome is the rule's, not the dice's.
sim::SimSettings CertainCrime() {
    sim::SimSettings settings;
    settings.social.venueTalkPercent = 100;
    settings.crime.fightPercent = 100;
    settings.crime.robberyPercent = 100;
    return settings;
}

struct Counts {
    std::uint32_t fights{};
    std::uint32_t robberies{};
    std::uint32_t arrests{};
    sim::EntityId robber;
    sim::EntityId arrested;
};

Counts RunAndCount(sim::World& world, sim::Tick minutes) {
    Counts counts;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::Fought) {
            ++counts.fights;
        } else if (event.kind == sim::EventKind::Robbed) {
            ++counts.robberies;
            counts.robber = event.otherRobot;
        } else if (event.kind == sim::EventKind::Arrested) {
            ++counts.arrests;
            counts.arrested = event.otherRobot;
        }
    });
    world.RunFor(minutes);
    return counts;
}

constexpr sim::Tick kAfternoon = 14 * sim::kMinutesPerHour;
constexpr sim::Tick kLateEvening = 21 * sim::kMinutesPerHour;

}  // namespace

// Two members of rival gangs drinking in one bar in the afternoon fight, on
// every seed; no robbery, which is a night crime.
TEST(Staged, RivalMembersInABarFight) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kAfternoon, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Rival);
        const sim::Tick hold = stage.Start() + sim::kMinutesPerHour;
        for (const sim::EntityId gang : {jackals, saints}) {
            stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                         .gang = gang, .holdUntil = hold});
        }
        sim::World world = stage.Build();
        const Counts counts = RunAndCount(world, 30);
        EXPECT_GE(counts.fights, 1U);
        EXPECT_EQ(counts.robberies, 0U);
    });
}

// Members of friendly gangs in the same bar never fight.
TEST(Staged, FriendlyMembersInABarDoNotFight) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kAfternoon, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Friendly);
        const sim::Tick hold = stage.Start() + sim::kMinutesPerHour;
        for (const sim::EntityId gang : {jackals, saints}) {
            stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                         .gang = gang, .holdUntil = hold});
        }
        sim::World world = stage.Build();
        EXPECT_EQ(RunAndCount(world, 30).fights, 0U);
    });
}

// At night a member robs the stranger it shares a bar with, on every seed.
TEST(Staged, AMemberRobsAStrangerAtNight) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kLateEvening, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::Tick hold = stage.Start() + sim::kMinutesPerHour;
        const sim::EntityId member =
            stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                         .gang = jackals, .holdUntil = hold});
        stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                     .holdUntil = hold});
        sim::World world = stage.Build();
        const Counts counts = RunAndCount(world, 30);
        EXPECT_GE(counts.robberies, 1U);
        EXPECT_EQ(counts.robber, member);
        EXPECT_EQ(counts.arrests, 0U);
    });
}

// The same night with an officer on patrol in the bar: the member is
// arrested instead, and nobody is robbed.
TEST(Staged, AnOfficerInTheBarArrestsTheRobber) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kLateEvening, CertainCrime());
        const sim::EntityId home = stage.Home(3);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId station = stage.PoliceStation();
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::Tick hold = stage.Start() + sim::kMinutesPerHour;
        const sim::EntityId member =
            stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                         .gang = jackals, .holdUntil = hold});
        stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                     .holdUntil = hold});
        // An officer on its rounds stands in the venue at work.
        stage.Robot({.home = home, .job = station, .at = bar,
                     .activity = sim::RobotActivity::Working, .patrol = bar,
                     .holdUntil = hold});
        sim::World world = stage.Build();
        const Counts counts = RunAndCount(world, 30);
        EXPECT_GE(counts.arrests, 1U);
        EXPECT_EQ(counts.arrested, member);
        EXPECT_EQ(counts.robberies, 0U);
    });
}
