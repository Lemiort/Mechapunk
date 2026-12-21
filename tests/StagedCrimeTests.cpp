// REQ-178
// Crime on staged scenes (task Z, step Z5): fights, robberies, arrests,
// patrols, gangs joined and left, and the rap sheet a robot keeps. Each scene
// holds only the robots and rooms its rule needs, each rule's chance is set to
// certain where it has one, and every test runs on seeds 1 to 10.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>

#include "Staged.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Gangs.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr sim::Tick kAfternoon = 14 * sim::kMinutesPerHour;
constexpr sim::Tick kLateEvening = 21 * sim::kMinutesPerHour;
// Robots in a room talk every ten minutes (`kSocialPeriod`, WorldInternal.hpp).
constexpr sim::Tick kSocialPeriod = 10;

// Every pair in a room talks, and a crime the pair could commit happens.
sim::SimSettings CertainCrime() {
    sim::SimSettings settings;
    settings.social.venueTalkPercent = 100;
    settings.crime.fightPercent = 100;
    settings.crime.robberyPercent = 100;
    return settings;
}

// A robot drinking in \`bar\`, kept there for the next hour.
staged::RobotSpec Drinker(const staged::Stage& stage, sim::EntityId home, sim::EntityId bar,
                          sim::EntityId gang = {}) {
    return {.home = home, .at = bar, .activity = sim::RobotActivity::Visiting, .gang = gang,
            .holdUntil = stage.Start() + sim::kMinutesPerHour};
}

const sim::Robot& RobotIn(const sim::World& world, sim::EntityId id) {
    return *std::ranges::find(world.State().robots, id, &sim::Robot::id);
}

std::int32_t AffinityTo(const sim::Robot& robot, sim::EntityId other) {
    const auto bond = std::ranges::find(robot.bonds, other, &sim::Bond::robot);
    return bond == robot.bonds.end() ? 0 : bond->affinity;
}

bool Remembers(const sim::Robot& robot, sim::MemoryKind kind, sim::EntityId other) {
    return std::ranges::any_of(robot.memories, [&](const sim::Memory& memory) {
        return memory.kind == kind && memory.robot == other;
    });
}

std::size_t PartsHurt(const sim::Robot& robot) {
    return static_cast<std::size_t>(std::ranges::count_if(
        robot.body.parts, [](const sim::PartState& part) { return part.condition < sim::kWholePart; }));
}

}  // namespace

// Two members of rival gangs in one bar in the afternoon fight; no robbery,
// which is a night crime.
// REQ-013
TEST(StagedCrime, RivalMembersInABarFight) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kAfternoon, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Rival);
        stage.Robot(Drinker(stage, home, bar, jackals));
        stage.Robot(Drinker(stage, home, bar, saints));
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(30);
        EXPECT_GE(log.Count(sim::EventKind::Fought), 1U);
        EXPECT_EQ(log.Count(sim::EventKind::Robbed), 0U);
    });
}

// Members of friendly gangs in the same bar never fight.
TEST(StagedCrime, FriendlyMembersInABarDoNotFight) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kAfternoon, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Friendly);
        stage.Robot(Drinker(stage, home, bar, jackals));
        stage.Robot(Drinker(stage, home, bar, saints));
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(30);
        EXPECT_EQ(log.Count(sim::EventKind::Fought), 0U);
    });
}

// A fight hurts one part of each fighter (step L6): one social period, one
// fight, one part each. With the blow at no harm, no part is touched, so only
// the fight can have done it.
// REQ-060
TEST(StagedCrime, AFightHurtsOnePartOfEachFighter) {
    const auto hurt = [](std::uint64_t seed, std::int64_t blow) {
        sim::SimSettings settings = CertainCrime();
        settings.crime.fightPartDamage = blow;
        settings.crime.fightWear = 0;
        staged::Stage stage(seed, kAfternoon, settings);
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Rival);
        const sim::EntityId first = stage.Robot(Drinker(stage, home, bar, jackals));
        const sim::EntityId second = stage.Robot(Drinker(stage, home, bar, saints));
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(kSocialPeriod);
        EXPECT_EQ(log.Count(sim::EventKind::Fought), 1U);
        return std::pair{PartsHurt(RobotIn(world, first)), PartsHurt(RobotIn(world, second))};
    };
    staged::ForEachSeed(10, [&](std::uint64_t seed) {
        EXPECT_EQ(hurt(seed, sim::kWholePart), std::pair(std::size_t{1}, std::size_t{1}));
        EXPECT_EQ(hurt(seed, 0), std::pair(std::size_t{0}, std::size_t{0}));
    });
}

// At night a member robs the stranger it shares a bar with: the loot leaves
// the victim's pocket for the robber's, credit for credit, and the money
// still adds up. Nothing else moves their credits in the half hour - both
// are held in the bar.
// REQ-010
TEST(StagedCrime, ARobberyMovesTheLootAndMoneyAddsUp) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kLateEvening, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId member = stage.Robot(Drinker(stage, home, bar, jackals));
        const sim::EntityId stranger = stage.Robot(Drinker(stage, home, bar));
        const std::int64_t before = stage.RobotOf(stranger).credits;
        const std::int64_t robberBefore = stage.RobotOf(member).credits;
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(30);
        std::int64_t loot = 0;
        for (const sim::SimEvent& event : log.Events()) {
            if (event.kind == sim::EventKind::Robbed) {
                EXPECT_EQ(event.robot, stranger);
                EXPECT_EQ(event.otherRobot, member);
                loot += event.credits;
            }
        }
        EXPECT_GT(loot, 0);
        EXPECT_EQ(log.Count(sim::EventKind::Arrested), 0U);
        EXPECT_EQ(RobotIn(world, stranger).credits, before - loot);
        EXPECT_EQ(RobotIn(world, member).credits, robberBefore + loot);
        EXPECT_GT(world.State().today.robbedCredits, 0);
        EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
    });
}

// The same night with an officer on its rounds in the bar: the member is
// arrested instead, nobody is robbed, the fine goes to City Hall, the rap
// sheet grows, and both cards name the other (B15).
// REQ-011
// REQ-017
TEST(StagedCrime, AnOfficerInTheBarTurnsTheRobberyIntoAnArrest) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed, kLateEvening, CertainCrime());
        const sim::EntityId home = stage.Home(3);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId station = stage.PoliceStation();
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId member = stage.Robot(Drinker(stage, home, bar, jackals));
        const sim::EntityId stranger = stage.Robot(Drinker(stage, home, bar));
        // An officer on its rounds stands in the venue at work.
        const sim::EntityId officer =
            stage.Robot({.home = home, .job = station, .at = bar,
                         .activity = sim::RobotActivity::Working, .patrol = bar,
                         .holdUntil = stage.Start() + sim::kMinutesPerHour});
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(30);
        const std::size_t arrests = log.Count(sim::EventKind::Arrested);
        EXPECT_GE(arrests, 1U);
        EXPECT_EQ(log.Count(sim::EventKind::Robbed), 0U);
        for (const sim::SimEvent& event : log.Events()) {
            if (event.kind == sim::EventKind::Arrested) {
                EXPECT_EQ(event.robot, officer);
                EXPECT_EQ(event.otherRobot, member);
            }
        }
        const sim::Robot& robber = RobotIn(world, member);
        EXPECT_EQ(robber.arrests, arrests);
        EXPECT_EQ(RobotIn(world, stranger).credits, 500);
        // Each fine is the robber's credits up to 100.
        EXPECT_EQ(robber.credits, 500 - (100 * static_cast<std::int64_t>(arrests)));
        EXPECT_TRUE(Remembers(robber, sim::MemoryKind::Arrested, officer));
        EXPECT_TRUE(Remembers(RobotIn(world, officer), sim::MemoryKind::ArrestedSomeone, member));
        EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
    });
}

// An officer on shift is a rival to a gang member it talks to (B4): on top
// of what the talk was worth, both feelings drop by 20. One social period
// gives the pair exactly one talk; two robots with no interests talk like
// strangers, which moves a feeling by -5 to +3, so with the rule it lands in
// -25 to -17. The same talk with a robot that is no officer stays in -5 to +3.
TEST(StagedCrime, AnOfficerCoolsTheBondToAMember) {
    const auto feelings = [](std::uint64_t seed, bool officerOnShift) {
        staged::Stage stage(seed, kAfternoon, CertainCrime());
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId station = stage.PoliceStation();
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId member = stage.Robot(Drinker(stage, home, bar, jackals));
        const sim::EntityId other =
            officerOnShift
                ? stage.Robot({.home = home, .job = station, .at = bar,
                               .activity = sim::RobotActivity::Working, .patrol = bar,
                               .holdUntil = stage.Start() + sim::kMinutesPerHour})
                : stage.Robot(Drinker(stage, home, bar));
        sim::World world = stage.Build();
        world.RunFor(kSocialPeriod);
        return std::pair{AffinityTo(RobotIn(world, member), other),
                         AffinityTo(RobotIn(world, other), member)};
    };
    staged::ForEachSeed(10, [&](std::uint64_t seed) {
        const auto [memberSide, officerSide] = feelings(seed, true);
        EXPECT_GE(memberSide, -25);
        EXPECT_LE(memberSide, -17);
        EXPECT_GE(officerSide, -25);
        EXPECT_LE(officerSide, -17);
        const auto [plainSide, strangerSide] = feelings(seed, false);
        EXPECT_GE(plainSide, -5);
        EXPECT_LE(plainSide, 3);
        EXPECT_GE(strangerSide, -5);
        EXPECT_LE(strangerSide, 3);
    });
}

// An officer at its station picks, on the hour, a venue robbed in the last
// hour (B14) over one that was not, both in reach: the chronicle's robbery
// sends it to the right bar on every seed.
// REQ-012
TEST(StagedCrime, AnOfficerPatrolsTheBarThatWasRobbed) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        // The stage starts a minute before the hour: the clock moves on
        // before robots act, so the officer acts at 10:00 itself.
        const sim::Tick hour = 10 * sim::kMinutesPerHour;
        const sim::Tick start = hour - 1;
        staged::Stage stage(seed, start);
        const sim::EntityId home = stage.Home(1);
        const sim::EntityId station = stage.PoliceStation();
        const sim::EntityId quiet = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId robbed = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId officer =
            stage.Robot({.home = home, .job = station, .at = station,
                         .activity = sim::RobotActivity::Working, .holdUntil = hour});
        stage.RobotOf(officer).shiftStartsAt = 9 * sim::kMinutesPerHour;
        stage.State().chronicle.push_back(
            {.tick = start - 30, .kind = sim::EventKind::Robbed, .room = robbed});
        sim::World world = stage.Build();
        world.RunFor(2);
        const sim::Robot& after = RobotIn(world, officer);
        EXPECT_EQ(after.patrol, robbed) << "the quiet bar is " << quiet.value;
        EXPECT_EQ(after.destination, robbed);
    });
}

// A member with three arrests leaves its gang at midnight, always; and of a
// crowd of jobless young robots in a gang's turf dorm some join it. The join
// chance is fixed at 4 per cent for such a robot, so four hundred of them
// leave none joining with a chance of 0.96^400, under one in ten million.
// REQ-009
TEST(StagedCrime, RobotsJoinAndLeaveGangsAtMidnight) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::Tick start = sim::kMinutesPerDay - 10;
        staged::Stage stage(seed, start);
        const sim::EntityId dorm = stage.Home(401, sim::ApartmentClass::Dorm);
        const sim::EntityId jackals = stage.Gang("Jackals", dorm);
        const sim::EntityId convict =
            stage.Robot({.home = dorm, .gang = jackals, .holdUntil = start + 60});
        stage.RobotOf(convict).arrests = 3;
        for (int robot = 0; robot != 400; ++robot) {
            stage.Robot({.home = dorm, .holdUntil = start + 60});
        }
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(20);
        EXPECT_FALSE(RobotIn(world, convict).gang.IsValid());
        EXPECT_GE(log.Count(sim::EventKind::LeftGang), 1U);
        EXPECT_GE(log.Count(sim::EventKind::JoinedGang), 1U);
        for (const sim::SimEvent& event : log.Events()) {
            if (event.kind == sim::EventKind::JoinedGang) {
                EXPECT_EQ(RobotIn(world, event.robot).gang, jackals);
            }
        }
    });
}

// A robot keeps its rap sheet: the store holds twelve memories of ordinary
// life and twelve of crime, so a thirteenth ordinary memory pushes out the
// oldest ordinary one and never the arrest. The robot below has its arrest,
// then twelve ordinary memories; leaving its gang at midnight (three
// arrests) adds a thirteenth. A single store of twelve would have lost the
// arrest.
// REQ-018
TEST(StagedCrime, ARobotKeepsItsRapSheetAsLongAsItFits) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::Tick start = sim::kMinutesPerDay - 10;
        staged::Stage stage(seed, start);
        const sim::EntityId home = stage.Home(1);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId convict =
            stage.Robot({.home = home, .gang = jackals, .holdUntil = start + 60});
        sim::Robot& robot = stage.RobotOf(convict);
        robot.arrests = 3;
        robot.memories.push_back({.tick = 10, .kind = sim::MemoryKind::Arrested, .room = home});
        for (sim::Tick tick = 20; tick != 140; tick += 10) {
            robot.memories.push_back({.tick = tick, .kind = sim::MemoryKind::FoundJob});
        }
        sim::World world = stage.Build();
        world.RunFor(20);
        const sim::Robot& after = RobotIn(world, convict);
        EXPECT_TRUE(std::ranges::any_of(after.memories, [](const sim::Memory& memory) {
            return memory.kind == sim::MemoryKind::Arrested;
        })) << "the arrest was pushed out";
        EXPECT_TRUE(std::ranges::any_of(after.memories, [](const sim::Memory& memory) {
            return memory.kind == sim::MemoryKind::LeftGang;
        }));
        EXPECT_EQ(after.memories.size(), 13U);
        EXPECT_FALSE(std::ranges::any_of(after.memories, [](const sim::Memory& memory) {
            return memory.tick == 20;
        })) << "the oldest ordinary memory stays";
    });
}

// A gang outing (B14b) goes only to venues round one gang's turf, the
// member's own or a rival's: with every outing a gang outing, a member never
// drinks in the bar far from both turfs, and does go out to the bars by them.
// REQ-013
TEST(StagedCrime, AGangOutingStaysRoundTheTurfs) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.crime.gangOutingPercent = 100;
        staged::Stage stage(seed, 0, settings);
        const sim::EntityId ownTurf = stage.Home(1);
        const sim::EntityId ownBar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId rivalTurf = stage.Home(1);
        const sim::EntityId rivalBar = stage.Venue(sim::RoomKind::Bar);
        stage.Skip(2);
        const sim::EntityId farBar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals", ownTurf);
        const sim::EntityId saints = stage.Gang("Saints", rivalTurf);
        stage.Relate(jackals, saints, sim::Stance::Rival);
        const sim::EntityId member = stage.Robot(
            {.home = ownTurf, .gang = jackals, .needs = {.social = 100, .fun = 100}});
        sim::World world = stage.Build();
        std::set<std::uint64_t> visited;
        for (sim::Tick minute = 0; minute != 2 * sim::kMinutesPerDay; minute += 5) {
            world.RunFor(5);
            const sim::Robot& robot = RobotIn(world, member);
            if (robot.activity == sim::RobotActivity::Visiting) {
                visited.insert(robot.location.value);
            }
        }
        EXPECT_FALSE(visited.contains(farBar.value));
        EXPECT_TRUE(visited.contains(ownBar.value) || visited.contains(rivalBar.value));
    });
}
