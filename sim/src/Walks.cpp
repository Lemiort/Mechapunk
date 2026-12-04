// A robot setting off: the trip it takes (walk or metro), the fare it pays, the
// route it books, and the counters and event that record it leaving its room.
// Moved out of Behaviour.cpp to make room (task O, step O0); `Arrive`, which
// ends the trip, stays with `Act` there. `PlanRoute` cuts the trip into route
// steps for the robot to follow and books its places in elevator cars.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {
constexpr double kWalkingMetersPerMinute = 75.0;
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
    robot.activity = RobotActivity::Walking;
    robot.destination = destination;
    robot.departedAt = state_.tick;
    // The route is the trip: its arrival is its own, which a full elevator
    // or a missed train may put later than the estimate that chose it.
    robot.route = PlanRoute(robot, robot.location, destination, metroAllowed);
    robot.nextActionAt = ArrivalTick(robot.route);
    const bool byMetro = RideOf(robot.route).has_value();
    std::int64_t fare = 0;
    if (byMetro) {
        // A town's metro runs free until its Metro Authority is founded (K12).
        fare = transit_.IsValid() ? std::min<std::int64_t>(kMetroFare, robot.credits) : 0;
        if (fare > 0) {
            Sell(robot, transit_, fare);
        }
        state_.today.fares += fare;
        ++state_.today.metroRides;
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
          .minutes = static_cast<std::uint32_t>(robot.nextActionAt - state_.tick),
          .credits = fare,
          .metro = byMetro,
          .fromStation = byMetro ? trip.fromStation : 0,
          .viaStation = byMetro ? trip.viaStation : 0,
          .toStation = byMetro ? trip.toStation : 0});
}

void World::ReleaseRoute(const std::vector<RouteStep>& route) {
    const ElevatorRules rules = RulesOf(state_.settings.nav);
    for (const RouteStep& step : route) {
        if (step.kind != StepKind::Elevator) {
            continue;
        }
        if (const Building* building = state_.city.FindBuilding(step.building)) {
            elevators_.Release(step, building->floors, rules);
        }
    }
}

// The trip of this robot as steps, the elevator places booked. Indoors steps
// take `nav.indoorSeconds` (none from a ground floor venue, which has a street
// door); a floor change is the stairs at `nav.stairFloorsPerMinute` scaled by
// the legs, or the building's elevator at its booked wait and ride, whichever
// arrives first (a robot with broken legs takes the elevator whenever there is
// one); streets are walked at 75 metres a minute scaled by the legs; the metro
// is asked for its legs at the minute the robot reaches the platform.
std::vector<RouteStep> World::PlanRoute(const Robot& robot, EntityId fromRoomId,
                                        EntityId toRoomId, bool metroAllowed) {
    const Trip estimate = PlanTrip(fromRoomId, toRoomId, metroAllowed);
    const auto from = rooms_.Find(fromRoomId);
    const auto to = rooms_.Find(toRoomId);
    const NavSettings& nav = state_.settings.nav;
    const ElevatorRules rules = RulesOf(nav);
    const double factor =
        static_cast<double>(WalkFactorPercent(robot.body, state_.settings.body)) / 100.0;
    const PartState& legs = Part(robot.body, BodyPart::Legs);
    const bool brokenLegs =
        !legs.lost && legs.condition <= state_.settings.body.brokenLegsCondition;

    std::vector<RouteStep> route;
    double t = static_cast<double>(state_.tick);
    const auto indoor = [&](const Building& building, const RoomRef& ref) {
        const bool streetDoor = ref.room->floor == 0 && IsVenue(ref.room->kind);
        RouteStep step;
        step.kind = StepKind::Indoors;
        step.starts = t;
        step.ends = t + (streetDoor ? 0.0 : static_cast<double>(nav.indoorSeconds) / 60.0);
        step.building = building.id;
        step.room = ref.room->id;
        route.push_back(step);
        t = step.ends;
    };
    const auto street = [&](NodeId fromNode, NodeId toNode, std::uint32_t meters) {
        RouteStep step;
        step.kind = StepKind::Street;
        step.starts = t;
        step.ends = t + static_cast<double>(meters) / kWalkingMetersPerMinute * factor;
        step.fromNode = fromNode;
        step.toNode = toNode;
        route.push_back(step);
        t = step.ends;
    };
    // The stairs or the elevator, whichever arrives first.
    const auto change = [&](const Building& building, std::uint32_t fromFloor,
                            std::uint32_t toFloor) {
        if (fromFloor == toFloor) {
            return;
        }
        const std::uint32_t floors =
            fromFloor > toFloor ? fromFloor - toFloor : toFloor - fromFloor;
        const double stairs = static_cast<double>(floors) /
                              static_cast<double>(nav.stairFloorsPerMinute) * factor;
        const auto ride = elevators_.Book(building.id, building.floors, fromFloor,
                                          toFloor, t, rules);
        const bool elevator =
            ride && (brokenLegs || ride->arrivesAt < t + stairs - 1e-9);
        RouteStep step;
        step.starts = t;
        if (ride) {
            step.kind = StepKind::Elevator;
            step.ends = ride->arrivesAt;
            step.building = building.id;
            step.car = ride->car;
            step.place = ride->place;
            if (!elevator) {
                elevators_.Release(step, building.floors, rules);
            }
        }
        if (!elevator) {
            step = RouteStep{};
            step.kind = StepKind::Stairs;
            step.starts = t;
            step.ends = t + stairs;
        }
        step.fromFloor = fromFloor;
        step.toFloor = toFloor;
        route.push_back(step);
        t = step.ends;
    };
    // `Decide` timed the departure for the estimate's minutes (a venue opens
    // when the robot gets there, the rent is paid by then), so a walk never
    // ends before it: a route that is quicker than the estimate lingers in its
    // last room. Even next door takes a minute.
    const Tick earliest =
        state_.tick +
        ScaledForLegs(estimate, WalkFactorPercent(robot.body, state_.settings.body)).minutes;
    const auto finish = [&]() {
        if (ArrivalTick(route) < earliest) {
            route.back().ends = static_cast<double>(earliest);
        }
    };

    const Building& fromBuilding = *from->building;
    const Building& toBuilding = *to->building;
    const std::uint32_t outFloor = from->room->floor;
    const std::uint32_t inFloor = to->room->floor;
    indoor(fromBuilding, *from);
    if (from->building == to->building) {
        change(fromBuilding, outFloor, inFloor);
        indoor(toBuilding, *to);
        finish();
        return route;
    }
    change(fromBuilding, outFloor, 0);
    const NodeId start = fromBuilding.entrance;
    const NodeId end = toBuilding.entrance;
    if (!estimate.metro) {
        street(start, end, routes_.DistanceMeters(start, end).value_or(0));
        change(toBuilding, 0, inFloor);
        indoor(toBuilding, *to);
        finish();
        return route;
    }
    // By metro. The robot reaches its platform at `boardsAt`; the timetable
    // answers with the trains it can take from then.
    const NodeId boardNode = state_.city.stations.at(estimate.fromStation).node;
    const NodeId alightNode = state_.city.stations.at(estimate.toStation).node;
    street(start, boardNode, metersToStation_.at(start.value));
    const double boardsAt = t;
    const std::vector<Leg> legs2 = metro_.Route(estimate.fromStation, estimate.toStation, boardsAt);
    if (legs2.empty()) {
        // No train to take at that minute: walk, and give back what was booked.
        ReleaseRoute(route);
        return PlanRoute(robot, fromRoomId, toRoomId, false);
    }
    const auto platformOf = [&](const Leg& leg, bool boarding) {
        return state_.city.lines.at(leg.line)
            .stops.at(boarding ? leg.fromStop : leg.toStop)
            .platform;
    };
    {
        RouteStep step;
        step.kind = StepKind::StationStairs;
        step.starts = t;
        step.ends = t;
        step.platform = platformOf(legs2.front(), true);
        step.up = true;
        route.push_back(step);
        RouteStep wait;
        wait.kind = StepKind::Wait;
        wait.starts = t;
        wait.ends = legs2.front().departs;
        wait.platform = step.platform;
        route.push_back(wait);
        t = wait.ends;
    }
    for (std::size_t leg = 0; leg < legs2.size(); ++leg) {
        RouteStep step;
        step.kind = StepKind::Ride;
        step.starts = legs2[leg].departs;
        step.ends = legs2[leg].arrives;
        step.line = legs2[leg].line;
        step.run = legs2[leg].run;
        step.fromStop = legs2[leg].fromStop;
        step.toStop = legs2[leg].toStop;
        route.push_back(step);
        t = step.ends;
        if (leg + 1 < legs2.size()) {
            RouteStep changeLine;
            changeLine.kind = StepKind::Transfer;
            changeLine.starts = t;
            changeLine.ends = legs2[leg + 1].departs;
            route.push_back(changeLine);
            t = changeLine.ends;
        }
    }
    {
        RouteStep step;
        step.kind = StepKind::StationStairs;
        step.starts = t;
        step.ends = t;
        step.platform = platformOf(legs2.back(), false);
        step.up = false;
        route.push_back(step);
    }
    street(alightNode, end, metersToStation_.at(end.value));
    change(toBuilding, 0, inFloor);
    indoor(toBuilding, *to);
    finish();
    return route;
}

}  // namespace mechapunk::sim
