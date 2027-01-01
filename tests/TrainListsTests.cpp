// REQ-343
// What the page of a metro train's car shows, from a generated city's metro.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <vector>

#include "Speed.hpp"
#include "TrainLists.hpp"
#include "TrainPick.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
using mechapunk::AheadCar;
using mechapunk::RiddenAt;
using mechapunk::RidersOf;
using mechapunk::RobotFrame;
using mechapunk::TrainCar;
using mechapunk::TrainDoing;
using mechapunk::TrainFactsOf;

namespace {

struct Town {
    sim::World world{sim::World::Generate({.seed = 3, .robots = 1000})};
    const sim::City& city{world.State().city};
    sim::Metro metro{city};
};

}  // namespace

// Through a whole day: the stop that is named next is the one the train stands
// at when its minute has come.
TEST(TrainLists, ATrainComesToTheStopItsPageNamed) {
    const Town town;
    const TrainCar car{};
    std::set<TrainDoing> seen;
    for (double time = 0.3; time < 1440.0; time += 0.7) {
        const auto facts = TrainFactsOf(town.city, town.metro, car, time);
        ASSERT_TRUE(facts);
        seen.insert(facts->doing);
        EXPECT_EQ(facts->station.has_value(), facts->doing == TrainDoing::AtStation) << time;
        if (!facts->next) {
            continue;
        }
        EXPECT_GE(facts->next->arrives, time);
        const auto there = TrainFactsOf(town.city, town.metro, car, facts->next->arrives + 0.1);
        ASSERT_TRUE(there);
        EXPECT_EQ(there->doing, TrainDoing::AtStation) << time;
        EXPECT_EQ(there->station, facts->next->station) << time;
    }
    EXPECT_EQ(seen.size(), 6U) << "a day shows a train doing everything";
}

TEST(TrainLists, ATrainThatIsNoMoreHasNoFacts) {
    const Town town;
    const auto trains = town.metro.Lines().at(0).trains;
    EXPECT_FALSE(TrainFactsOf(town.city, town.metro, {.train = trains}, 600.0));
    EXPECT_FALSE(TrainFactsOf(town.city, town.metro, {.line = 99}, 600.0));
}

// Robots on the same train at the same minute are parted by their cars, in
// order of place, from the doors' opening to their shutting.
TEST(TrainLists, ACarListsItsRidersByPlace) {
    const Town town;
    const sim::Timetable& table = *town.metro.SharedTimetable();
    const auto& run = table.RunsOf(0).front();
    const auto& stops = table.StopsOf(0);
    ASSERT_NE(stops.at(1).platform, sim::kNoPlatform);
    const auto riding = [&](std::uint64_t id, std::uint32_t car, std::uint32_t place) {
        RobotFrame robot;
        robot.id = sim::EntityId{id};
        robot.route = std::make_shared<const std::vector<sim::RouteStep>>(
            std::vector<sim::RouteStep>{{.kind = sim::StepKind::Ride,
                                         .starts = run.departs[0] - sim::kDwellMinutes,
                                         .ends = run.arrives[1] + sim::kDwellMinutes,
                                         .toStop = 1,
                                         .car = car,
                                         .place = place}});
        return robot;
    };
    const std::vector<RobotFrame> robots{riding(1, 0, 20), riding(2, 1, 3), riding(3, 0, 4), RobotFrame{}};
    const double during = (run.departs[0] + run.arrives[1]) * 0.5;
    const std::uint32_t ahead = AheadCar(town.city, town.metro.TrainAt(0, run.train, during));
    const TrainCar front{.train = run.train, .car = ahead};
    const TrainCar rear{.train = run.train, .car = 1 - ahead};
    const auto inFront = RidersOf(robots, town.city, town.metro, front, during);
    ASSERT_EQ(inFront.size(), 2U);
    EXPECT_EQ(inFront[0].robot, sim::EntityId{3});
    EXPECT_EQ(inFront[1].robot, sim::EntityId{1});
    ASSERT_EQ(RidersOf(robots, town.city, town.metro, rear, during).size(), 1U);
    EXPECT_TRUE(inFront[0].settled && inFront[1].settled);
    for (const double atDoors : {run.departs[0] - 0.1, run.arrives[1] + 0.1}) {
        const auto moving = RidersOf(robots, town.city, town.metro, front, atDoors);
        ASSERT_EQ(moving.size(), 2U);
        EXPECT_FALSE(moving[0].settled || moving[1].settled);
    }
    EXPECT_TRUE(RidersOf(robots, town.city, town.metro, front, run.departs[0] - sim::kDwellMinutes - 0.1).empty());
    EXPECT_TRUE(RidersOf(robots, town.city, town.metro, front, run.arrives[1] + sim::kDwellMinutes + 0.1).empty());
    EXPECT_TRUE(RidersOf(robots, town.city, town.metro, {.train = run.train + 1, .car = ahead}, during).empty());
    const auto ridden = RiddenAt(*robots[1].route, town.city, town.metro, during);
    ASSERT_TRUE(ridden);
    EXPECT_EQ(ridden->car, rear);
    EXPECT_TRUE(ridden->aboard);
    // While it waits, the car it will ride in is known already.
    const auto waiting = RiddenAt(*robots[1].route, town.city, town.metro, run.departs[0] - 1.0);
    ASSERT_TRUE(waiting);
    EXPECT_EQ(waiting->car, rear);
    EXPECT_FALSE(waiting->aboard);
    EXPECT_FALSE(RiddenAt(*robots[1].route, town.city, town.metro, run.arrives[1] + 1.0));
}

// REQ-344: through a day each intercity train is expected, comes in, stands from
// the minute its page names to the other, leaves and is gone.
TEST(TrainLists, AnIntercityTrainKeepsTheMinutesItsPageNames) {
    using mechapunk::IntercityDoing;
    const Town town;
    ASSERT_TRUE(town.city.intercity);
    const sim::IntercitySettings settings;
    const auto trains = static_cast<std::uint32_t>(sim::IntercityArrivals(settings).size());
    for (std::uint32_t train = 0; train < trains; ++train) {
        std::vector<IntercityDoing> order;
        for (double minute = 0.0; minute < 1440.0; minute += 0.1) {
            const auto facts = mechapunk::IntercityFactsOf(*town.city.intercity, settings, train, minute);
            ASSERT_TRUE(facts);
            if (order.empty() || order.back() != facts->doing) {
                order.push_back(facts->doing);
            }
            if (minute > facts->arrives + 0.05 && minute < facts->leaves - 0.05) {
                ASSERT_EQ(facts->doing, IntercityDoing::Standing) << train << " at " << minute;
            }
        }
        ASSERT_GE(order.size(), 4U);
        EXPECT_TRUE(std::ranges::is_sorted(order)) << train;
    }
    EXPECT_FALSE(mechapunk::IntercityFactsOf(*town.city.intercity, settings, trains, 500.0));
}

// REQ-344
TEST(TrainLists, NewcomersSitInTheCarOfTheirDay) {
    const TrainCar car{.line = mechapunk::kIntercityLine, .train = 1, .car = 2};
    const std::vector<mechapunk::NewcomerFrame> expected{
        {.id = sim::EntityId{1}, .day = 3, .train = 1, .car = 2, .place = 9},
        {.id = sim::EntityId{2}, .day = 3, .train = 1, .car = 2, .place = 4},
        {.id = sim::EntityId{3}, .day = 4, .train = 1, .car = 2, .place = 1},
        {.id = sim::EntityId{4}, .day = 3, .train = 0, .car = 2, .place = 1},
        {.id = sim::EntityId{5}, .day = 3, .train = 1, .car = 1, .place = 1}};
    const auto riders = mechapunk::NewcomersIn(expected, {}, car, (2.0 * 1440.0) + 600.5);
    ASSERT_EQ(riders.size(), 2U);
    EXPECT_EQ(riders[0].robot, sim::EntityId{2});
    EXPECT_EQ(riders[1].robot, sim::EntityId{1});
}

// REQ-346
TEST(TrainLists, ASpeedReadsAsItWouldOnARoadSign) {
    using mechapunk::SpeedText;
    EXPECT_EQ(SpeedText(0.0), "0 km/h");
    EXPECT_EQ(SpeedText(80.0), "4.8 km/h");
    EXPECT_EQ(SpeedText(1000.0), "60 km/h");
}
