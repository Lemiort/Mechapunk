// Which steps of a route are walked together (StepSpan.hpp), so that a step the
// simulation gives no time is no leap.

#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <utility>
#include <vector>

#include "StepSpan.hpp"

namespace sim = mechapunk::sim;
using enum sim::StepKind;
using mechapunk::SpanOf;
using mechapunk::StepSpan;

namespace {

// Steps one after another from minute 10, each of a kind and a length.
std::vector<sim::RouteStep> Steps(std::initializer_list<std::pair<sim::StepKind, double>> steps) {
    std::vector<sim::RouteStep> route;
    double at = 10.0;
    for (const auto& [kind, minutes] : steps) {
        route.push_back({.kind = kind, .starts = at, .ends = at + minutes});
        at += minutes;
    }
    return route;
}

void ExpectSpan(const StepSpan& span, std::size_t first, std::size_t last, double start, double end) {
    EXPECT_EQ(span.first, first);
    EXPECT_EQ(span.last, last);
    EXPECT_DOUBLE_EQ(span.start, start);
    EXPECT_DOUBLE_EQ(span.end, end);
}

}  // namespace

// REQ-341
TEST(StepSpan, AWalkFromAShopToAShopTakesInBothDoors) {
    const auto route = Steps({{Indoors, 0.0}, {Street, 5.0}, {Indoors, 0.0}});
    ExpectSpan(SpanOf(route, 1, 16.0), 0, 2, 10.0, 15.0);
    // Once it is over, the robot stands at its end.
    ExpectSpan(SpanOf(route, 2, 16.0), 1, 2, 10.0, 15.0);
}

// REQ-341
TEST(StepSpan, StepsWithTimeKeepTheirOwn) {
    const auto route = Steps({{Indoors, 1.0}, {Stairs, 1.0}, {Street, 5.0}, {Elevator, 2.0}, {Indoors, 1.0}});
    for (std::size_t step = 0; step < route.size(); ++step) {
        ExpectSpan(SpanOf(route, step, 21.0), step, step, route[step].starts, route[step].ends);
    }
}

// REQ-341
TEST(StepSpan, StationStairsGoWithTheWalkAndNotWithTheRide) {
    const auto route = Steps({{Street, 3.0}, {StationStairs, 0.0}, {Wait, 1.0}, {Ride, 4.0}, {StationStairs, 0.0}, {Street, 2.0}, {Indoors, 0.0}});
    ExpectSpan(SpanOf(route, 0, 20.0), 0, 1, 10.0, 13.0);
    ExpectSpan(SpanOf(route, 2, 20.0), 2, 2, 13.0, 14.0);
    ExpectSpan(SpanOf(route, 3, 20.0), 3, 3, 14.0, 18.0);
    ExpectSpan(SpanOf(route, 5, 20.0), 4, 6, 18.0, 20.0);
}

// REQ-341
TEST(StepSpan, StepsWithoutTimeAfterTheLastRideHaveUntilTheRobotArrives) {
    const auto route = Steps({{Ride, 4.5}, {StationStairs, 0.0}, {Street, 0.0}, {Indoors, 0.0}});
    ExpectSpan(SpanOf(route, 3, 15.0), 1, 3, 14.5, 15.0);
}
