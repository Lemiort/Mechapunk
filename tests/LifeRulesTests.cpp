// Rules of a robot's life that no other test held: how needs add up, wear in a
// fight, what a newcomer brings, a commuter that learns a crowded line, the
// doors in a walk's minutes, and an owner nobody can fire.

#include <gtest/gtest.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "Staged.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr sim::Tick kMorning = 10 * sim::kMinutesPerHour;
constexpr sim::Tick kAfternoon = 14 * sim::kMinutesPerHour;

const sim::Robot& RobotIn(const sim::World& world, sim::EntityId id) {
    return *std::ranges::find(world.State().robots, id, &sim::Robot::id);
}

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

// How many of a kind lie in a room, and whether every one is plain.
std::int64_t PlainIn(const sim::WorldState& state, sim::EntityId room, sim::ItemKind kind,
                     std::uint64_t fromItem = 0) {
    std::int64_t count = 0;
    for (const sim::Item& item : state.items) {
        if (item.id.value >= fromItem && item.kind == kind &&
            item.place == sim::ItemPlace::Room && item.where == room) {
            EXPECT_EQ(item.quality, sim::Quality::Plain);
            count += item.count;
        }
    }
    return count;
}

// A city of 200 in which one robot wears out at the first midnight, and the
// newcomer that takes its place.
struct Replaced {
    sim::World world;
    sim::EntityId newcomer;
    std::uint64_t firstNewItem{};
};
Replaced ReplaceOne(const sim::SimSettings& settings) {
    // Worn out only minutes before midnight: a clinic would mend it by day.
    sim::World before = sim::World::Generate({.seed = 4, .robots = 200, .settings = settings});
    before.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(before.State().tick) - 5);
    sim::WorldState state = before.State();
    sim::Robot& worn = state.robots.front();
    worn.wear = sim::kMaxWear - 1;
    worn.needs.condition = 1;
    for (const sim::BodyPart part : {sim::BodyPart::Head, sim::BodyPart::Torso}) {
        sim::Part(worn.body, part).condition = 1;
    }
    const std::uint64_t firstNewItem = state.itemIds.next;
    Replaced replaced{.world = Load(std::move(state)), .firstNewItem = firstNewItem};
    const staged::Recorder log(replaced.world);
    replaced.world.RunFor(sim::kMinutesPerDay);
    for (const sim::SimEvent& event : log.Events()) {
        if (event.kind == sim::EventKind::Arrived) {
            replaced.newcomer = event.robot;
        }
    }
    EXPECT_TRUE(replaced.newcomer.IsValid()) << "nobody took the worn-out robot's place";
    return replaced;
}

}  // namespace

// A worker's needs move once in thirty minutes, by three times what ten minutes
// of work cost: -12 charge, -2 condition, -4 company and -4 fun.
// REQ-089
TEST(LifeRules, NeedsMoveEveryThirtyMinutesByThreeTimesTheTenMinuteEffect) {
    staged::ForEachSeed(5, [](std::uint64_t seed) {
        staged::Stage stage(seed, kMorning + 1);
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId office = stage.Workspace();
        const sim::EntityId worker =
            stage.Robot({.home = home, .job = office, .at = office,
                         .activity = sim::RobotActivity::Working,
                         .holdUntil = kMorning + (3 * sim::kMinutesPerHour)});
        sim::World world = stage.Build();
        const sim::Needs before = RobotIn(world, worker).needs;
        world.RunFor(28);  // 10:29.
        EXPECT_EQ(RobotIn(world, worker).needs.charge, before.charge);
        EXPECT_EQ(RobotIn(world, worker).needs.fun, before.fun);
        world.RunFor(1);  // 10:30.
        const sim::Needs after = RobotIn(world, worker).needs;
        EXPECT_EQ(after.charge, before.charge - (3 * 12));
        EXPECT_EQ(after.condition, before.condition - (3 * 2));
        EXPECT_EQ(after.social, before.social - (3 * 4));
        EXPECT_EQ(after.fun, before.fun - (3 * 4));
    });
}

// A fight between robots one point short of the most wear leaves both at the
// most, however hard it was.
// REQ-091
TEST(LifeRules, AFightCannotWearARobotPastTheMost) {
    staged::ForEachSeed(5, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.social.venueTalkPercent = 100;
        settings.crime.fightPercent = 100;
        settings.crime.fightWear = 500;
        staged::Stage stage(seed, kAfternoon, settings);
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Rival);
        std::vector<sim::EntityId> fighters;
        for (const sim::EntityId gang : {jackals, saints}) {
            fighters.push_back(stage.Robot({.home = home, .at = bar,
                                            .activity = sim::RobotActivity::Visiting, .gang = gang,
                                            .holdUntil = kAfternoon + sim::kMinutesPerHour}));
            sim::Robot& robot = stage.RobotOf(fighters.back());
            robot.wear = sim::kMaxWear - 1;
            robot.needs.condition = 1;
            // The basic head and torso are never better than the wear allows.
            for (const sim::BodyPart part : {sim::BodyPart::Head, sim::BodyPart::Torso}) {
                sim::Part(robot.body, part).condition = 1;
            }
        }
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        world.RunFor(10);
        EXPECT_GE(log.Count(sim::EventKind::Fought), 1U);
        for (const sim::EntityId fighter : fighters) {
            EXPECT_EQ(RobotIn(world, fighter).wear, sim::kMaxWear);
        }
    });
}

// The wear of a fight caps the condition at once, not at the next half hour.
// REQ-091
TEST(LifeRules, AFightCapsTheConditionAtOnce) {
    staged::ForEachSeed(5, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.social.venueTalkPercent = 100;
        settings.crime.fightPercent = 100;
        settings.crime.fightWear = 500;
        settings.crime.fightConditionLoss = 0;
        staged::Stage stage(seed, kAfternoon, settings);
        const sim::EntityId home = stage.Home(2);
        const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
        const sim::EntityId jackals = stage.Gang("Jackals");
        const sim::EntityId saints = stage.Gang("Saints");
        stage.Relate(jackals, saints, sim::Stance::Rival);
        std::vector<sim::EntityId> fighters;
        for (const sim::EntityId gang : {jackals, saints}) {
            fighters.push_back(stage.Robot({.home = home, .at = bar,
                                            .activity = sim::RobotActivity::Visiting, .gang = gang,
                                            .holdUntil = kAfternoon + sim::kMinutesPerHour}));
            stage.RobotOf(fighters.back()).needs.condition = 900;
        }
        sim::World world = stage.Build();
        const staged::Recorder log(world);
        for (int minute = 0; minute < 20 && log.Count(sim::EventKind::Fought) == 0; ++minute) {
            world.RunFor(1);
        }
        ASSERT_GE(log.Count(sim::EventKind::Fought), 1U);
        for (const sim::EntityId fighter : fighters) {
            const sim::Robot& robot = RobotIn(world, fighter);
            EXPECT_GE(robot.wear, 500);
            EXPECT_LE(robot.needs.condition, sim::kMaxWear - robot.wear);
        }
    });
}

// Asked for more interests than there are, a newcomer gets every one and the
// night ends.
// REQ-101
TEST(LifeRules, ANewcomerCannotHaveMoreInterestsThanThereAre) {
    sim::SimSettings settings;
    settings.population.newcomerInterests = 1000;
    const Replaced replaced = ReplaceOne(settings);
    ASSERT_TRUE(replaced.newcomer.IsValid());
    EXPECT_EQ(std::popcount(RobotIn(replaced.world, replaced.newcomer).interests),
              static_cast<int>(sim::kInterestCount));
}

// A new city starts stocked, and a newcomer's home gets plain plates and cups
// for every sleeper.
// REQ-107
TEST(LifeRules, ANewCityIsStockedAndANewcomerGetsItsPlatesAndCups) {
    const Replaced replaced = ReplaceOne({});
    ASSERT_TRUE(replaced.newcomer.IsValid());
    const sim::WorldState& state = replaced.world.State();
    const sim::EntityId home = RobotIn(replaced.world, replaced.newcomer).apartment;
    const auto apartment = replaced.world.Rooms().Find(home);
    ASSERT_TRUE(apartment.has_value());
    const auto sleepers = static_cast<std::int64_t>(sim::Sleeps(apartment->room->apartmentClass));
    EXPECT_EQ(PlainIn(state, home, sim::ItemKind::Plate, replaced.firstNewItem),
              state.settings.items.homePlates * sleepers);
    EXPECT_EQ(PlainIn(state, home, sim::ItemKind::Cup, replaced.firstNewItem),
              state.settings.items.homeCups * sleepers);

    const sim::World fresh = sim::World::Generate({.seed = 4, .robots = 200});
    std::set<std::uint64_t> stocked;
    for (const sim::Item& item : fresh.State().items) {
        if (item.place == sim::ItemPlace::Room && item.kind == sim::ItemKind::Plate) {
            stocked.insert(item.where.value);
        }
    }
    for (const sim::Robot& robot : fresh.State().robots) {
        EXPECT_TRUE(stocked.contains(robot.apartment.value)) << robot.name;
    }
}

// A robot late because its trip outran the estimate leaves a minute earlier
// from then on, up to the most; one late only because it left late learns
// nothing.
// REQ-085
TEST(LifeRules, ALateCommuterLearnsOnlyFromATripLongerThanTheEstimate) {
    enum class Case { SlowTrip, LeftLate, AtTheMost };
    const auto learned = [](Case which) {
        sim::World start = sim::World::Generate({.seed = 3, .robots = 400});
        start.RunFor(7 * sim::kMinutesPerHour);
        const auto commuting = [](const sim::Robot& robot) {
            return robot.activity == sim::RobotActivity::Walking &&
                   robot.workspace.IsValid() && robot.destination == robot.workspace &&
                   !robot.patrol.IsValid();
        };
        while (std::ranges::none_of(start.State().robots, commuting) &&
               start.CurrentTick() < sim::kMinutesPerDay) {
            start.RunFor(1);
        }
        sim::WorldState state = start.State();
        const auto robot = std::ranges::find_if(state.robots, commuting);
        EXPECT_NE(robot, state.robots.end()) << "nobody walks to work";
        const auto most = static_cast<std::uint32_t>(state.settings.population.maxPunctuality);
        robot->punctualityMinutes = which == Case::AtTheMost ? most : 3;
        robot->shiftStartsAt = robot->nextActionAt - 5;  // Five minutes late.
        if (which != Case::LeftLate) {
            robot->departedAt -= 120;  // Two hours longer on the way.
            robot->route.front().starts -= 120;
        }
        const std::uint32_t before = robot->punctualityMinutes;
        const sim::EntityId id = robot->id;
        const sim::Tick arrival = robot->nextActionAt;
        sim::World world = Load(std::move(state));
        world.RunFor(arrival - world.CurrentTick());
        EXPECT_EQ(RobotIn(world, id).activity, sim::RobotActivity::Working);
        return RobotIn(world, id).punctualityMinutes - before;
    };
    EXPECT_EQ(learned(Case::SlowTrip), 1U);
    EXPECT_EQ(learned(Case::LeftLate), 0U);
    EXPECT_EQ(learned(Case::AtTheMost), 0U);
}

// Two ground-floor rooms on one street: the walk is the street at 75 m a
// minute plus the seconds from each room to its door, rounded up once.
// REQ-180
TEST(LifeRules, AWalkCountsTheDoorsAndRoundsUpOnce) {
    // 200 m apart: 2 min 40 s of street, and 20 s at each end.
    const auto minutes = [](std::int64_t indoorSeconds) {
        sim::SimSettings settings;
        settings.nav.indoorSeconds = indoorSeconds;
        staged::Stage stage(1, kMorning, settings);
        const sim::EntityId home = stage.Home(2);
        stage.Skip(0);
        const sim::EntityId office = stage.Workspace();
        sim::World world = stage.Build();
        return world.PlanTrip(home, office).minutes;
    };
    EXPECT_EQ(minutes(0), 3U);
    EXPECT_EQ(minutes(10), 3U) << "2:40 + 0:10 + 0:10 is three minutes to the second";
    EXPECT_EQ(minutes(20), 4U) << "2:40 + 0:20 + 0:20 is 3:20, not three parts rounded to five";
}

// The worst worker loses its job at the end of the shift; the same robot
// running a venue of its own firm keeps it.
// REQ-249
TEST(LifeRules, AnOwnerIsNeverFiredFromItsVenue) {
    const auto keepsItsJob = [](bool owner) {
        sim::SimSettings settings;
        settings.careers.bestShift = 0;
        sim::World start =
            sim::World::Generate({.seed = 2, .robots = 400, .settings = settings});
        start.RunFor(kAfternoon);
        sim::WorldState state = start.State();
        std::set<std::uint64_t> venues;
        for (const sim::Building& building : state.city.buildings) {
            for (const sim::Room& room : building.rooms) {
                const auto firm = std::ranges::find(state.economy.organizations, room.owner,
                                                    &sim::Organization::id);
                if (sim::IsVenue(room.kind) && firm != state.economy.organizations.end() &&
                    !firm->owners.empty()) {
                    venues.insert(room.id.value);
                }
            }
        }
        const auto worker = std::ranges::find_if(state.robots, [&](const sim::Robot& robot) {
            return robot.activity == sim::RobotActivity::Working &&
                   venues.contains(robot.workspace.value);
        });
        EXPECT_NE(worker, state.robots.end()) << "nobody works in a firm's venue";
        const sim::EntityId id = worker->id;
        const sim::EntityId job = worker->workspace;
        worker->performance = static_cast<std::int32_t>(settings.careers.firingPerformance);
        for (const sim::Building& building : state.city.buildings) {
            for (const sim::Room& room : building.rooms) {
                if (room.id != job) {
                    continue;
                }
                sim::Organization& firm = *std::ranges::find(
                    state.economy.organizations, room.owner, &sim::Organization::id);
                // The whole firm to the worker, or to somebody else.
                std::uint32_t shares = 0;
                for (const sim::Share& share : firm.owners) {
                    shares += static_cast<std::uint32_t>(share.shares);
                }
                const sim::EntityId other =
                    state.robots.front().id == id ? state.robots.back().id : state.robots.front().id;
                firm.owners = {{.owner = owner ? id : other, .shares = shares}};
            }
        }
        const sim::Tick end = worker->nextActionAt;
        sim::World world = Load(std::move(state));
        world.RunFor(end - world.CurrentTick());
        return RobotIn(world, id).workspace == job;
    };
    EXPECT_FALSE(keepsItsJob(false));
    EXPECT_TRUE(keepsItsJob(true));
}
