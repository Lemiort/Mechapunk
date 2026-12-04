// Where a robot is drawn following the steps it saved when it set off (task O,
// step O3c2c): `StepPoints` (RouteWalks.hpp) picks the points of the step under
// way; what this file adds is the plain data only the view owns - the ways out
// of the trip's two rooms from the spots its robots take (`WaysOf` and
// `SpotFor`), the street ways it caches per pair of nodes (`NodesBetween`), and
// the pose at this frame of the car the route's ride is on (`Metro::TrainOfRun`
// and `TrainAt`, drawn by `TrainPoseOf` in CityTracks.cpp). The view never
// invents a way any more, so the simulation, the inspector and the trains all
// agree on where a robot stands.

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "CityView.hpp"
#include "RouteWalks.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk {

std::optional<CityView::Placement> CityView::FollowRoute(const RobotFrame& robot,
                                                         double renderTick) {
    if (robot.route == nullptr || robot.route->empty()) {
        return std::nullopt;  // Nothing saved to follow.
    }
    const std::vector<sim::RouteStep>& steps = *robot.route;
    const sim::RouteStep* current = sim::StepAt(steps, renderTick);
    if (current == nullptr) {
        return std::nullopt;
    }
    // The ways out of the room the robot left and of the one it is going to,
    // each from the spot it takes there: the same ways the open floor draws,
    // planned once and cached.
    std::span<const WalkPoint> outWay;
    if (const RoomWays* ways = WaysOf(robot.location)) {
        const std::size_t spot =
            SpotFor(robot.id, robot.location, ways->home, ways->fromSpot.size(),
                    static_cast<double>(robot.departedAt), ways->staffSpots,
                    robot.workspace == robot.location);
        outWay = ways->fromSpot.empty() ? std::span<const WalkPoint>{ways->fromDoor}
                                        : std::span<const WalkPoint>{ways->fromSpot[spot]};
    }
    std::span<const WalkPoint> inWay;
    if (const RoomWays* ways = WaysOf(robot.destination)) {
        const std::size_t spot =
            SpotFor(robot.id, robot.destination, ways->home, ways->fromSpot.size(),
                    static_cast<double>(robot.arrivesAt), ways->staffSpots,
                    robot.workspace == robot.destination);
        inWay = ways->fromSpot.empty() ? std::span<const WalkPoint>{ways->fromDoor}
                                       : std::span<const WalkPoint>{ways->fromSpot[spot]};
    }
    // One street way per Street step, in the route's order: the intersections
    // walked between the step's two nodes, borrowed from the per-node-pair cache
    // the view keeps for the whole city.
    std::vector<std::span<const glm::vec3>> streets;
    for (const sim::RouteStep& step : steps) {
        if (step.kind == sim::StepKind::Street) {
            streets.push_back(NodesBetween(step.fromNode, step.toNode));
        }
    }
    // The car of the ride the robot is on: the last ride of the route whose
    // start this minute has reached, posed as the view draws its train.
    std::optional<CarPose> car;
    for (const sim::RouteStep& step : steps) {
        if (step.kind == sim::StepKind::Ride && step.starts <= renderTick &&
            step.line < metro_.Lines().size()) {
            const TrainPose pose =
                TrainPoseOf(metro_.TrainAt(step.line,
                                          metro_.TrainOfRun(step.line, step.run),
                                          renderTick));
            car = route_detail::RiderCar(robot.id, pose);
        }
    }
    walk_ = route_detail::StepPoints(city_, steps, robot,
                                     route_detail::RouteWalks{.outWay = outWay,
                                                             .inWay = inWay,
                                                             .streets = streets,
                                                             .car = car},
                                     static_cast<std::size_t>(current - steps.data()));
    if (walk_.empty()) {
        return std::nullopt;
    }
    auto placed = FollowWalk(robot, current->starts, current->ends, renderTick,
                             current->kind == sim::StepKind::Ride);
    if (placed && current->kind == sim::StepKind::Ride &&
        renderTick - current->starts > sim::kDwellMinutes &&
        current->ends - renderTick > sim::kDwellMinutes) {
        // Midway through the ride: standing at its own place in the car.
        placed->riding = true;
    }
    return placed;
}

}  // namespace mechapunk
