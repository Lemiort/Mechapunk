// A robot setting off: the trip it takes (walk or metro), the fare it pays,
// the ride it books, and the counters and event that record it leaving its
// room. Moved out of Behaviour.cpp to make room (task O, step O0); `Arrive`,
// which ends the trip, stays with `Act` there. `PlanRoute` (step O2) cuts
// the same trip into route steps for the robot to follow.
#include <algorithm>
#include <cstdint>
#include <stdexcept>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {
constexpr std::uint32_t kWalkingMetersPerMinute = 75;
constexpr std::uint32_t kFloorsPerMinute = 3;

std::uint32_t WalkMinutes(std::uint32_t meters) {
    return (meters + kWalkingMetersPerMinute - 1) / kWalkingMetersPerMinute;
}

std::uint32_t StairMinutes(std::uint32_t floors) {
    return (floors + kFloorsPerMinute - 1) / kFloorsPerMinute;
}

// The part of a walk's minutes its stairs take, so a route can share the
// minutes `PlanTrip` charges a walk between its stairs at 1/3 minute a floor
// and its streets at 1/75 minute a metre. A walk that measures neither (the
// minute `PlanTrip` charges even next door) has no stairs to pay.
double StairShare(std::uint32_t minutes, std::uint32_t meters, std::uint32_t floors) {
    const double street = static_cast<double>(meters) / kWalkingMetersPerMinute;
    const double stairs = static_cast<double>(floors) / kFloorsPerMinute;
    if (stairs + street == 0.0) {
        return 0.0;
    }
    return static_cast<double>(minutes) * stairs / (stairs + street);
}
}  // namespace

void World::StartWalk(Robot& robot, EntityId destination) {
    Trip trip = PlanTrip(robot.location, destination);
    // A robot walks rather than miss tonight's rent for a fare.
    bool metroAllowed = true;
    if (trip.metro && robot.credits - static_cast<std::int64_t>(kMetroFare) <
                          RentOf(robot) + robot.rentOwed) {
        trip = PlanTrip(robot.location, destination, false);
        metroAllowed = false;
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
    // The steps of this very trip (task O, step O3a), asked from the same
    // `PlanRoute` step O2 wrote with the same arguments, so the route splits
    // the same minutes between the same stairs, streets and legs: its last
    // step ends at `nextActionAt` and its rides name the runs, the stops and
    // the line the five fields above name. Nothing books a place yet, and the
    // view keeps following the fields until step O3c reads the route.
    robot.route = PlanRoute(robot, robot.location, destination, metroAllowed);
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

// Today's trip for this robot's legs, cut into the steps of a route (task O,
// step O2): out of its room, down its building's stairs, along the streets,
// up the station's stairs, a wait on the platform, the rides on the very runs
// of the timetable `PlanTrip` chose, and on into the room it is going to.
// Nothing is booked yet: each ride says on which run of which line it boards
// and at which stops, and the car, the place and the doors come in step O8.
// The arrival is today's minute exactly: the indoor steps have no length,
// the walking minutes are shared between stairs and streets at the rates
// today charges them, and the wait and the rides are `PlanTrip`'s offsets
// from the minute the robot reaches the platform, moved to start at the
// scaled `boardsAt` the robot will really have (as the five ride fields do
// today, `alightsAt` included).
std::vector<RouteStep> World::PlanRoute(const Robot& robot, EntityId fromRoomId,
                                        EntityId toRoomId, bool metroAllowed) {
    Trip trip = PlanTrip(fromRoomId, toRoomId, metroAllowed);
    trip = ScaledForLegs(trip, WalkFactorPercent(robot.body, state_.settings.body));
    const auto from = rooms_.Find(fromRoomId);
    const auto to = rooms_.Find(toRoomId);
    std::vector<RouteStep> route;
    double t = static_cast<double>(state_.tick);
    const auto indoor = [&](EntityId building, EntityId room) {
        // Across one floor between a room and its core: no length until
        // step O4 gives the walk its indoor seconds.
        RouteStep step;
        step.kind = StepKind::Indoors;
        step.starts = t;
        step.ends = t;
        step.building = building;
        step.room = room;
        route.push_back(step);
    };
    indoor(from->building->id, fromRoomId);
    const auto stairs = [&](std::uint32_t fromFloor, std::uint32_t toFloor,
                            double minutes) {
        RouteStep step;
        step.kind = StepKind::Stairs;
        step.starts = t;
        step.ends = t + minutes;
        step.fromFloor = fromFloor;
        step.toFloor = toFloor;
        route.push_back(step);
        t += minutes;
    };
    const auto street = [&](NodeId fromNode, NodeId toNode, double minutes) {
        RouteStep step;
        step.kind = StepKind::Street;
        step.starts = t;
        step.ends = t + minutes;
        step.fromNode = fromNode;
        step.toNode = toNode;
        route.push_back(step);
        t += minutes;
    };
    if (from->building == to->building) {
        // Today's `PlanTrip` spends an in-building trip on stairs: at least
        // a minute even next door, three floors a minute beyond. The whole
        // thing goes to one stair step, up or down, even when the floors
        // match and the minute belongs to no flight at all.
        stairs(from->room->floor, to->room->floor, static_cast<double>(trip.minutes));
        indoor(to->building->id, toRoomId);
        return route;
    }
    const NodeId start = from->building->entrance;
    const NodeId end = to->building->entrance;
    const std::uint32_t outFloor = from->room->floor;
    const std::uint32_t inFloor = to->room->floor;
    if (!trip.metro) {
        const std::uint32_t meters = routes_.DistanceMeters(start, end).value_or(0);
        const double share = StairShare(trip.minutes, meters, outFloor + inFloor);
        const double floors = static_cast<double>(outFloor + inFloor);
        // The stair share splits between the two flights in proportion to
        // their floors, so the route measures the walking as today does.
        const double down = floors == 0.0
                                ? 0.0
                                : share * static_cast<double>(outFloor) / floors;
        if (outFloor > 0) {
            stairs(outFloor, 0, down);
        }
        street(start, end, static_cast<double>(trip.minutes) - share);
        if (inFloor > 0) {
            stairs(0, inFloor, share - down);
        }
        indoor(to->building->id, toRoomId);
        return route;
    }
    // By metro: the same approach and onward walk around a wait and rides
    // on the legs `PlanTrip` chose, asked from the timetable at the same
    // ready minute it asked them (no state changes in between, so the legs
    // come back identical; a city that changed under the robot is a bug).
    const std::uint32_t boardMeters = metersToStation_.at(start.value);
    const std::uint32_t alightMeters = metersToStation_.at(end.value);
    const std::uint32_t rawToStation = WalkMinutes(boardMeters) + StairMinutes(outFloor);
    const double rawOnPlatform = t + static_cast<double>(rawToStation);
    const std::vector<Leg> legs =
        metro_.Route(trip.fromStation, trip.toStation, rawOnPlatform);
    if (legs.empty()) {
        throw std::logic_error("Trip by metro without a route");
    }
    const NodeId boardNode = state_.city.stations.at(trip.fromStation).node;
    const NodeId alightNode = state_.city.stations.at(trip.toStation).node;
    // The platform of the stop a leg boards at or leaves by.
    const auto platformOf = [&](const Leg& leg, bool boarding) {
        return state_.city.lines.at(leg.line)
            .stops.at(boarding ? leg.fromStop : leg.toStop)
            .platform;
    };
    // The robot reaches the platform at the scaled minute `boardsAt`, as
    // today's `Robot::boardsAt` says; every wait and ride is counted from
    // there, and the last ride runs to the end of the minute its train
    // arrives in - `minutesUnderground` counts to that, as today's does.
    const double boardsAt = t + static_cast<double>(trip.minutesToStation);
    const auto rideStart = [&](std::size_t leg) {
        return boardsAt + (legs[leg].departs - rawOnPlatform);
    };
    const auto rideEnd = [&](std::size_t leg) {
        return leg + 1 == legs.size()
                   ? boardsAt + static_cast<double>(trip.minutesUnderground)
                   : boardsAt + (legs[leg].arrives - rawOnPlatform);
    };
    const double preShare = StairShare(trip.minutesToStation, boardMeters, outFloor);
    if (outFloor > 0) {
        stairs(outFloor, 0, preShare);
    }
    street(start, boardNode, boardsAt - t);
    t = boardsAt;
    {
        RouteStep step;
        step.kind = StepKind::StationStairs;
        step.starts = t;
        step.ends = t;
        step.platform = platformOf(legs.front(), true);
        step.up = true;
        // Which of the platform's two ends the stairs stand at is chosen
        // with the car and door, in step O8; no booking yet.
        step.end = 0;
        route.push_back(step);
    }
    {
        RouteStep step;
        step.kind = StepKind::Wait;
        step.starts = t;
        step.ends = rideStart(0);
        step.platform = platformOf(legs.front(), true);
        step.end = 0;
        route.push_back(step);
    }
    for (std::size_t leg = 0; leg < legs.size(); ++leg) {
        RouteStep step;
        step.kind = StepKind::Ride;
        step.starts = rideStart(leg);
        step.ends = rideEnd(leg);
        step.line = legs[leg].line;
        step.run = legs[leg].run;
        step.fromStop = legs[leg].fromStop;
        step.toStop = legs[leg].toStop;
        // Car 0, place 0, doors 0: booked with capacity in step O8.
        route.push_back(step);
        t = rideEnd(leg);
        if (leg + 1 < legs.size()) {
            RouteStep change;
            change.kind = StepKind::Transfer;
            change.starts = t;
            change.ends = rideStart(leg + 1);
            route.push_back(change);
        }
    }
    {
        RouteStep step;
        step.kind = StepKind::StationStairs;
        step.starts = t;
        step.ends = t;
        step.platform = platformOf(legs.back(), false);
        step.up = false;
        step.end = 0;
        route.push_back(step);
    }
    const std::uint32_t postWalk =
        trip.minutes - trip.minutesUnderground - trip.minutesToStation;
    const double postShare = StairShare(postWalk, alightMeters, inFloor);
    street(alightNode, end, static_cast<double>(postWalk) - postShare);
    if (inFloor > 0) {
        stairs(0, inFloor, postShare);
    }
    indoor(to->building->id, toRoomId);
    return route;
}

}  // namespace mechapunk::sim
