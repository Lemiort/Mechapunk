// A growing town founds gangs as its robots pass multiples of robotsPerGang
// (task K, step K18).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>

#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::SimSettings Town() {
    sim::SimSettings settings;
    settings.city.seedTown = 1;
    settings.city.freePlotsMin = 4;
    settings.population.wealthSpread = 1;
    settings.population.immigration = 1;
    settings.construction.streakNights = 2;
    settings.construction.freeBedsPercent = 10;
    settings.crime.minGangs = 0;
    settings.crime.robotsPerGang = 40;
    return settings;
}
}  // namespace

// A town of two gangs, the second's turf pulled down (as a demolition
// leaves it), with or without its members.
sim::WorldState TwoGangsOneTurfless(bool keepMembers) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town()});
    for (int day = 0; day < 200 && world.State().gangs.size() < 2; ++day) {
        world.RunFor(sim::kMinutesPerDay);
    }
    sim::WorldState state = world.State();
    if (state.gangs.size() < 2) {
        return state;
    }
    state.gangs[1].turf = sim::EntityId{};
    if (!keepMembers) {
        for (sim::Robot& robot : state.robots) {
            if (robot.gang == state.gangs[1].id) {
                robot.gang = sim::EntityId{};
            }
        }
    } else if (std::ranges::none_of(state.robots, [&](const sim::Robot& r) { return r.gang == state.gangs[1].id; })) {
        state.robots.front().gang = state.gangs[1].id;
    }
    return state;
}

TEST(GangGrowth, AGangThatLostItsTurfTakesAnother) {
    sim::WorldState state = TwoGangsOneTurfless(true);
    ASSERT_EQ(state.gangs.size(), 2U);
    const sim::EntityId kept = state.gangs[0].turf;
    state.settings.crime.robotsPerGang = 100000;  // No third gang on the day.
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(sim::kMinutesPerDay);
    const auto& gangs = world->State().gangs;
    ASSERT_EQ(gangs.size(), 2U);
    EXPECT_TRUE(gangs[1].turf.IsValid()) << "it stayed without a turf";
    EXPECT_NE(gangs[1].turf, kept);
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

TEST(GangGrowth, AnEmptyGangWithoutTurfDisbandsAndANewOneTakesItsPlace) {
    sim::WorldState state = TwoGangsOneTurfless(false);
    ASSERT_EQ(state.gangs.size(), 2U);
    const sim::EntityId gone = state.gangs[1].id;
    const std::string name = state.gangs[1].name;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(sim::kMinutesPerDay);
    const auto& gangs = world->State().gangs;
    EXPECT_TRUE(std::ranges::none_of(gangs, [&](const sim::Gang& gang) { return gang.id == gone; }));
    for (const sim::Gang& gang : gangs) {
        EXPECT_TRUE(gang.turf.IsValid()) << gang.name;
        EXPECT_TRUE(std::ranges::none_of(gang.relations, [&](const sim::GangRelation& r) { return r.gang == gone; }));
    }
    // The town still has robots enough for two: a new gang, under the name
    // the old one left free.
    ASSERT_EQ(gangs.size(), 2U);
    EXPECT_EQ(gangs[1].name, name);
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

// REQ-054
TEST(GangGrowth, NoGangAtThirtyRobotsAndOneAfterFortyAndRelationsStaySymmetric) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 30, .settings = Town()});
    EXPECT_TRUE(world.State().gangs.empty());
    world.RunFor(sim::kMinutesPerDay);
    // One night, at thirty robots (plus the night's newcomers, still under forty).
    if (world.State().robots.size() < 40) {
        EXPECT_TRUE(world.State().gangs.empty());
    }
    bool seenOne = false;
    for (int day = 0; day < 150; ++day) {
        world.RunFor(sim::kMinutesPerDay);
        const sim::WorldState& state = world.State();
        const std::size_t wanted = std::min<std::size_t>(6, state.robots.size() / 40);
        EXPECT_LE(state.gangs.size(), 6U);
        if (state.gangs.size() == 1) {
            seenOne = true;
        }
        // Never ahead of the robots: a gang for each forty of them at most.
        EXPECT_LE(state.gangs.size(), wanted + 1) << "day " << day;
        ASSERT_TRUE(sim::ValidateWorldState(state)) << "day " << day;
    }
    EXPECT_TRUE(seenOne) << "the first gang never formed";
    const sim::WorldState& state = world.State();
    ASSERT_GE(state.gangs.size(), 2U);
    for (const sim::Gang& gang : state.gangs) {
        EXPECT_TRUE(std::ranges::is_sorted(gang.relations, {}, [](const sim::GangRelation& r) {
            return r.gang.value;
        }));
        EXPECT_EQ(gang.relations.size(), state.gangs.size() - 1);
        for (const sim::GangRelation& relation : gang.relations) {
            const auto other = std::ranges::find(state.gangs, relation.gang, &sim::Gang::id);
            ASSERT_NE(other, state.gangs.end());
            const auto back = std::ranges::find(other->relations, gang.id, &sim::GangRelation::gang);
            ASSERT_NE(back, other->relations.end());
            EXPECT_EQ(back->stance, relation.stance);
        }
    }
    // Each gang holds a habitat of its own.
    for (std::size_t first = 0; first < state.gangs.size(); ++first) {
        for (std::size_t second = first + 1; second < state.gangs.size(); ++second) {
            EXPECT_NE(state.gangs[first].turf, state.gangs[second].turf);
        }
    }
}
