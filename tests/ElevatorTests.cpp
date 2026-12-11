#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::ElevatorRules Rules() { return sim::ElevatorRules{}; }

TEST(Elevators, CarsFollowTheFloors) {
    EXPECT_EQ(sim::CarsOf(3, Rules()), 0U);
    EXPECT_EQ(sim::CarsOf(4, Rules()), 1U);
    EXPECT_EQ(sim::CarsOf(10, Rules()), 1U);
    EXPECT_EQ(sim::CarsOf(11, Rules()), 2U);
}

// A 5 floor building: a floor takes 3 s of moving and 6 s of stopping, 9 s
// (0.15 minute) a floor, so the cycle is 8 * 0.15 = 1.2 minutes.
TEST(Elevators, PassesFollowTheSweep) {
    const auto rules = Rules();
    EXPECT_NEAR(sim::CycleMinutes(5, rules), 1.2, 1e-9);
    // Going up from floor 2 the doors close 2 floors and one stop in.
    EXPECT_NEAR(sim::PassAt(5, 0, 2, true, 0.0, rules), 0.4, 1e-9);
    EXPECT_NEAR(sim::PassAt(5, 0, 2, true, 0.5, rules), 1.6, 1e-9);
    // Going down from floor 2: the car is back at the top at 0.6, and falls
    // two floors before it leaves floor 2.
    EXPECT_NEAR(sim::PassAt(5, 0, 2, false, 0.0, rules), 0.9 + 0.1, 1e-9);
    // A pass exactly at `after` is that pass.
    EXPECT_NEAR(sim::PassAt(5, 0, 2, true, 0.4, rules), 0.4, 1e-9);
}

TEST(Elevators, TheNinthRiderTakesTheNextPass) {
    sim::ElevatorBookings bookings;
    const auto rules = Rules();
    const sim::EntityId building{5};
    std::vector<sim::ElevatorRide> rides;
    for (int rider = 0; rider < 9; ++rider) {
        const auto ride = bookings.Book(building, 5, 0, 4, 0.0, rules);
        ASSERT_TRUE(ride.has_value());
        rides.push_back(*ride);
    }
    for (int rider = 0; rider < 8; ++rider) {
        EXPECT_EQ(rides[rider].car, 0U);
        EXPECT_EQ(rides[rider].place, static_cast<std::uint32_t>(rider));
        EXPECT_NEAR(rides[rider].boardsAt, 0.1, 1e-9);
    }
    EXPECT_NEAR(rides[8].boardsAt, 0.1 + 1.2, 1e-9);
    EXPECT_EQ(rides[8].place, 0U);
    // Riders of other floors share the pass: a place free between 2 and 3.
    const auto other = bookings.Book(building, 5, 2, 3, 0.0, rules);
    ASSERT_TRUE(other.has_value());
    EXPECT_GT(other->boardsAt, 0.3);
}

TEST(Elevators, TwoCarsRunHalfACycleApartAndLowBuildingsHaveNone) {
    sim::ElevatorBookings bookings;
    const auto rules = Rules();
    EXPECT_FALSE(bookings.Book(sim::EntityId{1}, 3, 0, 2, 0.0, rules));
    const double cycle = sim::CycleMinutes(12, rules);
    EXPECT_NEAR(sim::PassAt(12, 1, 0, true, 0.0, rules) -
                    sim::PassAt(12, 0, 0, true, 0.0, rules),
                cycle / 2, 1e-9);
}

TEST(Elevators, RebuildGivesTheSameNextBooking) {
    const auto rules = Rules();
    sim::City city;
    sim::Building building;
    building.id = sim::EntityId{5};
    building.floors = 5;
    city.buildings.push_back(building);

    sim::ElevatorBookings made;
    std::vector<sim::Robot> robots;
    for (int rider = 0; rider < 5; ++rider) {
        const auto ride = made.Book(building.id, 5, 4, 0, 1.0, rules);
        ASSERT_TRUE(ride.has_value());
        sim::Robot robot;
        robot.route.push_back(sim::RouteStep{.kind = sim::StepKind::Elevator,
                                             .starts = 1.0,
                                             .ends = ride->arrivesAt,
                                             .building = building.id,
                                             .fromFloor = 4,
                                             .toFloor = 0,
                                             .car = ride->car,
                                             .place = ride->place});
        robots.push_back(robot);
    }
    sim::ElevatorBookings rebuilt;
    rebuilt.Rebuild(robots, city, rules);
    EXPECT_EQ(rebuilt.PassesHeld(), made.PassesHeld());
    for (int rider = 0; rider < 6; ++rider) {
        const auto a = made.Book(building.id, 5, 4, 0, 1.0, rules);
        const auto b = rebuilt.Book(building.id, 5, 4, 0, 1.0, rules);
        ASSERT_TRUE(a && b);
        EXPECT_EQ(a->place, b->place);
        EXPECT_DOUBLE_EQ(a->boardsAt, b->boardsAt);
    }
    // Releasing a step frees its place.
    rebuilt.Release(robots[0].route[0], 5, rules);
    const auto again = rebuilt.Book(building.id, 5, 4, 0, 1.0, rules);
    ASSERT_TRUE(again);
    EXPECT_EQ(again->place, robots[0].route[0].place);
}


// Construction raises a building while its passes hold bookings: a pass
// booked at the old height takes riders to the new top floors, and gives
// every place back.
TEST(Elevators, APassBookedBeforeARaiseServesTheNewFloors) {
    sim::ElevatorBookings bookings;
    const auto rules = Rules();
    const sim::EntityId building{5};
    const auto stepOf = [&](const sim::ElevatorRide& ride, std::uint32_t from,
                            std::uint32_t to) {
        sim::RouteStep step{.kind = sim::StepKind::Elevator,
                            .ends = ride.arrivesAt,
                            .building = building,
                            .fromFloor = from,
                            .toFloor = to};
        step.car = ride.car;
        step.place = ride.place;
        return step;
    };
    std::vector<sim::RouteStep> low;
    std::vector<sim::RouteStep> high;
    for (int minute = 0; minute < 40; ++minute) {
        const auto at = static_cast<double>(minute);
        const auto ride = bookings.Book(building, 5, 0, 4, at, rules);
        ASSERT_TRUE(ride.has_value());
        low.push_back(stepOf(*ride, 0, 4));
    }
    for (int minute = 0; minute < 40; ++minute) {
        const auto at = static_cast<double>(minute);
        const auto ride = bookings.Book(building, 9, 0, 8, at, rules);
        ASSERT_TRUE(ride.has_value());
        high.push_back(stepOf(*ride, 0, 8));
    }
    for (const sim::RouteStep& step : high) {
        bookings.Release(step, 9, rules);
    }
    for (const sim::RouteStep& step : low) {
        bookings.Release(step, 5, rules);
    }
    EXPECT_EQ(bookings.PassesHeld(), 0U);
}
}  // namespace
