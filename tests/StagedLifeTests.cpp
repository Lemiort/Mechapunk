// Daily life on staged scenes (task Z, step Z6): friendships and rivalries,
// a close friend's pull, clocking in on time, resting before a shift, and the
// venues that keep each need up. Every test runs on seeds 1 to 10.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>

#include "Staged.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr sim::Tick kEvening = 18 * sim::kMinutesPerHour;

const sim::Robot& RobotIn(const sim::World& world, sim::EntityId id) {
    return *std::ranges::find(world.State().robots, id, &sim::Robot::id);
}

const sim::Bond* BondTo(const sim::Robot& robot, sim::EntityId other) {
    const auto bond = std::ranges::find(robot.bonds, other, &sim::Bond::robot);
    return bond == robot.bonds.end() ? nullptr : &*bond;
}

// Two robots with \`interests\` drinking together all evening; returns their
// bonds to each other after \`minutes\`.
std::pair<sim::Bond, sim::Bond> DrinkTogether(std::uint64_t seed, sim::SimSettings settings,
                                              std::uint8_t interests, sim::Tick minutes) {
    settings.social.venueTalkPercent = 100;
    staged::Stage stage(seed, kEvening, settings);
    const sim::EntityId home = stage.Home(2);
    const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
    const auto drinker = [&] {
        return stage.Robot({.home = home, .at = bar, .activity = sim::RobotActivity::Visiting,
                            .holdUntil = kEvening + (6 * sim::kMinutesPerHour),
                            .interests = interests});
    };
    const sim::EntityId first = drinker();
    const sim::EntityId second = drinker();
    sim::World world = stage.Build();
    world.RunFor(minutes);
    for (const sim::Robot& robot : world.State().robots) {
        EXPECT_TRUE(std::ranges::is_sorted(robot.bonds, std::less{}, &sim::Bond::robot));
        for (const sim::Bond& bond : robot.bonds) {
            EXPECT_NE(bond.robot, robot.id);
            EXPECT_LE(std::abs(bond.affinity), sim::Bond::kMaxAffinity);
        }
    }
    const sim::Bond* there = BondTo(RobotIn(world, first), second);
    const sim::Bond* back = BondTo(RobotIn(world, second), first);
    EXPECT_NE(there, nullptr);
    EXPECT_NE(back, nullptr);
    return {there != nullptr ? *there : sim::Bond{}, back != nullptr ? *back : sim::Bond{}};
}

bool Friendly(const sim::Bond& bond) {
    return bond.level == sim::BondLevel::Friend || bond.level == sim::BondLevel::CloseFriend;
}

}  // namespace

// Robots who share every interest gain at least 13 affinity a talk (the
// shared base, -3, plus 2 for each of the 8 interests), so an evening of
// talks makes them friends whatever the talks' spread draws.
TEST(StagedLife, RobotsWhoShareInterestsBecomeFriends) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const auto [there, back] = DrinkTogether(seed, {}, 0xFF, 2 * sim::kMinutesPerHour);
        EXPECT_TRUE(Friendly(there)) << there.affinity;
        EXPECT_TRUE(Friendly(back)) << back.affinity;
    });
}

// Strangers with nothing in common lose 5 affinity a talk when the talks'
// spread is switched off, so an evening of talks makes them rivals.
TEST(StagedLife, StrangersWhoAlwaysArgueBecomeRivals) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        sim::SimSettings settings;
        settings.social.talkSpread = 0;
        const auto [there, back] = DrinkTogether(seed, settings, 0, 2 * sim::kMinutesPerHour);
        EXPECT_EQ(there.level, sim::BondLevel::Rival) << there.affinity;
        EXPECT_EQ(back.level, sim::BondLevel::Rival) << back.affinity;
    });
}

// A robot going out picks the bar where its close friend is drinking over a
// nearer bar with a stranger in it: the friend's pull (500) outweighs the
// longer walk and any whim (at most 80).
TEST(StagedLife, ACloseFriendDrawsARobotToItsBar) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const sim::Tick start = (19 * sim::kMinutesPerHour) - 1;
        staged::Stage stage(seed, start);
        const sim::EntityId home = stage.Home(3);
        const sim::EntityId nearBar = stage.Venue(sim::RoomKind::Bar);
        stage.Skip(1);
        const sim::EntityId friendsBar = stage.Venue(sim::RoomKind::Bar);
        const sim::Tick evening = start + (4 * sim::kMinutesPerHour);
        stage.Robot({.home = home, .at = nearBar, .activity = sim::RobotActivity::Visiting,
                     .holdUntil = evening});
        const sim::EntityId closeFriend =
            stage.Robot({.home = home, .at = friendsBar,
                         .activity = sim::RobotActivity::Visiting, .holdUntil = evening});
        const sim::EntityId robot = stage.Robot(
            {.home = home, .holdUntil = start + 1, .needs = {.social = 200, .fun = 200}});
        const sim::Bond close{.robot = closeFriend, .affinity = 90,
                              .level = sim::BondLevel::CloseFriend, .talks = 30};
        stage.RobotOf(robot).bonds = {close};
        stage.RobotOf(closeFriend).bonds = {{.robot = robot, .affinity = 90,
                                             .level = sim::BondLevel::CloseFriend,
                                             .talks = 30}};
        sim::World world = stage.Build();
        world.RunFor(2);
        const sim::Robot& after = RobotIn(world, robot);
        EXPECT_EQ(after.activity, sim::RobotActivity::Walking);
        EXPECT_EQ(after.destination, friendsBar) << "the near bar is " << nearBar.value;
    });
}

namespace {

// A week of a small town: workers living at three distances from their
// office, with a bar and a diner to spend the evenings in.
struct Week {
    std::map<std::uint64_t, std::uint32_t> shifts;
    std::uint32_t late{};
    std::uint32_t wrongLengths{};
    std::uint32_t restsChecked{};
    std::uint32_t restsShort{};
    std::size_t workers{};
};

Week RunAWeek(std::uint64_t seed) {
    staged::Stage stage(seed);
    const sim::EntityId office = stage.Workspace(6);
    stage.Venue(sim::RoomKind::Bar);
    stage.Venue(sim::RoomKind::Diner);
    Week week;
    for (std::uint32_t distance = 0; distance != 3; ++distance) {
        stage.Skip(distance);
        const sim::EntityId home = stage.Home(2);
        for (int robot = 0; robot != 2; ++robot) {
            stage.Robot({.home = home, .job = office});
            ++week.workers;
        }
    }
    sim::World world = stage.Build();
    std::map<std::uint64_t, sim::Tick> cameHome;
    world.SetEventSink([&](const sim::SimEvent& event) {
        const sim::Robot* robot = world.FindRobot(event.robot);
        if (robot == nullptr) {
            return;
        }
        if (event.kind == sim::EventKind::ClockedIn) {
            week.late += event.minutes > 0 ? 1 : 0;
        } else if (event.kind == sim::EventKind::ShiftEnded) {
            ++week.shifts[event.robot.value];
            week.wrongLengths += event.tick != robot->shiftStartsAt + (8 * sim::kMinutesPerHour) ? 1 : 0;
        } else if (event.kind == sim::EventKind::ArrivedHome) {
            cameHome[event.robot.value] = event.tick;
        } else if (event.kind == sim::EventKind::Departed && event.otherRoom == robot->workspace &&
                   cameHome.contains(event.robot.value)) {
            ++week.restsChecked;
            week.restsShort +=
                event.tick - cameHome[event.robot.value] < sim::World::kRestMinutes ? 1 : 0;
        }
    });
    world.RunFor(7 * sim::kMinutesPerDay);
    return week;
}

}  // namespace

// Every worker clocks in on time every day of the week, works its whole
// shift, and gets home to rest the six hours before the next one - near the
// office or two blocks away, with evenings out in between.
TEST(StagedLife, WorkersClockInOnTimeAndRestBeforeEveryShift) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        const Week week = RunAWeek(seed);
        EXPECT_EQ(week.late, 0U);
        EXPECT_EQ(week.wrongLengths, 0U);
        ASSERT_EQ(week.shifts.size(), week.workers);
        for (const auto& [robot, count] : week.shifts) {
            EXPECT_GE(count, 6U) << "robot " << robot;
        }
        EXPECT_GE(week.restsChecked, 5 * week.workers);
        EXPECT_EQ(week.restsShort, 0U);
    });
}

// A robot low on one need gets it back. Charge fills at home while it
// rests; the others need their venue, and a visit there ends with more of the
// need than it began with: an outpatient ward for condition, a bar for company, an
// arcade for fun. While the venue is open the need never runs out. Each case
// runs from its venue's opening to its closing (the charging bay and the
// ward never close); a robot whose only company is a bar is alone the rest of the day.
TEST(StagedLife, ARobotLowOnANeedGetsItBack) {
    struct Case {
        sim::RoomKind venue;
        std::int32_t sim::Needs::*need;
        bool mustVisit;
        sim::Tick opens;  // Hours.
        sim::Tick open;   // Hours.
    };
    const Case cases[] = {{sim::RoomKind::ChargingBay, &sim::Needs::charge, false, 7, 24},
                          {sim::RoomKind::RepairWard, &sim::Needs::condition, true, 7, 24},
                          {sim::RoomKind::Bar, &sim::Needs::social, true, 17, 10},
                          {sim::RoomKind::Arcade, &sim::Needs::fun, true, 10, 18}};
    staged::ForEachSeed(10, [&](std::uint64_t seed) {
        for (const Case& each : cases) {
            SCOPED_TRACE(static_cast<int>(each.venue));
            staged::Stage stage(seed, each.opens * sim::kMinutesPerHour);
            const sim::EntityId home = stage.Home(1);
            const sim::EntityId venue = stage.Venue(each.venue);
            sim::Needs needs;
            needs.*each.need = 100;
            const sim::EntityId robot = stage.Robot({.home = home, .needs = needs});
            sim::World world = stage.Build();
            std::int32_t worst = sim::Needs::kMax;
            std::int32_t arrived = -1;
            std::uint32_t visits = 0;
            std::uint32_t gains = 0;
            for (sim::Tick minute = 0; minute != each.open * sim::kMinutesPerHour; ++minute) {
                world.RunFor(1);
                const sim::Robot& now = RobotIn(world, robot);
                const std::int32_t level = now.needs.*each.need;
                worst = std::min(worst, level);
                const bool there = now.activity == sim::RobotActivity::Visiting && now.location == venue;
                if (there && arrived < 0) {
                    arrived = level;
                } else if (!there && arrived >= 0) {
                    ++visits;
                    gains += level > arrived ? 1 : 0;
                    arrived = -1;
                }
            }
            if (each.mustVisit) {
                EXPECT_GE(visits, 1U);
                EXPECT_EQ(gains, visits) << "a visit left the need lower";
            } else {
                EXPECT_GT(RobotIn(world, robot).needs.*each.need, 100);
            }
            EXPECT_GT(worst, 0) << "the need ran out while the venue was open";
        }
    });
}

// One trip time for a body (task L, step L7): healthy legs get the plain
// minutes; legs at the broken mark cannot walk more than ten minutes but walk
// a short trip; a robot with no legs crawls five times as long. A walk of
// three blocks and one next door.
TEST(StagedLife, TravelMinutesFollowTheLegs) {
    staged::ForEachSeed(10, [](std::uint64_t seed) {
        staged::Stage stage(seed);
        const sim::EntityId office = stage.Workspace(2);
        const sim::EntityId near = stage.Home(1);
        stage.Skip(3);
        const sim::EntityId far = stage.Home(1);
        const sim::EntityId robot = stage.Robot({.home = far, .job = office});
        sim::World world = stage.Build();
        const sim::BodySettings& settings = world.State().settings.body;
        sim::Robot body = *world.FindRobot(robot);
        const std::uint32_t walk = world.PlanTrip(far, office).minutes;
        const std::uint32_t step = world.PlanTrip(near, office).minutes;
        ASSERT_GT(walk, 10U);
        ASSERT_LE(step, 10U);
        EXPECT_EQ(world.TravelMinutesFor(body, far, office), walk);

        sim::Part(body.body, sim::BodyPart::Legs).condition =
            static_cast<std::int32_t>(settings.brokenLegsCondition);
        EXPECT_EQ(world.TravelMinutesFor(body, far, office), sim::kCannotTravel);
        EXPECT_NE(world.TravelMinutesFor(body, near, office), sim::kCannotTravel);

        sim::Part(body.body, sim::BodyPart::Legs).lost = true;
        sim::Part(body.body, sim::BodyPart::Legs).condition = 0;
        EXPECT_EQ(world.TravelMinutesFor(body, far, office), walk * 5);
    });
}

// The legs stretch the walking part of a trip by metro, never the ride:
// broken legs walk three times as long, no legs five times.
TEST(StagedLife, LegsStretchTheWalkNotTheRide) {
    const sim::BodySettings settings;
    const sim::Trip trip{.minutes = 30, .metro = true, .minutesToStation = 8,
                         .minutesUnderground = 12};
    sim::Body broken;
    sim::Part(broken, sim::BodyPart::Legs).condition =
        static_cast<std::int32_t>(settings.brokenLegsCondition);
    EXPECT_EQ(sim::ScaledForLegs(trip, sim::WalkFactorPercent(broken, settings)).minutes,
              (3 * 18) + 12);
    sim::Body crawling;
    sim::Part(crawling, sim::BodyPart::Legs).lost = true;
    sim::Part(crawling, sim::BodyPart::Legs).condition = 0;
    EXPECT_EQ(sim::ScaledForLegs(trip, sim::WalkFactorPercent(crawling, settings)).minutes,
              (5 * 18) + 12);
}
