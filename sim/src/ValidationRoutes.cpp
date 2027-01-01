// The steps of a robot's trip, checked on load: what `ValidateRoutes` (declared
// in World.hpp and called by `ValidateWorldState`) accepts of the steps a
// walking robot saved with the trip it is in the middle of.
//
// Split out of Validation.cpp to keep the validation module inside the budget
// (the guide's recipe 1.6: whole functions moved by topic into a new file, in
// its own module `route-validation`).

#include <cmath>
#include <cstdlib>
#include <expected>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Route.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// A robot's route: the steps of the trip it planned when it set off, saved with
// it (task O, step O3b). The view and the inspector follow these steps, so a
// load refuses a route that could not be walked: a robot that is not walking
// has none, one that is has steps that join up from its departure to the minute
// it next acts, and every step names only things the city has - a building, a
// room, two street nodes, a platform and one of its two ends, a line, one of
// that line's runs of a service day and the two stops of it the robot gets on
// and off at - and stays inside the building whose floors it climbs.
//
// This runs after `ValidateGuideway`, because the run of a ride step counts the
// trains of a line's service day, which only the timetable can count; it is
// built here at most once per load, and only when some robot really has a ride
// to look at, so a city with no metro costs nothing extra.
std::expected<void, std::string> ValidateRoutes(const WorldState& state) {
    const auto fail = [](std::string message) {
        return std::unexpected(std::move(message));
    };
    const City& city = state.city;
    const RoomIndex rooms(city);
    std::optional<Timetable> timetable{};
    // REQ-355
    const ElevatorRules rules = RulesOf(state.settings.nav);
    for (std::size_t at = 0; at != state.lifts.size(); ++at) {
        const Lift& lift = state.lifts[at];
        const Building* building = city.FindBuilding(lift.building);
        if (building == nullptr || lift.car >= CarsOf(building->floors, rules) || lift.floor >= building->floors ||
            std::abs(lift.heading) > 1 || !std::isfinite(lift.at)) {
            return fail(std::format("Lift {} of building {} stands nowhere", lift.car, lift.building.value));
        }
        // It has been run a minute ahead, and no floor or stop takes it longer
        // than one more.
        const double latest = static_cast<double>(state.tick) + 3.0;
        bool drawn = lift.state == LiftState::Idle || lift.at <= latest;
        for (std::size_t leg = 0; leg != lift.legs.size(); ++leg) {
            const LiftLeg& each = lift.legs[leg];
            drawn = drawn && each.starts <= each.ends && each.ends <= latest && each.from < building->floors && each.to < building->floors &&
                    (leg == 0 || lift.legs[leg - 1].ends <= each.starts);
        }
        if (!drawn) {
            return fail(std::format("Lift {} of building {} moves at no possible minute", lift.car, lift.building.value));
        }
        if (at > 0 && std::pair{state.lifts[at - 1].building.value, state.lifts[at - 1].car} >= std::pair{lift.building.value, lift.car}) {
            return fail("The lifts are not sorted by building and car");
        }
    }
    for (const Robot& robot : state.robots) {
        if (robot.activity != RobotActivity::Walking) {
            // Nobody follows a finished trip: `Arrive` clears the steps when
            // the walk ends, so a robot at rest or at work that keeps a route
            // is a state the simulation never writes.
            if (!robot.route.empty()) {
                return fail(std::format(
                    "Robot '{}' keeps the {} steps of a trip it is no longer "
                    "walking",
                    robot.name, robot.route.size()));
            }
            continue;
        }
        if (robot.route.empty()) {
            return fail(std::format(
                "Robot '{}' is walking with no steps to walk", robot.name));
        }
        if (!Continuous(robot.route)) {
            return fail(std::format(
                "Robot '{}' has steps that do not start where the step before "
                "them ended",
                robot.name));
        }
        // The whole trip is those steps: it begins the minute the robot left and
        // ends at the minute it next acts.
        if (robot.route.front().starts != static_cast<double>(robot.departedAt)) {
            return fail(std::format(
                "Robot '{}' left at minute {} and its steps begin at {}",
                robot.name, robot.departedAt, robot.route.front().starts));
        }
        if (const auto arrival = ArrivalTick(robot.route);
            arrival != robot.nextActionAt) {
            return fail(std::format(
                "Robot '{}'s steps arrive at minute {}, it acts again at {}",
                robot.name, arrival, robot.nextActionAt));
        }
        // The building a step is in: named where the route goes indoors, and
        // otherwise the last one the route has stood in, which is where its
        // stairs and its elevator are.
        const Building* building{};
        for (std::size_t step = 0; step != robot.route.size(); ++step) {
            const RouteStep& part = robot.route[step];
            switch (part.kind) {
                case StepKind::Indoors: {
                    if (!city.FindBuilding(part.building)) {
                        return fail(std::format(
                            "Robot '{}'s step {} crosses building {}, which "
                            "the city does not have",
                            robot.name, step, part.building.value));
                    }
                    const auto found = rooms.Find(part.room);
                    if (!found) {
                        return fail(std::format(
                            "Robot '{}'s step {} crosses room {}, which the "
                            "city does not have",
                            robot.name, step, part.room.value));
                    }
                    // The step names the building its room stands in: a
                    // route planned from a stale room index named the
                    // building that had moved into the room's place.
                    // REQ-181
                    if (found->building->id != part.building) {
                        return fail(std::format(
                            "Robot '{}'s step {} crosses room {} of building "
                            "{} but names building {}",
                            robot.name, step, part.room.value,
                            found->building->id.value, part.building.value));
                    }
                    building = found->building;
                    break;
                }
                case StepKind::Stairs:
                case StepKind::Elevator: {
                    // Whose floors the step climbs: a trip goes down its own
                    // building's stairs on the way out, where the building is
                    // the one the route last went indoors in, and up its
                    // destination's on the way in, where only the room step
                    // that follows names that building. A step that names a
                    // building of its own - as the elevator of task O will -
                    // is read as climbing there.
                    const Building* owned{};
                    const RouteStep& next =
                        step + 1 < robot.route.size()
                            ? robot.route[step + 1]
                            : part;
                    if (part.building.IsValid()) {
                        owned = city.FindBuilding(part.building);
                        if (!owned) {
                            return fail(std::format(
                                "Robot '{}'s step {} climbs in building {}, "
                                "which the city does not have",
                                robot.name, step, part.building.value));
                        }
                    } else if (next.kind == StepKind::Indoors &&
                               next.building.IsValid()) {
                        owned = city.FindBuilding(next.building);
                        if (!owned) {
                            return fail(std::format(
                                "Robot '{}'s step {} climbs into building {}, "
                                "which the city does not have",
                                robot.name, step, next.building.value));
                        }
                    } else {
                        owned = building;
                    }
                    if (!owned) {
                        return fail(std::format(
                            "Robot '{}'s step {} goes from floor {} to floor "
                            "{} without a building of the city to climb in",
                            robot.name, step, part.fromFloor, part.toFloor));
                    }
                    if (part.fromFloor >= owned->floors ||
                        part.toFloor >= owned->floors) {
                        return fail(std::format(
                            "Robot '{}'s step {} goes from floor {} to floor "
                            "{} of a building with {} floors",
                            robot.name, step, part.fromFloor, part.toFloor,
                            owned->floors));
                    }
                    // REQ-355
                    if (part.kind == StepKind::Elevator &&
                        (part.fromFloor == part.toFloor || part.place >= 64 || !std::isfinite(part.boards) || part.boards < 0.0)) {
                        return fail(std::format("Robot '{}'s step {} takes no possible lift", robot.name, step));
                    }
                    break;
                }
                case StepKind::Street: {
                    if (part.fromNode.value >= city.nodes.size() ||
                        part.toNode.value >= city.nodes.size()) {
                        return fail(std::format(
                            "Robot '{}'s step {} walks from node {} to node "
                            "{}, the city has {} nodes",
                            robot.name, step, part.fromNode.value,
                            part.toNode.value, city.nodes.size()));
                    }
                    break;
                }
                case StepKind::StationStairs:
                case StepKind::Wait: {
                    if (part.platform >= city.guideway.platforms.size()) {
                        return fail(std::format(
                            "Robot '{}'s step {} is on platform {}, the city "
                            "has {}",
                            robot.name, step, part.platform,
                            city.guideway.platforms.size()));
                    }
                    // A platform has stairs at both of its ends and no more
                    // (task N, step N6b), so a route cannot name a third.
                    // Only stairs below the centre name a building, the one
                    // they lead to. REQ-314
                    const std::uint32_t station = city.guideway.platforms[part.platform].station;
                    const bool below = city.centre && station < city.stations.size() &&
                                       city.stations[station].node == city.centre->interchange;
                    const bool leads = part.kind == StepKind::StationStairs && below
                                           ? part.building == city.centre->square ||
                                                 part.building == city.centre->station
                                           : !part.building.IsValid();
                    if (!leads) {
                        return fail(std::format("Robot '{}'s step {} is on stairs to building {}",
                                                robot.name, step, part.building.value));
                    }
                    if (part.end > 1) {
                        return fail(std::format(
                            "Robot '{}'s step {} is at end {} of platform {}, "
                            "which has ends 0 and 1",
                            robot.name, step, part.end, part.platform));
                    }
                    break;
                }
                case StepKind::Ride: {
                    if (part.line >= city.lines.size()) {
                        return fail(std::format(
                            "Robot '{}'s step {} rides line {}, the city has "
                            "{}",
                            robot.name, step, part.line, city.lines.size()));
                    }
                    if (!timetable) {
                        timetable.emplace(city.guideway, city.lines);
                    }
                    const TransitLine& line = city.lines[part.line];
                    if (part.fromStop >= line.stops.size() ||
                        part.toStop >= line.stops.size()) {
                        return fail(std::format(
                            "Robot '{}'s step {} rides stop {} or {} of line "
                            "{}, which has {} stops",
                            robot.name, step, part.fromStop, part.toStop,
                            part.line, line.stops.size()));
                    }
                    if (part.run >= timetable->RunsOf(part.line).size()) {
                        return fail(std::format(
                            "Robot '{}'s step {} rides run {} of line {}, which "
                            "has {} runs in a service day",
                            robot.name, step, part.run, part.line,
                            timetable->RunsOf(part.line).size()));
                    }
                    break;
                }
                // REQ-309
                case StepKind::Alight: {
                    const auto found = rooms.Find(part.room);
                    if (step != 0 || !city.centre || !found || found->building->id != city.centre->station ||
                        part.building != city.centre->station || robot.location != part.room ||
                        part.platform > 1 || part.car >= kIntercitySeats.size() ||
                        part.place >= kIntercitySeats.at(part.car) || part.alightDoor > 1) {
                        return fail(std::format("Robot '{}'s step {} leaves no intercity train", robot.name, step));
                    }
                    building = found->building;
                    break;
                }
                case StepKind::Transfer: {
                    // Changing line names nothing itself: the two rides either
                    // side of it say which line comes in and which goes out.
                    break;
                }
            }
        }
    }
    return {};
}

}  // namespace mechapunk::sim
