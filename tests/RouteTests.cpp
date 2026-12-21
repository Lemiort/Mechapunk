#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/Route.hpp"

namespace sim = mechapunk::sim;

namespace {

// A trip from a room to a station platform and on to the metro: the steps
// join up from minute 100 to minute 160, and a ride is booked in run 4,
// car 1, place 3, in by door 0 and out by door 2. The ride step ends part
// way into a minute, and the last step a rounding error above the whole
// minute it stands for.
std::vector<sim::RouteStep> HandTrip() {
    return {
        sim::RouteStep{.kind = sim::StepKind::Indoors,
                       .starts = 100.0,
                       .ends = 100.5,
                       .building = sim::EntityId{7},
                       .room = sim::EntityId{9}},
        sim::RouteStep{.kind = sim::StepKind::Stairs,
                       .starts = 100.5,
                       .ends = 103.0,
                       .building = sim::EntityId{7},
                       .fromFloor = 3,
                       .toFloor = 0},
        sim::RouteStep{.kind = sim::StepKind::Street,
                       .starts = 103.0,
                       .ends = 110.0,
                       .fromNode = sim::NodeId{12},
                       .toNode = sim::NodeId{13}},
        sim::RouteStep{.kind = sim::StepKind::StationStairs,
                       .starts = 110.0,
                       .ends = 113.0,
                       .platform = 2,
                       .end = 1,
                       .up = true},
        sim::RouteStep{.kind = sim::StepKind::Wait,
                       .starts = 113.0,
                       .ends = 120.0,
                       .platform = 2,
                       .end = 1},
        sim::RouteStep{.kind = sim::StepKind::Ride,
                       .starts = 120.0,
                       .ends = 157.5,
                       .line = 1,
                       .run = 4,
                       .fromStop = 0,
                       .toStop = 3,
                       .car = 1,
                       .place = 3,
                       .door = 0,
                       .alightDoor = 2},
        sim::RouteStep{.kind = sim::StepKind::StationStairs,
                       .starts = 157.5,
                       .ends = 160.000000000000001,
                       .platform = 5,
                       .up = false},
    };
}

// Steps that join up except between the second and the third, where a minute
// nobody was carried through: a wait is a step of its own, so this is exactly
// what `Continuous` refuses.
std::vector<sim::RouteStep> Gapped() {
    return {
        sim::RouteStep{.kind = sim::StepKind::Street,
                       .starts = 10.0,
                       .ends = 20.0,
                       .toNode = sim::NodeId{4}},
        sim::RouteStep{.kind = sim::StepKind::Street,
                       .starts = 20.0,
                       .ends = 30.0,
                       .fromNode = sim::NodeId{4},
                       .toNode = sim::NodeId{5}},
        sim::RouteStep{.kind = sim::StepKind::Street,
                       .starts = 31.0,
                       .ends = 40.0,
                       .fromNode = sim::NodeId{5}},
    };
}

}  // namespace

// REQ-080
TEST(Route, ArrivalTickRoundsTheLastEndUp) {
    const std::vector<sim::RouteStep> trip = HandTrip();
    // The route ends 157.5 plus the last step's three minutes, and the last
    // end carries a rounding error above the minute it stands for: the robot
    // arrives on that minute, not on the next one.
    EXPECT_EQ(sim::ArrivalTick(trip), 160U);

    // Cut off at the ride, the route ends part way into a minute, and the
    // robot is left to act on the minute after it.
    const std::vector<sim::RouteStep> whole = {trip[0], trip[1], trip[2],
                                               trip[3], trip[4], trip[5]};
    EXPECT_EQ(sim::ArrivalTick(whole), 158U);

    // Exactly on a tick stays on it, and an empty route arrives at zero.
    const std::vector<sim::RouteStep> one{sim::RouteStep{
        .kind = sim::StepKind::Street, .starts = 100.0, .ends = 150.0}};
    EXPECT_EQ(sim::ArrivalTick(one), 150U);
    EXPECT_EQ(sim::ArrivalTick({}), 0U);
}

// REQ-080
TEST(Route, StepAtFindsTheStepUnderWay) {
    const std::vector<sim::RouteStep> trip = HandTrip();
    const sim::RouteStep* indoors = sim::StepAt(trip, 100.0);
    const sim::RouteStep* streets = sim::StepAt(trip, 105.0);
    const sim::RouteStep* onTrain = sim::StepAt(trip, 140.0);
    ASSERT_NE(indoors, nullptr);
    ASSERT_NE(streets, nullptr);
    ASSERT_NE(onTrain, nullptr);
    EXPECT_EQ(indoors->kind, sim::StepKind::Indoors);
    EXPECT_EQ(streets->kind, sim::StepKind::Street);
    EXPECT_EQ(onTrain->kind, sim::StepKind::Ride);
    EXPECT_EQ(onTrain->run, 4U);
    EXPECT_EQ(onTrain->car, 1U);
    EXPECT_EQ(onTrain->alightDoor, 2U);

    // Before the robot sets off it stands on the step it is about to take.
    EXPECT_EQ(sim::StepAt(trip, 0.0)->kind, sim::StepKind::Indoors);
    // After it arrives it stands on the last step it took.
    EXPECT_EQ(sim::StepAt(trip, 1000.0)->kind, sim::StepKind::StationStairs);
    // A step that ended exactly at this minute is over: the robot has the
    // next one under way.
    EXPECT_EQ(sim::StepAt(trip, 110.0)->kind, sim::StepKind::StationStairs);

    // A robot with no route is in no step.
    EXPECT_EQ(sim::StepAt(std::vector<sim::RouteStep>{}, 110.0), nullptr);
}

// REQ-080
TEST(Route, ContinuousChecksTheJoins) {
    EXPECT_TRUE(sim::Continuous(HandTrip()));
    EXPECT_TRUE(sim::Continuous(std::vector<sim::RouteStep>{}));
    EXPECT_TRUE(sim::Continuous(std::vector<sim::RouteStep>{HandTrip()[0]}));

    // A minute nobody spent walking or waiting: the steps do not join up.
    EXPECT_FALSE(sim::Continuous(Gapped()));

    // A join off by a rounding error is close enough; a join off by a
    // hundred-millionth of a minute is not, and neither is a whole minute.
    std::vector<sim::RouteStep> joined = HandTrip();
    joined[2].starts = joined[1].ends + 1e-10;
    EXPECT_TRUE(sim::Continuous(joined));
    joined[2].starts = joined[1].ends + 1e-8;
    EXPECT_FALSE(sim::Continuous(joined));
}

// REQ-080
TEST(Route, StepsCompareByWhatTheyDo) {
    const std::vector<sim::RouteStep> trip = HandTrip();
    const sim::RouteStep ride = trip[5];
    EXPECT_EQ(ride, trip[5]);

    // Another run of the same line, the same run's other car, or another
    // door: not the same step.
    sim::RouteStep otherRun = ride;
    otherRun.run = 5;
    EXPECT_NE(otherRun, ride);
    sim::RouteStep otherCar = ride;
    otherCar.car = 0;
    EXPECT_NE(otherCar, ride);
    sim::RouteStep otherDoor = ride;
    otherDoor.door = 1;
    EXPECT_NE(otherDoor, ride);
    // The same car and place ridden or lifted: `kind` is part of the step,
    // so these stay different steps.
    sim::RouteStep elevator = ride;
    elevator.kind = sim::StepKind::Elevator;
    EXPECT_NE(elevator, ride);
}

// The metro part of a trip, read back from its steps (task O, step O3d retired
// the separate copy of the ride, so the view, the statistics and the inspector
// all ask this). A ride step says line, run and the two stops it boards and
// leaves at; the two minutes are the wait's start and the last ride's end.
// REQ-080
TEST(Route, RideOfReadsTheRideBackFromTheSteps) {
    const auto span = sim::RideOf(HandTrip());
    ASSERT_TRUE(span.has_value());
    EXPECT_EQ(span->line, 1U);
    EXPECT_EQ(span->run, 4U);
    EXPECT_EQ(span->fromStop, 0U);
    EXPECT_EQ(span->alightLine, 1U);
    EXPECT_EQ(span->alightRun, 4U);
    EXPECT_EQ(span->toStop, 3U);
    // Onto the boarding platform when the wait step begins, off the train when
    // the ride ends.
    EXPECT_DOUBLE_EQ(span->boardsAt, 113.0);
    EXPECT_DOUBLE_EQ(span->alightsAt, 157.5);

    // Changing line: the first ride says where the robot got on and the last
    // where it gets off, and the minutes span both trains and the change.
    const std::vector<sim::RouteStep> change{
        HandTrip()[4],
        HandTrip()[5],
        sim::RouteStep{.kind = sim::StepKind::Transfer,
                       .starts = 157.5,
                       .ends = 160.0,
                       .platform = 5,
                       .end = 0},
        sim::RouteStep{.kind = sim::StepKind::Ride,
                       .starts = 160.0,
                       .ends = 190.0,
                       .line = 3,
                       .run = 9,
                       .fromStop = 7,
                       .toStop = 8},
    };
    const auto changed = sim::RideOf(change);
    ASSERT_TRUE(changed.has_value());
    EXPECT_EQ(changed->line, 1U);
    EXPECT_EQ(changed->fromStop, 0U);
    EXPECT_EQ(changed->alightLine, 3U);
    EXPECT_EQ(changed->alightRun, 9U);
    EXPECT_EQ(changed->toStop, 8U);
    EXPECT_DOUBLE_EQ(changed->boardsAt, 113.0);
    EXPECT_DOUBLE_EQ(changed->alightsAt, 190.0);

    // A route whose wait is no wait at all boards the minute its train leaves.
    const std::vector<sim::RouteStep> noWait{HandTrip()[5]};
    EXPECT_DOUBLE_EQ(sim::RideOf(noWait)->boardsAt, 120.0);

    // Walking the whole way rides nothing.
    EXPECT_FALSE(sim::RideOf(std::vector<sim::RouteStep>{}).has_value());
    const std::vector<sim::RouteStep> onFoot{HandTrip()[2], HandTrip()[3]};
    EXPECT_FALSE(sim::RideOf(onFoot).has_value());
}
