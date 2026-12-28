// REQ-312
// A robot plays on the square of an evening: who may, what the others get of
// it, their tips, and how it ends.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Weather.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << (world ? "" : world.error());
    return std::move(*world);
}

sim::EntityId SquareOf(const sim::WorldState& state) {
    return state.city.FindBuilding(state.city.centre->square)->rooms.front().id;
}

std::vector<sim::EntityId> VisitorsOf(const sim::WorldState& state) {
    std::vector<sim::EntityId> visitors;
    for (const sim::Robot& robot : state.robots) {
        if (robot.activity == sim::RobotActivity::Visiting && robot.location == SquareOf(state)) {
            visitors.push_back(robot.id);
        }
    }
    return visitors;
}

const sim::Robot& RobotOf(const sim::WorldState& state, sim::EntityId id) {
    return *std::ranges::find(state.robots, id, &sim::Robot::id);
}

// A dry evening with at least ten on the square, a minute before the needs
// change next, and nobody playing yet.
sim::WorldState Evening(std::uint64_t seed) {
    sim::World world = sim::World::Generate({.seed = seed, .robots = 1500});
    world.RunFor(sim::kMinutesPerDay + (17 * sim::kMinutesPerHour));
    sim::WorldState state = world.State();
    state.performance.reset();
    state.settings.square.performStartPercent = 0;
    state.weather.rain = 0;
    state.weather.changesAt = state.tick + (30 * sim::kMinutesPerDay);
    sim::World dry = Load(std::move(state));
    dry.RunFor(89);
    while (VisitorsOf(dry.State()).size() < 10 && sim::MinuteOfDay(dry.State().tick) < 21 * 60) {
        dry.RunFor(30);
    }
    EXPECT_GE(VisitorsOf(dry.State()).size(), 10U);
    return dry.State();
}

// The same with the first visitor playing, who stays for two hours.
sim::WorldState WithMusic(sim::WorldState state, std::uint32_t minutes) {
    const sim::EntityId performer = VisitorsOf(state).front();
    std::ranges::find(state.robots, performer, &sim::Robot::id)->nextActionAt = state.tick + 120;
    state.performance = sim::Performance{.performer = performer, .startedAt = state.tick, .endsAt = state.tick + minutes};
    return state;
}

}  // namespace

TEST(SquareMusic, OnePlaysAtATimeOnDryEveningsOnly) {
    sim::WorldState state = Evening(3);
    state.settings.square.performStartPercent = 100;
    sim::World world = Load(std::move(state));
    std::size_t began = 0;
    std::optional<sim::Performance> before;
    for (int minute = 0; minute < 3 * sim::kMinutesPerDay; ++minute) {
        world.Step();
        const auto& music = world.State().performance;
        if (music && (!before || before->startedAt != music->startedAt)) {
            ++began;
            EXPECT_EQ(music->startedAt, world.State().tick);
            const auto at = sim::MinuteOfDay(music->startedAt);
            EXPECT_GE(at, 1080U);
            EXPECT_LT(at, 1320U);
            EXPECT_LE(at + (music->endsAt - music->startedAt), 1320U);
            EXPECT_LE(music->endsAt - music->startedAt, 60U);
        } else if (music) {
            EXPECT_EQ(music->performer, before->performer);
        }
        if (minute % 7 == 0) {
            const auto valid = sim::ValidateWorldState(world.State());
            ASSERT_TRUE(valid) << valid.error();
        }
        before = music;
    }
    EXPECT_GE(began, 6U);
    // No rain, no music in it: the same evenings under a cloud.
    state = Evening(3);
    state.settings.square.performStartPercent = 100;
    state.weather.rain = 1;
    sim::World wet = Load(std::move(state));
    for (int minute = 0; minute < sim::kMinutesPerDay; ++minute) {
        wet.Step();
        ASSERT_FALSE(wet.State().performance);
    }
}

TEST(SquareMusic, ListenersHaveMoreFun) {
    sim::WorldState state = Evening(4);
    for (sim::Robot& robot : state.robots) {
        robot.needs.fun = 100;
    }
    const std::vector<sim::EntityId> visitors = VisitorsOf(state);
    sim::World quiet = Load(state);
    sim::World music = Load(WithMusic(state, 60));
    quiet.Step();
    music.Step();
    std::size_t listeners = 0;
    for (std::size_t index = 1; index < visitors.size(); ++index) {
        const sim::Robot& listener = RobotOf(music.State(), visitors[index]);
        EXPECT_GT(listener.needs.fun, RobotOf(quiet.State(), visitors[index]).needs.fun) << listener.name;
        ++listeners;
    }
    EXPECT_GE(listeners, 9U);
}

TEST(SquareMusic, TipsGoFromListenersToThePerformer) {
    sim::WorldState state = Evening(5);
    state.settings.square.tipPercent = 100;
    const std::vector<sim::EntityId> visitors = VisitorsOf(state);
    for (std::size_t index = 1; index < visitors.size(); ++index) {
        sim::Robot& listener = *std::ranges::find(state.robots, visitors[index], &sim::Robot::id);
        listener.nextActionAt = state.tick + 1;
        listener.spentToday = 0;
        // The last has nothing to give.
        sim::SetCredits(state, listener, index + 1 == visitors.size() ? 0 : 500);
    }
    state = WithMusic(std::move(state), 60);
    const std::int64_t had = RobotOf(state, visitors.front()).credits;
    sim::World world = Load(std::move(state));
    world.Step();
    ASSERT_TRUE(world.State().performance);
    const std::int64_t tips = world.State().performance->tips;
    const auto givers = static_cast<std::int64_t>(visitors.size()) - 2;
    EXPECT_GE(tips, givers);
    EXPECT_LE(tips, givers * 3);
    EXPECT_EQ(RobotOf(world.State(), visitors.front()).credits, had + tips);
    const auto valid = sim::ValidateEconomy(world.State());
    EXPECT_TRUE(valid) << valid.error();
    // Those who may not tip do not.
    state = WithMusic(Evening(5), 60);
    state.settings.square.tipPercent = 0;
    sim::World none = Load(std::move(state));
    for (int minute = 0; minute < 59; ++minute) {
        none.Step();
        ASSERT_TRUE(none.State().performance);
        EXPECT_EQ(none.State().performance->tips, 0);
    }
}

TEST(SquareMusic, TimeRainAndThePerformersPlansEndIt) {
    const sim::WorldState evening = Evening(6);
    sim::World timed = Load(WithMusic(evening, 20));
    timed.RunFor(19);
    EXPECT_TRUE(timed.State().performance);
    timed.Step();
    EXPECT_FALSE(timed.State().performance);

    sim::WorldState leaving = WithMusic(evening, 60);
    std::ranges::find(leaving.robots, leaving.performance->performer, &sim::Robot::id)->nextActionAt = leaving.tick + 5;
    sim::World gone = Load(std::move(leaving));
    gone.RunFor(4);
    EXPECT_TRUE(gone.State().performance);
    gone.Step();
    EXPECT_FALSE(gone.State().performance);

    // Weather that may change every minute, until it rains.
    sim::WorldState cloudy = WithMusic(evening, 100);
    bool rained = false;
    for (std::uint64_t seed = 1; seed <= 40 && !rained; ++seed) {
        cloudy.seed = seed;
        cloudy.weather.changesAt = cloudy.tick + 1;
        sim::World world = Load(cloudy);
        world.Step();
        rained = world.State().weather.rain > 0;
        EXPECT_EQ(world.State().performance.has_value(), !rained);
    }
    EXPECT_TRUE(rained);
}

// The music may last until midnight, when worn out robots are scrapped, too.
TEST(SquareMusic, APerformerScrappedAtMidnightGetsNoTips) {
    sim::WorldState state = Evening(5);
    state.settings.square.performToMinute = 1440;
    state.settings.square.tipPercent = 100;
    // A minute to midnight.
    sim::World late = Load(std::move(state));
    late.RunFor(sim::kMinutesPerDay - 1 - sim::MinuteOfDay(late.State().tick));
    state = late.State();
    const sim::EntityId square = SquareOf(state);
    std::vector<sim::Robot*> staged;
    for (sim::Robot& robot : state.robots) {
        if (staged.size() < 6 && robot.activity == sim::RobotActivity::Resting && robot.commuteAt > state.tick + 60) {
            robot.activity = sim::RobotActivity::Visiting;
            robot.location = square;
            robot.nextActionAt = state.tick + 1;
            robot.spentToday = 0;
            sim::SetCredits(state, robot, 500);
            staged.push_back(&robot);
        }
    }
    ASSERT_EQ(staged.size(), 6U);
    sim::Robot& performer = *staged.back();
    performer.nextActionAt = state.tick + 60;
    performer.wear = sim::kMaxWear;
    performer.needs.condition = 0;
    sim::Part(performer.body, sim::BodyPart::Head).condition = 0;
    sim::Part(performer.body, sim::BodyPart::Torso).condition = 0;
    const sim::EntityId id = performer.id;
    state.performance = sim::Performance{.performer = id, .startedAt = state.tick, .endsAt = state.tick + 1};
    sim::World world = Load(std::move(state));
    world.Step();
    EXPECT_EQ(world.FindRobot(id), nullptr);
    EXPECT_FALSE(world.State().performance);
    const auto valid = sim::ValidateWorldState(world.State());
    EXPECT_TRUE(valid) << valid.error();
}

TEST(SquareMusic, ASavedGameGoesOnPlaying) {
    sim::WorldState state = WithMusic(Evening(7), 60);
    state.performance->tips = 4;
    const auto saved = sim::SerializeWorld(state);
    ASSERT_TRUE(saved) << saved.error();
    auto loaded = sim::DeserializeWorld(*saved);
    ASSERT_TRUE(loaded) << loaded.error();
    EXPECT_EQ(loaded->performance, state.performance);
    // The game that ran on and the one loaded in the middle of the music.
    sim::World first = Load(std::move(state));
    first.RunFor(25);
    ASSERT_TRUE(first.State().performance);
    auto middle = sim::DeserializeWorld(*sim::SerializeWorld(first.State()));
    ASSERT_TRUE(middle) << middle.error();
    sim::World second = Load(std::move(*middle));
    first.RunFor(8 * 60);
    second.RunFor(8 * 60);
    EXPECT_TRUE(sim::SerializeWorld(first.State()) == sim::SerializeWorld(second.State()));

    // Nobody plays who is not there, and never past the end.
    sim::WorldState wrong = WithMusic(Evening(7), 60);
    wrong.performance->endsAt = wrong.tick;
    EXPECT_FALSE(sim::ValidateWorldState(wrong));
    wrong = WithMusic(Evening(7), 60);
    wrong.performance->performer = sim::EntityId{};
    EXPECT_FALSE(sim::ValidateWorldState(wrong));
}
