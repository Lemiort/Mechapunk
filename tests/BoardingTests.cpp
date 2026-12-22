#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "mechapunk/sim/Boarding.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

void ExpectPlacesInsideAndApart(std::uint32_t seats, std::uint32_t standing) {
    std::vector<sim::PlacePoint> points;
    for (std::uint32_t place = 0; place < seats + standing; ++place) {
        points.push_back(sim::PlaceOf(place, seats, standing));
    }
    for (std::uint32_t place = 0; place < points.size(); ++place) {
        const sim::PlacePoint& point = points[place];
        // Clear of the cab and the gangway (the car's last 1.9 m both ways).
        EXPECT_LE(std::abs(point.alongMm), 4600) << place;
        EXPECT_LE(std::abs(point.acrossMm), 1200) << place;
        EXPECT_EQ(point.seated, place < seats) << place;
        if (point.seated) {
            // Never within 900 mm of the middle of a door: a 0.45 m seat
            // clears the 1.3 m opening.
            EXPECT_GE(std::abs(std::abs(point.alongMm) - sim::kDoorAlongMm), 900) << place;
        }
        for (std::uint32_t other = place + 1; other < points.size(); ++other) {
            const double dx = point.alongMm - points[other].alongMm;
            const double dy = point.acrossMm - points[other].acrossMm;
            EXPECT_GE(std::hypot(dx, dy), 400.0) << place << " and " << other;
        }
    }
}

// REQ-082 REQ-157
TEST(Boarding, PlacesAreInsideTheCarAndApart) {
    ExpectPlacesInsideAndApart(16, 24);
    ExpectPlacesInsideAndApart(0, 1);
    // The most the settings allow: 30 seats (15 slots a row), 32 standing.
    ExpectPlacesInsideAndApart(30, 32);
    ExpectPlacesInsideAndApart(1, 0);
}

// REQ-083
TEST(Boarding, TheNearestDoorOnASide) {
    EXPECT_EQ(sim::DoorOf({-2000, 0, false}, -1), 0U);
    EXPECT_EQ(sim::DoorOf({2000, 0, false}, -1), 1U);
    EXPECT_EQ(sim::DoorOf({-2000, 0, false}, 1), 2U);
    EXPECT_EQ(sim::DoorOf({2000, 0, false}, 1), 3U);
}

// REQ-082
TEST(Boarding, TheFortyFirstRiderTakesTheOtherCar) {
    sim::TrainBookings bookings;
    for (std::uint32_t rider = 0; rider < 40; ++rider) {
        const auto booking = bookings.Book(0, 3, 0, 1, 4, 6, 0, 16, 24);
        ASSERT_TRUE(booking.has_value());
        EXPECT_EQ(booking->car, 0U);
        EXPECT_EQ(booking->place, rider);
    }
    const auto other = bookings.Book(0, 3, 0, 1, 4, 6, 0, 16, 24);
    ASSERT_TRUE(other.has_value());
    EXPECT_EQ(other->car, 1U);
    EXPECT_EQ(other->place, 0U);
    for (std::uint32_t rider = 1; rider < 40; ++rider) {
        EXPECT_TRUE(bookings.Book(0, 3, 0, 1, 4, 6, 0, 16, 24).has_value());
    }
    EXPECT_FALSE(bookings.Book(0, 3, 0, 1, 4, 6, 0, 16, 24).has_value());
    // Another run, another day: untouched.
    EXPECT_TRUE(bookings.Book(0, 4, 0, 1, 4, 6, 0, 16, 24).has_value());
    EXPECT_TRUE(bookings.Book(0, 3, 1, 1, 4, 6, 0, 16, 24).has_value());
}

// REQ-082
TEST(Boarding, ARideFromOneStopToTheNextSharesAPlace) {
    sim::TrainBookings bookings;
    const auto first = bookings.Book(2, 5, 0, 1, 3, 8, 0, 2, 2);
    const auto second = bookings.Book(2, 5, 0, 3, 5, 8, 0, 2, 2);
    ASSERT_TRUE(first && second);
    EXPECT_EQ(first->place, 0U);
    EXPECT_EQ(second->place, 0U);
    // One that overlaps the first takes the next place.
    const auto third = bookings.Book(2, 5, 0, 2, 4, 8, 0, 2, 2);
    ASSERT_TRUE(third);
    EXPECT_EQ(third->place, 1U);
    // Not a ride at all: backwards, or to the stop it leaves from.
    EXPECT_FALSE(bookings.Book(2, 5, 0, 4, 2, 8, 0, 2, 2));
    EXPECT_FALSE(bookings.Book(2, 5, 0, 4, 4, 8, 0, 2, 2));
}

// REQ-080
TEST(Boarding, RebuildEqualsTheCacheThatMadeTheBookings) {
    sim::City city;
    city.lines.resize(1);
    city.lines[0].stops.resize(8);
    sim::TrainBookings made;
    std::vector<sim::Robot> robots;
    for (int rider = 0; rider < 7; ++rider) {
        const auto booking = made.Book(0, 2, 5, 1, 6, 8, rider % 2, 3, 2);
        ASSERT_TRUE(booking.has_value());
        sim::Robot robot;
        robot.route.push_back(sim::RouteStep{.kind = sim::StepKind::Ride,
                                             .line = 0,
                                             .run = 2,
                                             .fromStop = 1,
                                             .toStop = 6,
                                             .car = booking->car,
                                             .place = booking->place});
        robots.push_back(robot);
    }
    sim::TrainBookings rebuilt;
    rebuilt.Rebuild(robots, city, [](const sim::RouteStep&) { return std::int64_t{5}; });
    EXPECT_EQ(rebuilt.RunsHeld(), made.RunsHeld());
    for (int rider = 0; rider < 4; ++rider) {
        const auto a = made.Book(0, 2, 5, 2, 4, 8, 0, 3, 2);
        const auto b = rebuilt.Book(0, 2, 5, 2, 4, 8, 0, 3, 2);
        ASSERT_EQ(a.has_value(), b.has_value());
        if (a) {
            EXPECT_EQ(a->car, b->car);
            EXPECT_EQ(a->place, b->place);
        }
    }
    // A released place is booked again, and runs of earlier days are forgotten.
    rebuilt.Release(robots[0].route[0], 5, 8);
    const auto again = rebuilt.Book(0, 2, 5, 1, 6, 8, robots[0].route[0].car, 3, 2);
    ASSERT_TRUE(again);
    EXPECT_EQ(again->place, robots[0].route[0].place);
    rebuilt.Forget(6);
    EXPECT_EQ(rebuilt.RunsHeld(), 0U);
}

}  // namespace
