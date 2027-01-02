// REQ-086
// Where a robot is drawn following the steps it saved when it set off (task O,
// step O3c2c): `StepPoints` (RouteWalks.hpp) picks the points of the step under
// way; what this file adds is the plain data only the view owns - the ways out
// of the trip's two rooms from the spots its robots take (`WaysOf` and
// `SpotFor`), the street ways it caches per pair of nodes (`NodesBetween`), and
// the pose at this frame of the car the route's ride is on (`Metro::TrainOfRun`
// and `TrainAt`, drawn by `TrainPoseOf` in CityTracks.cpp). The view never
// invents a way any more, so the simulation, the inspector and the trains all
// agree on where a robot stands.

#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "CityView.hpp"
#include "RouteWalks.hpp"
#include "StepSpan.hpp"
#include "StationHall.hpp"
#include "Interior.hpp"
#include "LiftRide.hpp"
#include "LiftShafts.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Route.hpp"

namespace mechapunk {

namespace {
// 80 m a minute, as robots go to and from their places at a lift.
constexpr float kLiftWalk = 80.0F * CityView::kUnitsPerMeter;
}  // namespace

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
    // Midway through a ride it is at its place in the car, standing - or sitting
    // on its seat, facing the aisle (task T, step T4): nothing of the walk is
    // needed for that. REQ-363
    if (current->kind == sim::StepKind::Ride && current->line < metro_.Lines().size() &&
        renderTick - current->starts > sim::kDwellMinutes && current->ends - renderTick > sim::kDwellMinutes) {
        const TrainPose& train = pace_.Train(current->line, current->run, renderTick, [&] {
            return TrainPoseOf(metro_.TrainAt(current->line, metro_.TrainOfRun(current->line, current->run), renderTick));
        });
        const CarPose car = route_detail::BookedCar(current->car, train);
        const auto facing = route_detail::SeatedFacing(current->place, car);
        walk_.assign(1, {.position = route_detail::PlaceAboardAt(current->place, car), .spread = 0.0F, .building = {}, .floor = 0});
        return Placement{.position = walk_.front().position,
                         .direction = facing ? *facing : car.forward,
                         .building = {},
                         .aboard = true,
                         .riding = true,
                         .seated = facing.has_value()};
    }
    // REQ-341
    const auto index = static_cast<std::size_t>(current - steps.data());
    const StepSpan span = SpanOf(steps, index, static_cast<double>(robot.arrivesAt));
    // What changes within a step is built anew for each picture: a ride's car,
    // the square's crowd, and a rider going over to the other car. The rest is
    // kept while the step lasts. REQ-363
    const auto* crowd = robot.location == squarePlan_.room ? crowd_.OutWay(robot.id.value) : nullptr;
    const bool rides = std::ranges::contains(std::span{steps}.subspan(span.first, span.last - span.first + 1), sim::StepKind::Ride, &sim::RouteStep::kind);
    const bool crosses = current->kind == sim::StepKind::Elevator && current->car != 0 && lifts_ != nullptr &&
                         renderTick < LiftApproachOf(*current, lifts_->rules).settled;
    const bool keeps = crowd == nullptr && !rides && !crosses;
    const auto spotOf = [&](const KeptSpot& kept, sim::Tick at) {
        return SpotFor(robot.id, kept.room, kept.home, kept.count, static_cast<double>(at), kept.staffSpots, robot.workspace == kept.room);
    };
    const KeptWay* entry = keeps ? stepWays_.Find(robot.id, steps, index, robot.departedAt, robot.arrivesAt) : nullptr;
    if (entry != nullptr && ((entry->out.known && spotOf(entry->out, robot.departedAt) != entry->out.spot) ||
                             (entry->in.known && spotOf(entry->in, robot.arrivesAt) != entry->in.spot))) {
        entry = nullptr;
    }
    KeptSpot out;
    KeptSpot in;
    std::span<const WalkPoint> outWay;
    std::span<const WalkPoint> inWay;
    Walk fromCrowd;
    std::vector<std::span<const glm::vec3>> streets;
    std::optional<CarPose> car;
    Walk alight;
    Walk hall;
    // REQ-310
    const auto station = steps.front().kind == sim::StepKind::Alight ? shapes_.find(steps.front().building.value) : shapes_.end();
    const bool alights = station != shapes_.end();
    // The shaft points of every Elevator step: the doors of the car it books on
    // both floors and the place inside, as floor-plan points of the building.
    std::vector<route_detail::ElevatorWalk> elevators;
    const auto walkOf = [&](const sim::RouteStep& step) {
        route_detail::ElevatorWalk walk;
        const sim::Building* building = city_.FindBuilding(step.building);
        const auto shape = shapes_.find(step.building.value);
        if (building != nullptr && shape != shapes_.end()) {
            const std::uint32_t cars = sim::CarsOf(building->floors, sim::ElevatorRules{});
            // The door points and the car's place come from the plan's shafts
            // of the building's re-plan (`ReplanOf`, task S6, steps S6d and
            // S6f) - a car past the shafts the floor holds at the last one -
            // or the core's hall where the floor's core holds no shaft.
            const InteriorReplan& replan = ReplanOf(*building);
            const auto point = [&](std::uint32_t floor, bool inside) {
                NavPoint at{.floor = floor};
                // A floor without a core - a cinema's, a theater's hall - has
                // the lift where the ride's other end has it, or at its middle.
                const std::uint32_t other = floor == step.fromFloor ? step.toFloor : step.fromFloor;
                for (const std::uint32_t from : {floor, other}) {
                    if (from >= replan.floorRead.size()) {
                        continue;
                    }
                    const InteriorRead& read = replan.reads.at(replan.floorRead.at(from));
                    const std::vector<NavPoint> stops = inside ? LiftCars(read.params, read.interior, from)
                                                               : LiftDoors(read.params, read.interior, from);
                    const auto hall = CorePoint(read.params, read.interior, from);
                    // The shafts stand in the plan's raw lot metres; the lot's
                    // half-extents come off them as off the ways' points.
                    const glm::vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
                    if (!stops.empty()) {
                        at.position = stops.at(std::min(step.car, static_cast<std::uint32_t>(stops.size()) - 1U)).position - half;
                        if (inside) {
                            // Two abreast and four deep, each at the place it booked.
                            at.position.x += step.place % 2U == 0U ? -0.25F : 0.25F;
                            at.position.z += (static_cast<float>((step.place / 2U) % 4U) - 1.5F) * 0.42F;
                        }
                        break;
                    }
                    if (hall) {
                        at.position = hall->position - half;
                        break;
                    }
                }
                return WalkPoint{.position = ToWorld(shape->second, floor, at.position),
                                 .spread = 0.0F,
                                 .building = building->id,
                                 .floor = floor};
            };
            walk = {.valid = cars > 0U,
                    .doorFrom = point(step.fromFloor, false),
                    .insideFrom = point(step.fromFloor, true),
                    .insideTo = point(step.toFloor, true),
                    .doorTo = point(step.toFloor, false)};
            const auto aside = [&](std::uint32_t floor) -> std::optional<WalkPoint> {
                if (floor >= replan.floorRead.size()) {
                    return std::nullopt;
                }
                const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
                const std::vector<LiftShaft> shafts = LiftShaftsOf(read.params, read.interior, floor);
                if (shafts.empty()) {
                    return std::nullopt;
                }
                const auto at = shafts.at(std::min<std::size_t>(step.car, shafts.size() - 1U)).Aside();
                if (!at) {
                    return std::nullopt;
                }
                const glm::vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
                return WalkPoint{.position = ToWorld(shape->second, floor, *at - half), .spread = 0.0F, .building = building->id, .floor = floor};
            };
            walk.asideFrom = aside(step.fromFloor);
            walk.asideTo = aside(step.toFloor);
            // REQ-354
            const auto hall = [&](std::uint32_t floor) -> std::optional<WalkPoint> {
                if (floor >= replan.floorRead.size()) {
                    return std::nullopt;
                }
                const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
                const auto core = CorePoint(read.params, read.interior, floor);
                if (!core) {
                    return std::nullopt;
                }
                const glm::vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
                return WalkPoint{.position = ToWorld(shape->second, floor, core->position - half), .spread = 0.0F, .building = building->id, .floor = floor};
            };
            walk.hallFrom = hall(step.fromFloor);
            walk.hallTo = hall(step.toFloor);
            const InteriorRead& ground = replan.reads.at(replan.floorRead.at(0));
            const std::uint32_t upper = std::max(step.fromFloor, step.toFloor);
            const auto [past, added] = liftWays_.try_emplace({building->id.value, upper});
            if (added) {
                for (NavPoint at : LiftWayOut(ground.params, ground.interior, upper)) {
                    at.position -= glm::vec3{static_cast<float>(ground.params.lotWidth) * 0.5F, 0.0F,
                                             static_cast<float>(ground.params.lotDepth) * 0.5F};
                    past->second.push_back({.position = ToWorld(shape->second, 0, at.position),
                                            .spread = 0.0F,
                                            .building = building->id,
                                            .floor = 0});
                }
            }
            walk.past = past->second;
        }
        return walk;
    };
    const bool inHall = alights && current - steps.data() < 2;
    // Across the square, life size like those who sit there.
    // REQ-311
    const bool onSquare = current->kind == sim::StepKind::Indoors && squarePlan_.room.IsValid() && current->room == squarePlan_.room;
    const route_detail::RouteWalks walks{.outWay = outWay,
                                         .inWay = inWay,
                                         .streets = streets,
                                         .car = car,
                                         .elevators = elevators,
                                         .alight = alight,
                                         .hall = hall};
    const auto lay = [&] {
        const route_detail::RouteWalks walks{.outWay = outWay,
                                             .inWay = inWay,
                                             .streets = streets,
                                             .car = car,
                                             .elevators = elevators,
                                             .alight = alight,
                                             .hall = hall};
        walk_.clear();
        for (std::size_t step = span.first; step <= span.last; ++step) {
            for (const WalkPoint& point : route_detail::StepPoints(city_, steps, robot, walks, step)) {
                route_detail::PushPoint(walk_, point);
            }
        }
    };
    std::optional<KeptLift> lift;
    std::size_t ordinal = 0;
    const auto build = [&] {
        // The plans of every building on the way first: making one drops the ways
        // read off the old one, which are borrowed below.
        // REQ-340
        for (const sim::EntityId room : {robot.location, robot.destination}) {
            const auto ref = rooms_.Find(room);
            if (ref && ref->room->kind != sim::RoomKind::Square && shapes_.contains(ref->building->id.value)) {
                ReplanOf(*ref->building);
            }
        }
        for (const sim::RouteStep& step : steps) {
            const sim::Building* building = step.kind == sim::StepKind::Elevator ? city_.FindBuilding(step.building) : nullptr;
            if (building != nullptr && shapes_.contains(building->id.value)) {
                ReplanOf(*building);
            }
        }
        // The ways out of the room the robot left and of the one it is going to,
        // each from the spot it takes there: the same ways the open floor draws,
        // planned once and cached.
        if (const RoomWays* ways = WaysOf(robot.location)) {
            out = {.room = robot.location, .count = ways->fromSpot.size(), .staffSpots = ways->staffSpots, .home = ways->home, .known = true};
            out.spot = spotOf(out, robot.departedAt);
            const std::size_t spot = out.spot;
            outWay = ways->fromSpot.empty() ? std::span<const WalkPoint>{ways->fromDoor}
                                            : std::span<const WalkPoint>{ways->fromSpot[spot]};
        }
        // One who leaves the square from among the crowd starts there.
        // REQ-313
        if (const auto* way = crowd) {
            const glm::vec3 middle = SquareMiddle();
            for (const glm::vec3& point : *way) {
                fromCrowd.push_back({.position = middle + (point * kS), .spread = 0.0F, .building = {}, .floor = 0});
            }
            outWay = fromCrowd;
        }
        if (const RoomWays* ways = WaysOf(robot.destination)) {
            in = {.room = robot.destination, .count = ways->fromSpot.size(), .staffSpots = ways->staffSpots, .home = ways->home, .known = true};
            in.spot = spotOf(in, robot.arrivesAt);
            const std::size_t spot = in.spot;
            inWay = ways->fromSpot.empty() ? std::span<const WalkPoint>{ways->fromDoor}
                                           : std::span<const WalkPoint>{ways->fromSpot[spot]};
        }
        // One street way per Street step, in the route's order: the intersections
        // walked between the step's two nodes, borrowed from the per-node-pair cache
        // the view keeps for the whole city.
        for (const sim::RouteStep& step : steps) {
            if (step.kind == sim::StepKind::Street) {
                streets.push_back(NodesBetween(step.fromNode, step.toNode));
            }
        }
        // The car of the ride the robot is on: the last ride of the route whose
        // start this minute has reached, posed as the view draws its train.
        for (const sim::RouteStep& step : steps) {
            if (step.kind == sim::StepKind::Ride && step.starts <= renderTick &&
                step.line < metro_.Lines().size()) {
                const TrainPose& pose = pace_.Train(step.line, step.run, renderTick, [&] {
                    return TrainPoseOf(metro_.TrainAt(step.line, metro_.TrainOfRun(step.line, step.run), renderTick));
                });
                car = route_detail::BookedCar(step.car, pose);
            }
        }
        // Off an intercity train and through the station's hall.
        // REQ-310
        const sim::RouteStep& first = steps.front();
        if (alights) {
            const auto toWorld = [&](const std::vector<glm::vec3>& points, Walk& way) {
                for (const glm::vec3& point : points) {
                    way.push_back({.position = station->second.center + (point * kS), .spread = 0.0F, .building = {}, .floor = 0});
                }
            };
            toWorld(AlightWay(first.platform, first.car, first.place, first.alightDoor), alight);
            toWorld(HallWay(first.platform, first.place), hall);
        }
        for (const sim::RouteStep& step : steps) {
            if (step.kind == sim::StepKind::Elevator) {
                elevators.push_back(walkOf(step));
            }
        }
        lay();
        for (std::size_t step = 0; step < index; ++step) {
            ordinal += steps[step].kind == sim::StepKind::Elevator ? 1U : 0U;
        }
        if (current->kind == sim::StepKind::Elevator && ordinal < elevators.size() && elevators[ordinal].valid) {
            const route_detail::ElevatorWalk& shaft = elevators[ordinal];
            lift = KeptLift{.door = shaft.doorFrom, .insideFrom = shaft.insideFrom, .insideTo = shaft.insideTo};
        }
    };
    if (entry != nullptr) {
        walk_ = entry->walk;
        lift = entry->lift;
    } else {
        build();
        if (keeps && !walk_.empty()) {
            KeptWay way{.route = steps, .step = index, .departs = robot.departedAt, .arrives = robot.arrivesAt, .out = out, .in = in, .walk = walk_, .lift = lift};
            for (const sim::EntityId room : {robot.location, robot.destination}) {
                if (const auto ref = rooms_.Find(room)) {
                    way.buildings.push_back(ref->building->id);
                }
            }
            for (const sim::RouteStep& step : steps) {
                if (step.kind == sim::StepKind::Elevator) {
                    way.buildings.push_back(step.building);
                }
            }
            stepWays_.Keep(robot.id, std::move(way));
        }
    }
    if (walk_.empty()) {
        return std::nullopt;
    }
    if (current->kind == sim::StepKind::Elevator) {
        // At the car's doors until they close, then up or down the shaft.
        if (lifts_ != nullptr && lift) {
            // REQ-349
            const LiftRide ride = LiftRideAt(*current, renderTick, *lifts_);
            if (renderTick < ride.opens) {
                // REQ-355
                const LiftApproach way = LiftApproachOf(*current, lifts_->rules);
                const auto toDoors = [&](const glm::vec3& doors) {
                    std::size_t at = 0;
                    while (at + 1 < walk_.size() && glm::distance(walk_[at].position, doors) > 1e-3F) {
                        ++at;
                    }
                    walk_.resize(at + 1);
                    return FollowWalk(robot, current->starts, way.there, renderTick, false);
                };
                auto own = toDoors(lift->door.position);
                if (own && renderTick >= way.settled) {
                    // Aside to its place before the doors. REQ-362
                    const glm::vec3 aside = LiftPlaceOf(robot.id.value, *current, lift->door.position) - lift->door.position;
                    const LiftStand stand = WaitingAt(own->position, own->position + aside, way.settled, renderTick, kLiftWalk);
                    if (glm::length(stand.direction) > 0.0F) {
                        own->position = stand.position;
                        own->direction = stand.direction;
                        own->speed = stand.speed;
                    }
                }
                if (current->car == 0 || renderTick >= way.settled) {
                    return own;
                }
                sim::RouteStep first = *current;
                first.car = 0;
                elevators[ordinal] = walkOf(first);
                lay();
                auto placed = toDoors(elevators[ordinal].doorFrom.position);
                if (!own || !placed || renderTick <= way.told) {
                    return placed;
                }
                const glm::vec3 over = own->position - placed->position;
                const double takes = way.settled - way.told;
                placed->position += over * static_cast<float>((renderTick - way.told) / takes);
                if (renderTick >= way.there && glm::length(over) > 1e-3F) {
                    placed->direction = glm::normalize(over);
                    placed->speed = glm::length(over) / static_cast<float>(takes);
                }
                return placed;
            }
            // In the car, or stepping into it: as high as it is.
            const double apart = static_cast<double>(current->toFloor) - static_cast<double>(current->fromFloor);
            const auto way = static_cast<float>(apart == 0.0 ? 0.0 : (ride.floor - current->fromFloor) / apart);
            const glm::vec3 inside = glm::mix(lift->insideFrom.position, lift->insideTo.position, way);
            glm::vec3 out = lift->door.position;
            // From its place, where it waited for one. REQ-362
            const double settled = LiftApproachOf(*current, lifts_->rules).settled;
            // Kept until it has got in, which is by the car's leaving.
            const bool keeps = ride.opens > settled && renderTick < current->boards;
            const glm::vec3 place = keeps ? LiftPlaceOf(robot.id.value, *current, out) : out;
            out.y = inside.y;
            const LiftStand step = SteppingIn(out, {place.x, inside.y, place.z}, inside, settled, ride.opens,
                                              std::max(ride.opens, current->boards), renderTick, kLiftWalk);
            return Placement{.position = step.position,
                             .direction = step.direction,
                             .building = current->building,
                             // The floor it is nearer to, as SubmitLifts draws the car.
                             .floor = static_cast<std::uint32_t>(std::lround(ride.floor)),
                             .speed = step.speed};
        }
    }
    double start = span.start;
    double end = span.end;
    if (current->kind == sim::StepKind::Ride && car) {
        // Boarding, riding at its place, or alighting (RideLegAt): never
        // walking between a platform and a car that has left it.
        const route_detail::RideLeg leg = route_detail::RideLegAt(
            *current, walk_, route_detail::PlaceAboardAt(current->place, *car), renderTick);
        walk_.erase(walk_.begin() + static_cast<std::ptrdiff_t>(leg.last + 1), walk_.end());
        walk_.erase(walk_.begin(), walk_.begin() + static_cast<std::ptrdiff_t>(leg.first));
        start = leg.start;
        end = leg.end;
    }
    if (current->kind == sim::StepKind::Alight) {
        // In its seat until the doors are open.
        start = std::min(start + sim::kIntercityDoorMinutes, end);
        if (renderTick < start) {
            auto waiting = FollowWalk(robot, start, end, start, true);
            if (waiting) {
                waiting->riding = true;
                waiting->seated = true;
                waiting->speed = 0.0F;
                waiting->direction = SeatAtPlatform(current->platform, current->car, current->place).facing;
            }
            return waiting;
        }
    }
    return FollowWalk(robot, start, end, renderTick, inHall || onSquare || current->kind == sim::StepKind::Ride);
}

}  // namespace mechapunk
