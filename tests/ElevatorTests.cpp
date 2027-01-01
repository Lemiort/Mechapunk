// The elevators: which car comes to whom, and when.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::ElevatorRules Rules() { return sim::ElevatorRules{}; }

// One building and robots whose whole route is a ride in it.
struct House {
    sim::City city;
    std::vector<sim::Robot> robots;
    std::vector<sim::Lift> lifts;
    sim::Elevators elevators;
    sim::ElevatorRules rules;

    // Whoever calls stands at the doors.
    explicit House(std::uint32_t floors) {
        rules.lobbySeconds = 0;
        rules.hallSeconds = 0;
        sim::Building building;
        building.id = sim::EntityId{5};
        building.floors = floors;
        city.buildings.push_back(building);
    }

    std::size_t Call(double at, std::uint32_t from, std::uint32_t to) {
        sim::Robot robot;
        robot.id = sim::EntityId{100 + robots.size()};
        const std::uint32_t apart = from > to ? from - to : to - from;
        robot.route.push_back({.kind = sim::StepKind::Elevator,
                               .starts = at,
                               .ends = at + sim::LiftMinutesFor(city.buildings[0].floors, apart, rules).worst,
                               .building = sim::EntityId{5},
                               .fromFloor = from,
                               .toFloor = to});
        robots.push_back(robot);
        elevators.Expect(robots.back(), rules);
        return robots.size() - 1;
    }

    void Run(sim::Tick from, sim::Tick until) {
        for (sim::Tick tick = from; tick < until; ++tick) {
            elevators.Run(lifts, robots, city, rules, tick, [](sim::Robot&, std::size_t, double) {});
        }
    }

    [[nodiscard]] const sim::RouteStep& Ride(std::size_t rider) const { return robots[rider].route[0]; }
};

// REQ-081
TEST(Elevators, CarsFollowTheFloors) {
    EXPECT_EQ(sim::CarsOf(3, Rules()), 0U);
    EXPECT_EQ(sim::CarsOf(4, Rules()), 1U);
    EXPECT_EQ(sim::CarsOf(10, Rules()), 1U);
    EXPECT_EQ(sim::CarsOf(11, Rules()), 2U);
}

// A floor takes 3 s of moving and 6 s of stopping, 9 s (0.15 minute), so a 5
// floor building's cycle is 8 * 0.15 = 1.2 minutes.
// REQ-355
TEST(Elevators, ATripIsPlannedOnTheWorstCase) {
    EXPECT_NEAR(sim::CycleMinutes(5, Rules()), 1.2, 1e-9);
    const sim::LiftMinutes lift = sim::LiftMinutesFor(5, 4, Rules());
    EXPECT_NEAR(lift.worst, 0.5 + 1.2 + 0.6, 1e-9);
    EXPECT_NEAR(lift.usual, 0.3 + 0.6, 1e-9);
}

// It calls once it has walked to the doors, and nobody waits for it before.
// REQ-355
TEST(Elevators, ARobotCallsAtTheDoors) {
    House house(9);
    house.rules.lobbySeconds = 30;
    house.rules.hallSeconds = 6;
    const std::size_t up = house.Call(0.8, 0, 6);
    house.Run(0, 1);
    EXPECT_EQ(house.elevators.Riders(), 0U);
    house.Run(1, 4);
    EXPECT_NEAR(house.Ride(up).boards, 0.8 + 0.5 + 0.1, 1e-9);
    const std::size_t down = house.Call(4.0, 6, 0);
    house.Run(4, 6);
    EXPECT_NEAR(house.Ride(down).boards, 4.0 + 0.1 + 0.1, 1e-9);
}

// A floor takes 0.05 minute and a stop 0.1.
// REQ-355
TEST(Elevators, ACarComesWhenCalledAndStaysWhereItWasLeft) {
    House house(9);
    const std::size_t up = house.Call(0.5, 0, 6);
    house.Run(0, 5);
    // It stood on the ground floor: in, doors shut, six floors.
    EXPECT_NEAR(house.Ride(up).boards, 0.6, 1e-9);
    EXPECT_NEAR(house.Ride(up).ends, 0.9, 1e-9);
    ASSERT_EQ(house.lifts.size(), 1U);
    EXPECT_EQ(house.lifts[0].floor, 6U);
    EXPECT_EQ(house.lifts[0].state, sim::LiftState::Idle);
    const std::size_t near = house.Call(5.0, 7, 0);
    const std::size_t way = house.Call(5.0, 3, 1);
    house.Run(5, 10);
    EXPECT_NEAR(house.Ride(near).boards, 5.15, 1e-9);
    // Taken on its way down.
    EXPECT_NEAR(house.Ride(way).boards, 5.45, 1e-9);
    EXPECT_NEAR(house.Ride(way).ends, 5.55, 1e-9);
    EXPECT_NEAR(house.Ride(near).ends, 5.7, 1e-9);
    EXPECT_EQ(house.elevators.Riders(), 0U);
}

// REQ-355
TEST(Elevators, OneGoingTheOtherWayIsTakenOnTheWayBack) {
    House house(9);
    const std::size_t up = house.Call(0.0, 0, 8);
    const std::size_t down = house.Call(0.0, 4, 0);
    house.Run(0, 5);
    EXPECT_NEAR(house.Ride(up).ends, 0.5, 1e-9);
    EXPECT_NEAR(house.Ride(down).boards, 0.5 + 0.1 + 0.2 + 0.1, 1e-9);
}

// REQ-081
TEST(Elevators, TheNinthRiderWaitsForTheNextTime) {
    House house(5);
    for (int rider = 0; rider < 9; ++rider) {
        house.Call(0.0, 0, 4);
    }
    house.Run(0, 5);
    for (std::size_t rider = 0; rider < 8; ++rider) {
        EXPECT_EQ(house.Ride(rider).place, static_cast<std::uint32_t>(rider));
        EXPECT_NEAR(house.Ride(rider).boards, 0.1, 1e-9);
    }
    // Up, out, down again and in.
    EXPECT_NEAR(house.Ride(8).boards, 0.3 + 0.1 + 0.2 + 0.1, 1e-9);
    EXPECT_EQ(house.Ride(8).place, 0U);
}

// REQ-355
TEST(Elevators, TheNearerOfTwoCarsComes) {
    House house(20);
    house.Call(0.0, 0, 18);
    house.Run(0, 3);
    const std::size_t high = house.Call(3.0, 17, 2);
    const std::size_t low = house.Call(3.0, 1, 3);
    house.Run(3, 8);
    EXPECT_NEAR(house.Ride(high).boards, 3.15, 1e-9);
    EXPECT_NEAR(house.Ride(low).boards, 3.15, 1e-9);
    EXPECT_NE(house.Ride(high).car, house.Ride(low).car);
}

// Nobody is forgotten, no car holds more than it can, and every ride takes as
// long as its floors at least.
// REQ-355
TEST(Elevators, EverybodyGetsThereInACrowd) {
    for (const std::uint32_t floors : {4U, 10U, 25U}) {
        House house(floors);
        house.rules.places = 2;
        for (std::uint32_t call = 0; call < 200; ++call) {
            const std::uint32_t from = (call * 7) % floors;
            house.Call(0.13 * call, from, (from + 1 + (call % (floors - 1))) % floors);
        }
        house.Run(0, 400);
        EXPECT_EQ(house.elevators.Riders(), 0U);
        for (std::size_t rider = 0; rider < house.robots.size(); ++rider) {
            const sim::RouteStep& ride = house.Ride(rider);
            const double apart = std::abs(static_cast<double>(ride.fromFloor) - ride.toFloor);
            EXPECT_GE(ride.boards, ride.starts);
            EXPECT_GE(ride.ends, ride.boards + (apart * 0.05) - 1e-9);
            const auto aboard = std::ranges::count_if(house.robots, [&](const sim::Robot& other) {
                const sim::RouteStep& its = other.route[0];
                return its.car == ride.car && its.boards <= ride.boards && its.ends > ride.boards;
            });
            EXPECT_LE(aboard, 2);
        }
    }
}

// One that waits longer than planned has its minutes moved on, so it never
// arrives before it has ridden.
// REQ-355
TEST(Elevators, AWaitLongerThanPlannedIsToldEveryMinute) {
    House house(5);
    house.rules.places = 1;
    for (int rider = 0; rider < 12; ++rider) {
        house.Call(0.0, 0, 4);
    }
    for (sim::Tick tick = 0; tick < 20; ++tick) {
        house.Run(tick, tick + 1);
        for (const sim::Robot& robot : house.robots) {
            EXPECT_TRUE(robot.route[0].boards > 0.0 || robot.route[0].ends > static_cast<double>(tick + 1));
        }
    }
    EXPECT_EQ(house.elevators.Riders(), 0U);
}

// Settings that leave a building one car send those of the other to it.
// REQ-355
TEST(Elevators, RidersOfACarThatIsGoneCallAgain) {
    House house(20);
    house.Call(0.0, 0, 19);
    house.Call(0.0, 1, 18);
    const std::size_t late = house.Call(0.9, 2, 15);
    house.Run(0, 1);
    house.rules.floorsPerCar = 30;
    sim::Elevators::Tidy(house.lifts, house.city, house.rules);
    house.Run(1, 12);
    EXPECT_EQ(house.elevators.Riders(), 0U);
    EXPECT_EQ(house.lifts.size(), 1U);
    EXPECT_GT(house.Ride(late).boards, 0.0);
    for (const sim::Robot& robot : house.robots) {
        EXPECT_GE(robot.route[0].ends, robot.route[0].boards);
    }
}

// A building raised while its cars run: they serve the new floors. One that is
// gone, or a rider who changed its plans, leaves nothing behind.
// REQ-162, REQ-161
TEST(Elevators, CarsFollowTheBuilding) {
    House house(5);
    house.Call(0.0, 0, 4);
    house.Run(0, 1);
    house.city.buildings[0].floors = 12;
    const std::size_t top = house.Call(1.0, 0, 11);
    house.Call(1.0, 3, 0);
    house.robots.back().route.clear();
    house.Run(1, 6);
    EXPECT_GT(house.Ride(top).boards, 0.0);
    EXPECT_EQ(house.elevators.Riders(), 0U);
    EXPECT_FALSE(house.lifts.empty());
    house.city.buildings.clear();
    sim::Elevators::Tidy(house.lifts, house.city, house.rules);
    EXPECT_TRUE(house.lifts.empty());
}

}  // namespace

// At any hour the city goes on as the one just loaded from its save does, with
// cars on their way and robots waiting for them.
// REQ-080, REQ-355
TEST(Elevators, ACityLoadedFromItsSaveRunsItsCarsAsBefore) {
    // Lifts for one, so that every place counts.
    sim::SimSettings settings;
    settings.nav.elevatorPlaces = 1;
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000, .settings = settings});
    world.RunFor(sim::kMinutesPerDay);
    for (int hour = 0; hour < 24; hour += 3) {
        world.RunFor(3 * sim::kMinutesPerHour);
        auto loaded = sim::World::FromState(world.State());
        ASSERT_TRUE(loaded) << loaded.error();
        world.RunFor(60);
        loaded->RunFor(60);
        EXPECT_TRUE(sim::SerializeWorld(world.State()) == sim::SerializeWorld(loaded->State())) << "after hour " << hour;
    }
}

// Nor does a change of the settings part the two, in the middle of the traffic.
// REQ-080, REQ-355
TEST(Elevators, ChangedSettingsLeaveNobodyBehind) {
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000});
    world.RunFor((18 * 60) + 7);
    for (const std::int64_t lobby : {0, 120, 30}) {
        sim::SimSettings settings = world.Settings();
        settings.nav.elevatorLobbySeconds = lobby;
        settings.nav.floorsPerElevator = lobby == 0 ? 30 : 10;
        world.SetSettings(settings);
        auto loaded = sim::World::FromState(world.State());
        ASSERT_TRUE(loaded) << loaded.error();
        world.RunFor(7);
        loaded->RunFor(7);
        EXPECT_TRUE(sim::SerializeWorld(world.State()) == sim::SerializeWorld(loaded->State())) << "lobby " << lobby;
        // All who ride get out: nobody is put off minute after minute.
        world.RunFor(20);
        for (const sim::Robot& robot : world.State().robots) {
            for (const sim::RouteStep& step : robot.route) {
                if (step.kind == sim::StepKind::Elevator && step.starts < static_cast<double>(world.State().tick)) {
                    EXPECT_LT(step.ends - step.starts, 20.0);
                }
            }
        }
    }
}

// REQ-355
TEST(Elevators, ASaveWithAnImpossibleLiftIsRefused) {
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000});
    world.RunFor((18 * 60) + 7);
    const sim::WorldState& good = world.State();
    ASSERT_TRUE(sim::ValidateRoutes(good).has_value());
    const auto moving = std::ranges::find_if(good.lifts, [](const sim::Lift& lift) { return lift.state != sim::LiftState::Idle && !lift.legs.empty(); });
    ASSERT_NE(moving, good.lifts.end());
    const auto at = static_cast<std::size_t>(moving - good.lifts.begin());
    const auto refused = [&](const auto& spoil) {
        sim::WorldState bad = good;
        spoil(bad);
        return !sim::ValidateRoutes(bad).has_value();
    };
    EXPECT_TRUE(refused([&](sim::WorldState& bad) { bad.lifts[at].at = 1e300; }));
    EXPECT_TRUE(refused([&](sim::WorldState& bad) { bad.lifts[at].legs.back().ends = 1e9; }));
    EXPECT_TRUE(refused([&](sim::WorldState& bad) { bad.lifts[at].legs.back().to = 500; }));
    const auto spoilStep = [&](const auto& spoil) {
        return refused([&](sim::WorldState& bad) {
            for (sim::Robot& robot : bad.robots) {
                for (sim::RouteStep& step : robot.route) {
                    if (step.kind == sim::StepKind::Elevator) {
                        spoil(step);
                        return;
                    }
                }
            }
        });
    };
    EXPECT_TRUE(spoilStep([](sim::RouteStep& step) { step.place = 64; }));
    EXPECT_TRUE(spoilStep([](sim::RouteStep& step) { step.toFloor = step.fromFloor; }));
}

// Whoever takes a lift arrives no later than the robot next acts, and the steps
// after it follow.
// REQ-355
TEST(Elevators, StepsFollowTheLiftThatCame) {
    sim::World world = sim::World::Generate({.seed = 6, .robots = 2000});
    std::size_t rides = 0;
    double waited = 0.0;
    for (int minute = 0; minute < 2 * 1440; ++minute) {
        world.Step();
        const auto now = static_cast<double>(world.State().tick + 1);
        for (const sim::Robot& robot : world.State().robots) {
            for (std::size_t step = 0; step < robot.route.size(); ++step) {
                const sim::RouteStep& ride = robot.route[step];
                if (step > 0) {
                    ASSERT_EQ(ride.starts, robot.route[step - 1].ends);
                }
                if (ride.kind == sim::StepKind::Elevator && ride.starts < now) {
                    ASSERT_TRUE(ride.boards > 0.0 || ride.ends > now);
                    if (ride.boards > now - 1.0 && ride.boards <= now) {
                        ++rides;
                        waited += ride.boards - ride.starts;
                    }
                }
            }
            if (!robot.route.empty()) {
                ASSERT_EQ(sim::ArrivalTick(robot.route), robot.nextActionAt);
            }
        }
    }
    EXPECT_GT(rides, 500U);
    EXPECT_LT(waited / static_cast<double>(rides), 1.0);
    const auto valid = sim::World::FromState(world.State());
    EXPECT_TRUE(valid) << (valid ? "" : valid.error());
}
