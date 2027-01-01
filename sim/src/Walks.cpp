// A robot setting off: the trip it takes (walk or metro), the fare it pays, the
// route it books, and the counters and event that record it leaving its room.
// Moved out of Behaviour.cpp to make room (task O, step O0); `Arrive`, which
// ends the trip, stays with `Act` there. `PlanRoute` cuts the trip into route
// steps for the robot to follow, and `LiftEnded` moves them once its elevator has come.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

#include "TradeRules.hpp"

namespace mechapunk::sim {

void World::StartWalk(Robot& robot, EntityId destination, const std::optional<RouteStep>& alight) {
    // Couriers go on foot (REQ-325); officers may ride to their patrol.
    bool metroAllowed = !(destination == robot.patrol && TradeRules(*this).IsCourier(robot));
    Trip trip = PlanTrip(robot.location, destination, metroAllowed);
    // A robot walks rather than miss tonight's rent for a fare.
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
    robot.route = PlanRoute(robot, robot.location, destination, metroAllowed, alight ? std::vector{*alight} : std::vector<RouteStep>{});
    elevators_.Expect(robot, RulesOf(state_.settings.nav));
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

void World::ReleaseRoute(std::span<const RouteStep> route) {
    for (const RouteStep& step : route) {
        if (step.kind == StepKind::Ride && step.line < state_.city.lines.size()) {
            trains_.Release(
                step, metro_.ServiceDayOf(step.line, step.run, step.fromStop, step.starts),
                static_cast<std::uint32_t>(state_.city.lines[step.line].stops.size()));
        }
    }
}

// REQ-355
void World::LiftEnded(Robot& robot, std::size_t step, double planned) {
    std::vector<RouteStep>& route = robot.route;
    const std::span<const RouteStep> rest = std::span{route}.subspan(step + 1);
    const double late = route[step].ends - planned;
    const bool rides = std::ranges::any_of(rest, [](const RouteStep& each) { return each.kind == StepKind::Ride; });
    if (rides && (late > 0.0 || late < -1.0)) {
        // The train it planned on would be gone, or there is one before it.
        // Its ticket is paid, even if no train has a place and it walks.
        ReleaseRoute(rest);
        std::vector<RouteStep> begun(route.begin(), route.begin() + static_cast<std::ptrdiff_t>(step) + 1);
        route = PlanRoute(robot, robot.location, robot.destination, true, std::move(begun));
    } else {
        for (std::size_t next = step + 1; next < route.size(); ++next) {
            const double minutes = route[next].ends - route[next].starts;
            route[next].starts = route[next - 1].ends;
            if (route[next].kind == StepKind::Wait) {
                break;  // For the same train, only longer.
            }
            route[next].ends = route[next].starts + minutes;
        }
    }
    Tick arrival = std::max(ArrivalTick(route), state_.tick + 1);
    // Nobody is let in before the place opens.
    if (const auto room = rooms_.Find(robot.destination);
        arrival < robot.nextActionAt && room && IsGuestTrip(robot, robot.destination) &&
        !IsOpen(*FindVenueRules(room->room->kind), MinuteOfDay(arrival))) {
        arrival = robot.nextActionAt;
    }
    if (arrival != ArrivalTick(route)) {
        route.back().ends = static_cast<double>(arrival);
    }
    robot.nextActionAt = arrival;
    elevators_.Expect(robot, RulesOf(state_.settings.nav));
}

// The trip of this robot as steps. Indoors steps
// take `nav.indoorSeconds` (none from a ground floor venue, which has a street
// door); a floor change is the stairs at `nav.stairFloorsPerMinute` scaled by
// the legs, or the building's elevator, whichever is usually quicker (a robot
// with broken legs takes the elevator whenever there is one), reckoned at its
// worst until it has come (`LiftEnded`); streets are walked at 75 metres a minute scaled by the legs; the metro
// is asked for its legs at the minute the robot reaches the platform.
std::vector<RouteStep> World::PlanRoute(const Robot& robot, EntityId fromRoomId,
                                        EntityId toRoomId, bool metroAllowed,
                                        std::vector<RouteStep> begun) {
    const Trip estimate = PlanTrip(fromRoomId, toRoomId, metroAllowed);
    const auto from = rooms_.Find(fromRoomId);
    const auto to = rooms_.Find(toRoomId);
    const NavSettings& nav = state_.settings.nav;
    const ElevatorRules rules = RulesOf(nav);
    const double factor =
        static_cast<double>(WalkFactorPercent(robot.body, state_.settings.body)) / 100.0;
    const PartState& bodyLegs = Part(robot.body, BodyPart::Legs);
    const bool brokenLegs =
        !bodyLegs.lost && bodyLegs.condition <= state_.settings.body.brokenLegsCondition;

    std::vector<RouteStep> route = begun;
    double t = begun.empty() ? static_cast<double>(state_.tick) : begun.back().ends;
    const bool outside = !begun.empty() && begun.back().kind == StepKind::Elevator;
    const auto indoor = [&](const Building& building, const RoomRef& ref) {
        const bool streetDoor = ref.room->floor == 0 && IsVenue(ref.room->kind);
        RouteStep step;
        step.kind = StepKind::Indoors;
        step.starts = t;
        // Across the paving to a bench or a group, or back to the corner.
        // REQ-311
        const bool square = ref.room->kind == RoomKind::Square;
        step.ends = t + (square       ? static_cast<double>(kSquareWalkMeters) / kWalkingMetersPerMinute * factor
                         : streetDoor ? 0.0
                                      : static_cast<double>(nav.indoorSeconds) / 60.0);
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
    // The stairs or the elevator, whichever is usually quicker.
    // REQ-355
    const auto change = [&](const Building& building, std::uint32_t fromFloor,
                            std::uint32_t toFloor) {
        if (fromFloor == toFloor) {
            return;
        }
        const std::uint32_t floors =
            fromFloor > toFloor ? fromFloor - toFloor : toFloor - fromFloor;
        const double stairs = static_cast<double>(floors) /
                              static_cast<double>(nav.stairFloorsPerMinute) * factor;
        const LiftMinutes lift = LiftMinutesFor(building.floors, floors, rules);
        const bool elevator = CarsOf(building.floors, rules) != 0 && (brokenLegs || lift.usual < stairs);
        RouteStep step;
        step.kind = elevator ? StepKind::Elevator : StepKind::Stairs;
        step.starts = t;
        step.ends = t + (elevator ? lift.worst : stairs);
        if (elevator) {
            step.building = building.id;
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
        outside ? 0 : static_cast<Tick>(std::ceil(t)) +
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
    if (!outside) {
        indoor(fromBuilding, *from);
    }
    if (from->building == to->building) {
        change(fromBuilding, outFloor, inFloor);
        indoor(toBuilding, *to);
        finish();
        return route;
    }
    if (!outside) {
        change(fromBuilding, outFloor, 0);
    }
    const NodeId start = fromBuilding.entrance;
    const NodeId end = toBuilding.entrance;
    if (!estimate.metro) {
        street(start, end, routes_.DistanceMeters(start, end).value_or(0));
        change(toBuilding, 0, inFloor);
        indoor(toBuilding, *to);
        finish();
        return route;
    }
    // REQ-083
    // By metro. The robot reaches its platform at `boardsAt`; the timetable
    // answers with the trains it can take from then. The robot enters the
    // station by the end of the platform nearer where it came from, and rides
    // the car nearer the end it will leave by; a leg whose car is full lets the
    // train go and takes the next run of the line, up to
    // `metro.maxRunsWaited` runs, after which the robot walks.
    const NodeId boardNode = state_.city.stations.at(estimate.fromStation).node;
    const NodeId alightNode = state_.city.stations.at(estimate.toStation).node;
    street(start, boardNode, metersToStation_.at(start.value));
    const double boardsAt = t;
    std::vector<Leg> legs = metro_.Route(estimate.fromStation, estimate.toStation, boardsAt);
    const MetroSettings& metroSettings = state_.settings.metro;
    const auto seats = static_cast<std::uint32_t>(metroSettings.seatsPerCar);
    const auto standing = static_cast<std::uint32_t>(metroSettings.standingPerCar);
    const auto platformOfStop = [&](std::uint32_t line, std::uint32_t stop) {
        return state_.city.lines.at(line).stops.at(stop).platform;
    };
    const CityNode& endNode = state_.city.nodes.at(end.value);
    const CityNode& startNode = state_.city.nodes.at(start.value);
    std::vector<RouteStep> rides;
    bool giveUp = legs.empty();
    for (std::size_t leg = 0; leg < legs.size() && !giveUp; ++leg) {
        for (std::uint32_t waited = 0;; ++waited) {
            const bool last = leg + 1 == legs.size();
            const Leg& ride = legs[leg];
            const auto stopCount = static_cast<std::uint32_t>(state_.city.lines.at(ride.line).stops.size());
            // The end it leaves by: toward the street it walks on to, and
            // whichever end of the platform's segment a change of line has.
            const std::uint32_t alightPlatform = platformOfStop(ride.line, ride.toStop);
            const std::uint8_t exitEnd =
                last ? NearerPlatformEnd(state_.city, alightPlatform, endNode.x, endNode.z)
                     : 0;
            const std::uint32_t car =
                exitEnd == AheadEndOfStop(state_.city, ride.line, ride.toStop) ? 0U : 1U;
            const std::int64_t day =
                metro_.ServiceDayOf(ride.line, ride.run, ride.fromStop, ride.departs);
            RouteStep step;
            step.kind = StepKind::Ride;
            // From the doors opening at the boarding platform to their
            // shutting at the alighting one: the robot gets on while the
            // train stands, and off before it leaves again.
            step.starts = ride.departs - kDwellMinutes;
            step.ends = ride.arrives + kDwellMinutes;
            step.line = ride.line;
            step.run = ride.run;
            step.fromStop = ride.fromStop;
            step.toStop = ride.toStop;
            // A ride the booking does not know (it does not run forward from
            // one stop of its run to a later one) keeps car 0, place 0.
            const bool bookable = ride.fromStop < ride.toStop;
            bool placed = !bookable;
            if (bookable) {
                const auto booking = trains_.Book(ride.line, ride.run, day, ride.fromStop,
                                                  ride.toStop, stopCount, car, seats, standing);
                if (booking) {
                    placed = true;
                    step.car = booking->car;
                    step.place = booking->place;
                    const PlacePoint point = PlaceOf(booking->place, seats, standing);
                    step.door = DoorOf(point, PlatformSideOfStop(state_.city, ride.line,
                                                                 ride.fromStop));
                    step.alightDoor =
                        DoorOf(point, PlatformSideOfStop(state_.city, ride.line, ride.toStop));
                }
            }
            if (placed) {
                rides.push_back(step);
                break;
            }
            // Full: the robot lets this train go and takes the next of the
            // line. The legs after it are asked again from that minute.
            // Counted once a trip, not again when its elevator was late.
            if (!outside) {
                ++state_.today.leftOnPlatform;
                ++state_.city.lines.at(ride.line).crowdedToday;
            }
            if (waited + 1 > static_cast<std::uint32_t>(metroSettings.maxRunsWaited)) {
                giveUp = true;
                break;
            }
            std::vector<Leg> later = metro_.Route(ride.fromStation, estimate.toStation,
                                                  ride.departs + 1e-6);
            if (later.empty()) {
                giveUp = true;
                break;
            }
            legs.erase(legs.begin() + static_cast<std::ptrdiff_t>(leg), legs.end());
            legs.insert(legs.end(), later.begin(), later.end());
        }
    }
    if (giveUp) {
        // No train to take at that minute, or none with a place: walk, and
        // give back everything booked for the way by metro.
        ReleaseRoute(rides);
        return PlanRoute(robot, fromRoomId, toRoomId, false, std::move(begun));
    }
    const std::uint32_t boardPlatform = platformOfStop(legs.front().line, legs.front().fromStop);
    const std::uint8_t enterEnd =
        NearerPlatformEnd(state_.city, boardPlatform, startNode.x, startNode.z);
    {
        RouteStep step;
        step.kind = StepKind::StationStairs;
        step.starts = t;
        step.ends = t;
        step.platform = boardPlatform;
        step.up = true;
        step.end = enterEnd;
        // Below the centre: in by the square or by the station's hall. REQ-314
        step.building = CentreWayOut(state_.city, boardNode, fromBuilding);
        route.push_back(step);
        RouteStep wait;
        wait.kind = StepKind::Wait;
        wait.starts = t;
        wait.ends = rides.front().starts;  // The doors open.
        wait.platform = boardPlatform;
        wait.end = enterEnd;
        route.push_back(wait);
        t = wait.ends;
    }
    for (std::size_t leg = 0; leg < rides.size(); ++leg) {
        route.push_back(rides[leg]);
        t = rides[leg].ends;
        if (leg + 1 < rides.size()) {
            RouteStep changeLine;
            changeLine.kind = StepKind::Transfer;
            changeLine.starts = t;
            changeLine.ends = rides[leg + 1].starts;
            route.push_back(changeLine);
            t = changeLine.ends;
        }
    }
    {
        const std::uint32_t alightPlatform = platformOfStop(legs.back().line, legs.back().toStop);
        RouteStep step;
        step.kind = StepKind::StationStairs;
        step.starts = t;
        step.ends = t;
        step.platform = alightPlatform;
        step.up = false;
        step.end = NearerPlatformEnd(state_.city, alightPlatform, endNode.x, endNode.z);
        step.building = CentreWayOut(state_.city, alightNode, toBuilding);
        route.push_back(step);
    }
    street(alightNode, end, metersToStation_.at(end.value));
    change(toBuilding, 0, inFloor);
    indoor(toBuilding, *to);
    finish();
    return route;
}

}  // namespace mechapunk::sim
