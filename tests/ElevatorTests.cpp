#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::ElevatorRules Rules() { return sim::ElevatorRules{}; }

// REQ-081
TEST(Elevators, CarsFollowTheFloors) {
    EXPECT_EQ(sim::CarsOf(3, Rules()), 0U);
    EXPECT_EQ(sim::CarsOf(4, Rules()), 1U);
    EXPECT_EQ(sim::CarsOf(10, Rules()), 1U);
    EXPECT_EQ(sim::CarsOf(11, Rules()), 2U);
}

// A 5 floor building: a floor takes 3 s of moving and 6 s of stopping, 9 s
// (0.15 minute) a floor, so the cycle is 8 * 0.15 = 1.2 minutes.
// REQ-081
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

// REQ-081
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

// REQ-081
TEST(Elevators, TwoCarsRunHalfACycleApartAndLowBuildingsHaveNone) {
    sim::ElevatorBookings bookings;
    const auto rules = Rules();
    EXPECT_FALSE(bookings.Book(sim::EntityId{1}, 3, 0, 2, 0.0, rules));
    const double cycle = sim::CycleMinutes(12, rules);
    EXPECT_NEAR(sim::PassAt(12, 1, 0, true, 0.0, rules) -
                    sim::PassAt(12, 0, 0, true, 0.0, rules),
                cycle / 2, 1e-9);
}

// REQ-080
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
// REQ-162
// REQ-161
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

// A building raised (or lowered) after its rides were booked moves its
// passes' times, so Release misses them: they are dropped once their last
// ride has arrived, not held for ever (task U, step U2).
// REQ-160
TEST(Elevators, PassesReleaseMissedAreForgottenOnceTheirRidesAreOver) {
    sim::ElevatorBookings bookings;
    const auto rules = Rules();
    const sim::EntityId building{5};
    std::vector<sim::RouteStep> steps;
    double lastArrival = 0.0;
    for (int minute = 0; minute < 10; ++minute) {
        const auto ride = bookings.Book(building, 5, 0, 4, static_cast<double>(minute), rules);
        ASSERT_TRUE(ride.has_value());
        sim::RouteStep step{.kind = sim::StepKind::Elevator, .ends = ride->arrivesAt,
                            .building = building, .fromFloor = 0, .toFloor = 4};
        step.car = ride->car;
        step.place = ride->place;
        steps.push_back(step);
        lastArrival = std::max(lastArrival, ride->arrivesAt);
    }
    // Raised to 9 floors: the release looks for the passes at the new times.
    for (const sim::RouteStep& step : steps) {
        bookings.Release(step, 9, rules);
    }
    const std::size_t held = bookings.PassesHeld();
    EXPECT_GT(held, 0U);
    bookings.Forget(steps.front().ends - 0.01);
    EXPECT_EQ(bookings.PassesHeld(), held);  // None of them is over yet.
    bookings.Forget(lastArrival + 0.01);
    EXPECT_EQ(bookings.PassesHeld(), 0U);
}

// Book reads only passes to come, so forgetting the past changes no booking.
TEST(Elevators, ForgettingThePastChangesNoBooking) {
    const auto rules = Rules();
    const sim::EntityId building{5};
    sim::ElevatorBookings kept;
    sim::ElevatorBookings forgot;
    for (int minute = 0; minute < 30; ++minute) {
        const auto at = static_cast<double>(minute) * 0.1;
        (void)kept.Book(building, 9, 0, 8, at, rules);
        (void)forgot.Book(building, 9, 0, 8, at, rules);
    }
    forgot.Forget(3.0);
    for (int minute = 30; minute < 60; ++minute) {
        const auto at = static_cast<double>(minute) * 0.1;
        const auto a = kept.Book(building, 9, 2, 7, at, rules);
        const auto b = forgot.Book(building, 9, 2, 7, at, rules);
        ASSERT_EQ(a.has_value(), b.has_value());
        if (a) {
            EXPECT_EQ(a->car, b->car);
            EXPECT_EQ(a->place, b->place);
            EXPECT_DOUBLE_EQ(a->arrivesAt, b->arrivesAt);
        }
    }
}
}  // namespace

// A robot whom the stairs bring there sooner gives its place in the lift back:
// at any hour the city goes on as the one just loaded from its save does, which
// knows only the rides that robots are on.
// REQ-081
TEST(Elevators, NoPlaceStaysTakenByOneWhoTookTheStairs) {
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
