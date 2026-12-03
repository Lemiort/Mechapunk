// A robot setting off: the trip it takes (walk or metro), the fare it pays,
// the ride it books, and the counters and event that record it leaving its
// room. Moved out of Behaviour.cpp to make room (task O, step O0); `Arrive`,
// which ends the trip, stays with `Act` there.
#include <algorithm>
#include <cstdint>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

void World::StartWalk(Robot& robot, EntityId destination) {
    Trip trip = PlanTrip(robot.location, destination);
    // A robot walks rather than miss tonight's rent for a fare.
    if (trip.metro && robot.credits - static_cast<std::int64_t>(kMetroFare) <
                          RentOf(robot) + robot.rentOwed) {
        trip = PlanTrip(robot.location, destination, false);
    }
    // The legs set the pace of the walking minutes (step L8).
    trip = ScaledForLegs(trip, WalkFactorPercent(robot.body, state_.settings.body));
    robot.activity = RobotActivity::Walking;
    robot.destination = destination;
    robot.departedAt = state_.tick;
    robot.nextActionAt = state_.tick + trip.minutes;
    std::int64_t fare = 0;
    if (trip.metro) {
        robot.rideFrom = trip.fromStation;
        robot.rideVia = trip.viaStation;
        robot.rideTo = trip.toStation;
        robot.boardsAt = state_.tick + trip.minutesToStation;
        robot.alightsAt = robot.boardsAt + trip.minutesUnderground;
        // A town's metro runs free until its Metro Authority is founded (K12).
        fare = transit_.IsValid() ? std::min<std::int64_t>(kMetroFare, robot.credits) : 0;
        if (fare > 0) {
            Sell(robot, transit_, fare);
        }
        state_.today.fares += fare;
        ++state_.today.metroRides;
    } else {
        robot.rideFrom = 0;
        robot.rideVia = 0;
        robot.rideTo = 0;
        robot.boardsAt = 0;
        robot.alightsAt = 0;
    }
    if (IsGuestTrip(robot, destination)) {
        ++reserved_[destination.value];
    }
    ++state_.today.walks;
    Emit({.tick = state_.tick,
          .kind = EventKind::Departed,
          .robot = robot.id,
          .room = robot.location,
          .otherRoom = destination,
          .minutes = trip.minutes,
          .credits = fare,
          .metro = trip.metro,
          .fromStation = trip.fromStation,
          .viaStation = trip.viaStation,
          .toStation = trip.toStation});
}

}  // namespace mechapunk::sim
