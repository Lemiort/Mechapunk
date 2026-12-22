#include <gtest/gtest.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}
}  // namespace

TEST(Social, BondLevelsRiseAndFallWithSlack) {
    using enum sim::BondLevel;
    EXPECT_EQ(sim::NextBondLevel(Acquaintance, 24), Acquaintance);
    EXPECT_EQ(sim::NextBondLevel(Acquaintance, 25), Friend);
    // A friend stays a friend below the point where it became one.
    EXPECT_EQ(sim::NextBondLevel(Friend, 15), Friend);
    EXPECT_EQ(sim::NextBondLevel(Friend, 9), Acquaintance);
    EXPECT_EQ(sim::NextBondLevel(Friend, 70), CloseFriend);
    EXPECT_EQ(sim::NextBondLevel(CloseFriend, 60), CloseFriend);
    EXPECT_EQ(sim::NextBondLevel(CloseFriend, 50), Friend);
    EXPECT_EQ(sim::NextBondLevel(Acquaintance, -25), Rival);
    EXPECT_EQ(sim::NextBondLevel(Rival, -15), Rival);
    EXPECT_EQ(sim::NextBondLevel(Rival, -5), Acquaintance);
    // One level at a time.
    EXPECT_EQ(sim::NextBondLevel(Acquaintance, 100), Friend);
    EXPECT_EQ(sim::NextBondLevel(Friend, -100), Acquaintance);

    EXPECT_EQ(sim::MemoryOfChange(Acquaintance, Friend),
              sim::MemoryKind::BecameFriends);
    EXPECT_EQ(sim::MemoryOfChange(Friend, CloseFriend),
              sim::MemoryKind::BecameCloseFriends);
    EXPECT_EQ(sim::MemoryOfChange(Friend, Acquaintance),
              sim::MemoryKind::DriftedApart);
    EXPECT_EQ(sim::MemoryOfChange(Acquaintance, Rival),
              sim::MemoryKind::BecameRivals);
    EXPECT_EQ(sim::MemoryOfChange(Rival, Acquaintance),
              sim::MemoryKind::MadePeace);
    EXPECT_FALSE(sim::MemoryOfChange(CloseFriend, Friend).has_value());
}

TEST(Social, DescribesInterestsAndMemories) {
    EXPECT_EQ(sim::InterestList(0), "nothing in particular");
    EXPECT_EQ(sim::InterestList(0b1001), "drone racing and poetry");
    EXPECT_EQ(sim::InterestList(0b111),
              "drone racing, circuit bending and old films");
    EXPECT_EQ(sim::MemoryText(sim::MemoryKind::BecameFriends, "KX-417 Vera"),
              "became friends with KX-417 Vera");
    EXPECT_EQ(sim::MemoryText(sim::MemoryKind::FellBehindOnRent, ""),
              "fell behind on rent");
}

// REQ-017
TEST(Social, ArrestMemoryLinesNameTheOfficer) {
    // B15c: both sides of an arrest on the personal cards; memories from
    // version 19 saves never filled the other robot, so they keep the old,
    // vaguer line.
    EXPECT_EQ(sim::MemoryText(sim::MemoryKind::Arrested, "RB-07 Vex"),
              "arrested by RB-07 Vex");
    EXPECT_EQ(sim::MemoryText(sim::MemoryKind::Arrested, ""),
              "arrested for robbing");
    EXPECT_EQ(sim::MemoryText(sim::MemoryKind::ArrestedSomeone, "HK-632 Pike"),
              "arrested HK-632 Pike");
    EXPECT_EQ(sim::MemoryText(sim::MemoryKind::ArrestedSomeone, ""),
              "arrested someone");
}

TEST(Social, RobotsAreBornWithTwoInterestsAndNoBonds) {
    const sim::World world = sim::World::Generate({.seed = 4, .robots = 80});
    std::set<std::uint8_t> kinds;
    for (const sim::Robot& robot : world.State().robots) {
        EXPECT_EQ(std::popcount(robot.interests), 2) << robot.name;
        EXPECT_TRUE(robot.bonds.empty());
        EXPECT_TRUE(robot.memories.empty());
        kinds.insert(robot.interests);
    }
    EXPECT_GT(kinds.size(), 10U);  // Tastes differ.
}

// Robots who share interests like each other more than robots who share
// none.
TEST(Social, SharedInterestsMakeFriends) {
    sim::World world = sim::World::Generate({.seed = 12, .robots = 200});
    world.RunFor(14 * sim::kMinutesPerDay);
    std::int64_t sharedSum = 0;
    std::int64_t sharedCount = 0;
    std::int64_t apartSum = 0;
    std::int64_t apartCount = 0;
    for (const sim::Robot& robot : world.State().robots) {
        for (const sim::Bond& bond : robot.bonds) {
            const sim::Robot* other = world.FindRobot(bond.robot);
            ASSERT_NE(other, nullptr);
            if ((robot.interests & other->interests) != 0) {
                sharedSum += bond.affinity;
                ++sharedCount;
            } else {
                apartSum += bond.affinity;
                ++apartCount;
            }
        }
    }
    ASSERT_GT(sharedCount, 0);
    ASSERT_GT(apartCount, 0);
    EXPECT_GT(sharedSum / sharedCount, 8);
    EXPECT_LT(apartSum / apartCount, 0);
}

// Both robots of a talk hear about it, and nobody is in two talks at once.
// REQ-090
TEST(Social, TalksComeInPairsOneAtATime) {
    sim::World world = sim::World::Generate({.seed = 5, .robots = 120});
    std::vector<sim::SimEvent> talks;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::Talked) {
            talks.push_back(event);
        }
    });
    world.RunFor(3 * sim::kMinutesPerDay);
    ASSERT_FALSE(talks.empty());
    ASSERT_EQ(talks.size() % 2, 0U);
    std::map<sim::Tick, std::set<std::uint64_t>> talking;
    for (std::size_t index = 0; index < talks.size(); index += 2) {
        const sim::SimEvent& first = talks[index];
        const sim::SimEvent& second = talks[index + 1];
        EXPECT_EQ(first.robot, second.otherRobot);
        EXPECT_EQ(first.otherRobot, second.robot);
        EXPECT_EQ(first.topic, second.topic);
        EXPECT_EQ(first.change, second.change);
        EXPECT_EQ(first.room, second.room);
        EXPECT_EQ(first.tick % 10, 0U);
        EXPECT_TRUE(talking[first.tick].insert(first.robot.value).second);
        EXPECT_TRUE(talking[first.tick].insert(first.otherRobot.value).second);
    }
    const std::string line = world.Describe(talks.front());
    EXPECT_TRUE(line.find(" chatted with ") != std::string::npos ||
                line.find(" argued with ") != std::string::npos)
        << line;
    EXPECT_NE(line.find(" about "), std::string::npos) << line;
}

TEST(Social, ValidationRejectsBrokenBonds) {
    sim::World world = sim::World::Generate({.seed = 2, .robots = 30});
    const auto rejects = [](sim::WorldState state, const char* expected) {
        auto result = sim::World::FromState(std::move(state));
        ASSERT_FALSE(result.has_value()) << expected;
        EXPECT_NE(result.error().find(expected), std::string::npos)
            << result.error();
    };
    const sim::EntityId self = world.State().robots[0].id;
    const sim::EntityId first = world.State().robots[1].id;
    const sim::EntityId second = world.State().robots[2].id;

    sim::WorldState selfLove = world.State();
    selfLove.robots[0].bonds = {{.robot = self}};
    rejects(selfLove, "bond");

    sim::WorldState stranger = world.State();
    stranger.robots[0].bonds = {{.robot = sim::EntityId{999999}}};
    rejects(stranger, "bond");

    sim::WorldState unsorted = world.State();
    unsorted.robots[0].bonds = {{.robot = second}, {.robot = first}};
    rejects(unsorted, "bond");

    sim::WorldState obsessed = world.State();
    obsessed.robots[0].bonds = {{.robot = first, .affinity = 101}};
    rejects(obsessed, "bond");

    sim::WorldState ghost = world.State();
    ghost.robots[0].memories = {{.kind = sim::MemoryKind::BecameFriends,
                                 .robot = sim::EntityId{999999}}};
    rejects(ghost, "memory");

    sim::WorldState fine = world.State();
    fine.robots[0].bonds = {{.robot = first, .affinity = 30,
                             .level = sim::BondLevel::Friend}};
    fine.robots[0].memories = {{.kind = sim::MemoryKind::BecameFriends,
                                .robot = first}};
    EXPECT_TRUE(sim::World::FromState(std::move(fine)).has_value());
}
