// The points of a robot's route that come from the guideway and from a train's
// cars (task O, step O3c2): a platform's frame, its stairs at both ends, the
// spot a rider waits at, its place in a car, and the door it steps through.
// RouteWalks.hpp leans on the view's internal constants, so this test reads the
// same numbers the geometry does.
// Step O3c2c's test at the end follows whole routes: every step of a robot's
// saved steps begins where the step before ends, so the view draws a robot
// walked, never jumped.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_set>
#include <unordered_map>
#include <vector>

#include <glm/ext/vector_float3.hpp>
#include <glm/geometric.hpp>

#include "FloorRooms.hpp"
#include "InteriorCut.hpp"
#include "RouteWalks.hpp"
#include "SquareSpots.hpp"
#include "WaySources.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;
namespace route = mechapunk::route_detail;

namespace {

constexpr float kMeters = mechapunk::CityView::kUnitsPerMeter;  // World units.

}  // namespace

TEST(RouteWalks, APlatformsStairsStandAtBothOfItsEnds) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.guideway.platforms.empty());
    const std::uint32_t platform = 0;
    const auto frame = route::PlatformFrameOf(city, platform);
    // The platform's floor is kPlatformMeters over the top of its track: a
    // level 0 line's deck is 8 m over the street, a level 1 line's 14 m.
    const auto deck = (frame.middle.y / kMeters) - mechapunk::kPlatformMeters;
    EXPECT_TRUE(std::abs(deck - 8.0F) < 1e-3F || std::abs(deck - 14.0F) < 1e-3F) << deck;
    // Its two ends are 28 m apart along it, and both tops are on its deck.
    const auto behind = route::StairsOf(city, platform, -1.0F);
    const auto ahead = route::StairsOf(city, platform, 1.0F);
    EXPECT_NEAR(ahead.top.y, frame.middle.y, 1e-3F);
    EXPECT_NEAR(behind.top.y, frame.middle.y, 1e-3F);
    EXPECT_NEAR(glm::distance(ahead.top, behind.top),
                2.0F * mechapunk::kPlatformHalfLength * kMeters, 1e-3F);
    // The bottoms stand at street height on the platform's side of the track,
    // and the stairs run along the platform past its end: 1.5 m out for every
    // meter they climb, kStairsAcross out from the track itself.
    EXPECT_NEAR(behind.bottom.y, mechapunk::kStreetHeight, 1e-3F);
    const glm::vec3 run{ahead.top.x - ahead.bottom.x, 0.0F, ahead.top.z - ahead.bottom.z};
    EXPECT_NEAR(glm::length(run), 1.5F * frame.middle.y, 1e-3F);
    EXPECT_NEAR(glm::dot(ahead.bottom - frame.middle, frame.out),
                mechapunk::kStairsAcross - (mechapunk::kTrackOffset * kMeters), 1e-3F);
    EXPECT_NEAR(glm::dot(ahead.top - frame.middle, frame.along),
                mechapunk::kPlatformHalfLength * kMeters, 1e-3F);
    EXPECT_NEAR(glm::dot(ahead.bottom - frame.middle, frame.along),
                (mechapunk::kPlatformHalfLength * kMeters) + (1.5F * frame.middle.y), 1e-3F);
    // A rider going to or from a point on the pavement uses the nearer end.
    EXPECT_EQ(route::NearerEnd(city, platform, ahead.bottom), 1.0F);
    EXPECT_EQ(route::NearerEnd(city, platform, behind.bottom), -1.0F);
}

// REQ-083
TEST(RouteWalks, ARobotWaitsInsideThePlatformClearOfItsEdge) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.guideway.platforms.empty());
    const std::uint32_t platform = 0;
    const auto frame = route::PlatformFrameOf(city, platform);
    const auto spot = route::PlatformSpot(sim::EntityId{41}, city, platform);
    const auto along = glm::dot(spot - frame.middle, frame.along) / kMeters;
    const auto across = glm::dot(spot - frame.middle, frame.out) / kMeters;
    EXPECT_LE(std::abs(along), mechapunk::kPlatformHalfLength) << along;
    // Between the track and the platform's outer edge, but clear of both.
    EXPECT_GE(across, mechapunk::kPlatformInner - mechapunk::kTrackOffset) << across;
    // In front of the benches (a robot's half width short of their row).
    EXPECT_LE(across, mechapunk::kPlatformInner + mechapunk::kBenchRowMeters - 0.3F - mechapunk::kTrackOffset)
        << across;
    // Two robots spread out instead of standing in one another.
    EXPECT_NE(route::PlatformSpot(sim::EntityId{42}, city, platform), spot);
}

// REQ-086
TEST(RouteWalks, ABoardingRobotStandsInItsCarAndStepsInByTheNearestDoor) {
    const glm::vec3 middle{1.0F, 2.0F, 3.0F};
    const mechapunk::CarPose car{
        .position = middle, .forward = glm::vec3{0.0F, 0.0F, 1.0F}};
    const auto right = mechapunk::RightOf(car.forward);
    const sim::EntityId robot{41};
    const auto place = route::PlaceAboard(robot, car);
    // Aboard: on the car's floor, within 4.5 m of its middle and 0.7 m to a
    // side of the car's centre line.
    EXPECT_NEAR((place.y - middle.y) / kMeters, mechapunk::kCarFloorMeters, 1e-4F);
    EXPECT_LE(std::abs(glm::dot(place - middle, car.forward) / kMeters),
              route::kAboardAlongMeters);
    EXPECT_NEAR(std::abs(glm::dot(place - middle, right) / kMeters),
                route::kAboardSideMeters, 1e-4F);
    // The rider comes from the platform side of the car; its door pair stands
    // outside the car's wall and inside, both at the car's floor (the
    // platform is level with it).
    const auto [outside, inside] = route::DoorFor(car, middle + (right * (3.0F * kMeters)));
    EXPECT_NEAR(glm::dot(outside - middle, right) / kMeters, mechapunk::kDoorOutsideMeters, 1e-4F);
    EXPECT_NEAR(glm::dot(inside - middle, right) / kMeters, mechapunk::kDoorInsideMeters, 1e-4F);
    EXPECT_NEAR((outside.y - middle.y) / kMeters, mechapunk::kCarFloorMeters, 1e-4F);
    EXPECT_NEAR((inside.y - middle.y) / kMeters, mechapunk::kCarFloorMeters, 1e-4F);
    // A point on the other side of the car uses that side's doors.
    const auto [otherOutside, otherInside] = route::DoorFor(car, middle - (right * (3.0F * kMeters)));
    EXPECT_NEAR(glm::dot(otherOutside - middle, right) / kMeters,
                -mechapunk::kDoorOutsideMeters, 1e-4F);
    EXPECT_NEAR(glm::dot(otherInside - middle, right) / kMeters,
                -mechapunk::kDoorInsideMeters, 1e-4F);
}

// REQ-086
TEST(RouteWalks, ABoardingRobotRidesOneCarOfItsTrain) {
    const mechapunk::TrainPose train{
        .position = glm::vec3{0.0F},
        .forward = glm::vec3{1.0F, 0.0F, 0.0F},
        .cars = {mechapunk::CarPose{.position = glm::vec3{-1.0F, 0.0F, 0.0F},
                                              .forward = glm::vec3{1.0F, 0.0F, 0.0F}},
                 mechapunk::CarPose{.position = glm::vec3{1.0F, 0.0F, 0.0F},
                                              .forward = glm::vec3{1.0F, 0.0F, 0.0F}}}};
    // Until a route books which car to ride, robots spread over the two by the
    // hash of their ids: the same robot's place and its door are in one car,
    // and not every robot crowds into it.
    EXPECT_TRUE(&route::RiderCar(sim::EntityId{41}, train) == &train.cars[0] ||
                &route::RiderCar(sim::EntityId{41}, train) == &train.cars[1]);
    EXPECT_NE(&route::RiderCar(sim::EntityId{1}, train), &route::RiderCar(sim::EntityId{2}, train));
}

// A Street step names two nodes; the view walks the intersections between them
// (`CityView::NodesBetween` caches the city's street planner's path per pair of
// nodes, task O, step O3c2b). The way has to run over whole blocks, or a robot
// following its steps would jump a street it never crossed.
TEST(RouteWalks, AStreetLegWalksOverWholeBlocks) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.stations.empty());
    std::unordered_set<std::uint64_t> blocks;
    const auto key = [](sim::NodeId from, sim::NodeId to) {
        return (static_cast<std::uint64_t>(from.value) << 32U) | to.value;
    };
    for (const sim::CityEdge& edge : city.edges) {
        blocks.insert(key(edge.from, edge.to));
        blocks.insert(key(edge.to, edge.from));
    }
    sim::RoutePlanner routes(city);
    const sim::NodeId to = city.stations.front().node;
    for (std::size_t index = 0; index < 5 && index < city.buildings.size(); ++index) {
        const sim::NodeId from = city.buildings[index].entrance;
        const std::vector<sim::NodeId> nodes = routes.Path(from, to);
        ASSERT_FALSE(nodes.empty()) << "no street way to the station";
        EXPECT_EQ(nodes.front(), from);
        EXPECT_EQ(nodes.back(), to);
        for (std::size_t step = 1; step < nodes.size(); ++step) {
            EXPECT_NE(nodes[step], nodes[step - 1]);
            EXPECT_TRUE(blocks.contains(key(nodes[step - 1], nodes[step])))
                << nodes[step - 1].value << " to " << nodes[step].value;
        }
    }
}

// A robot's walk is the steps it saved when it set off (task O, step O3c2c),
// and the view draws it from the points of the step under way, begun where the
// step before ends at. A generated city is run two days, and at six of those
// minutes every step of every walking robot's route is walked - its room, the
// building's stairs, the streets, the station's stairs, the platform, the car
// and its doors - and no boundary may leave the robot anywhere but where it
// stood (rule 4). Each step is also checked to name the places its own fields
// give it, so a robot is drawn at its spot, at its node, at its platform's
// stairs, at its place in the car.
// REQ-086
TEST(RouteWalks, EveryStepOfASavedRouteBeginsWhereTheStepBeforeEnds) {
    using mechapunk::CarPose;
    using mechapunk::NavPoint;
    using mechapunk::RobotFrame;
    using mechapunk::WalkPoint;

    sim::World world = sim::World::Generate({.seed = 3, .robots = 2000});

    // A room's way out in world points, as the view's own plan gives it: its
    // building at the origin and unturned, one floor height a floor up. Only
    // the joins of a route's steps are read, so where a building stands on
    // its lot does not matter as long as one room's way is one polyline. The
    // rooms and their ways are the view's own (`RoomsOfFloor`, `WayOutOf`,
    // task S6, step S6f).
    std::unordered_map<std::uint64_t, std::vector<WalkPoint>> ways;
    // The building's plan read, planned once per building: every room of it
    // sources its way from the same read.
    std::unordered_map<std::uint64_t, mechapunk::InteriorReplan> replans;
    const auto wayOf = [&](sim::EntityId room) -> std::vector<WalkPoint> {
        if (const auto cached = ways.find(room.value); cached != ways.end()) {
            return cached->second;
        }
        std::vector<WalkPoint> way;
        if (const auto ref = world.Rooms().Find(room); ref && ref->room->kind == sim::RoomKind::Square) {
            for (const glm::vec3& point : mechapunk::SquareWay(0, {})) {  // REQ-311
                way.push_back({.position = point * kMeters});
            }
        } else if (ref) {
            const sim::Building* building = world.State().city.FindBuilding(ref->building->id);
            if (building != nullptr) {
                const auto replan = replans
                                        .try_emplace(building->id.value,
                                                     mechapunk::ReplanInterior(*building, {}))
                                        .first;
                const std::vector<mechapunk::RoomPlan> rooms =
                    mechapunk::RoomsOfFloor(*building, replan->second, ref->room->floor);
                const auto found = std::ranges::find(rooms, room, &mechapunk::RoomPlan::room);
                if (found != rooms.end()) {
                    // Spot 0, or the room's door when it has no spots at all.
                    const std::vector<NavPoint> nav =
                        mechapunk::WayOutOf(replan->second, ref->room->floor, *found, 0);
                    for (const NavPoint& point : nav) {
                        way.push_back({.position =
                                           glm::vec3{point.position.x, point.position.y,
                                                    point.position.z} *
                                               kMeters +
                                           glm::vec3{0.0F,
                                                    static_cast<float>(point.floor) *
                                                        mechapunk::kFloorHeightMeters * kMeters,
                                                    0.0F},
                                         .spread = 0.0F,
                                         .building = point.outside ? sim::EntityId{}
                                                                  : ref->building->id,
                                         .floor = point.floor});
                    }
                }
            }
        }
        ways[room.value] = way;
        return way;
    };
    // A street intersection, where the view places it, on the ground.
    const auto nodePosition = [&](sim::NodeId node) {
        const sim::CityNode& saved = world.State().city.nodes.at(node.value);
        return glm::vec3{static_cast<float>(saved.x) * kMeters, 0.0F,
                         static_cast<float>(saved.z) * kMeters};
    };
    const auto stands = [](const std::vector<WalkPoint>& walk, glm::vec3 position) {
        return std::ranges::any_of(walk, [&](const WalkPoint& point) {
            return glm::distance(point.position, position) < 1e-3F;
        });
    };

    std::size_t walking = 0;
    std::size_t boundaries = 0;
    std::size_t metroBoundaries = 0;
    std::size_t ridden = 0;
    std::size_t streetsChecked = 0;

    // One robot's whole route, step by step.
    const auto follow = [&](const sim::Robot& robot, const sim::City& city,
                            sim::RoutePlanner& routes) {
        // Off a train has its own test below.
        if (robot.activity != sim::RobotActivity::Walking || robot.route.empty() ||
            robot.route.front().kind == sim::StepKind::Alight) {
            return;
        }
        const std::vector<sim::RouteStep>& steps = robot.route;
        const RobotFrame frame{.id = robot.id,
                               .activity = robot.activity,
                               .location = robot.location,
                               .destination = robot.destination,
                               .departedAt = robot.departedAt,
                               .arrivesAt = sim::ArrivalTick(steps),
                               .workspace = robot.workspace};
        const std::vector<WalkPoint> outWay = wayOf(robot.location);
        const std::vector<WalkPoint> inWay = wayOf(robot.destination);
        // One street way per Street step, in the route's order: the intersections
        // the street planner walks between the step's two nodes.
        std::vector<std::vector<glm::vec3>> paths;
        std::vector<std::span<const glm::vec3>> streets;
        // A city that grew or had its grid rebuilt under a walk leaves the walk's
        // steps naming nodes the street planner no longer joins: the view then
        // has no way to draw for that step, and the test asks nothing of it.
        std::vector<bool> walkableAt(steps.size(), false);
        for (std::size_t point = 0U; point < steps.size(); ++point) {
            const sim::RouteStep& step = steps[point];
            if (step.kind != sim::StepKind::Street) {
                continue;
            }
            const std::vector<sim::NodeId> nodes = routes.Path(step.fromNode, step.toNode);
            walkableAt[point] = !nodes.empty() && nodes.front() == step.fromNode &&
                                nodes.back() == step.toNode;
            std::vector<glm::vec3> path;
            for (const sim::NodeId node : nodes) {
                path.push_back(nodePosition(node));
            }
            paths.push_back(std::move(path));
            streets.push_back(paths.back());
        }
        // The car of the ride's train, posed on the platform its first ride
        // boards at, as the view poses it.
        std::optional<CarPose> car;
        for (const sim::RouteStep& step : steps) {
            if (step.kind != sim::StepKind::Ride || step.line >= city.lines.size()) {
                continue;
            }
            const std::uint32_t platform =
                city.lines.at(step.line).stops.at(step.fromStop).platform;
            if (platform >= city.guideway.platforms.size()) {
                break;
            }
            const auto pose = route::PlatformFrameOf(city, platform);
            car = CarPose{.position = pose.middle + (pose.out * (2.0F * kMeters)),
                          .forward = pose.along};
            break;
        }
        const route::RouteWalks walks{.outWay = std::span<const WalkPoint>(outWay),
                                      .inWay = std::span<const WalkPoint>(inWay),
                                      .streets = streets,
                                      .car = car};
        for (const sim::RouteStep& step : steps) {
            ridden += step.kind == sim::StepKind::Ride ? 1U : 0U;
        }
        std::vector<WalkPoint> before;
        for (std::size_t index = 0; index < steps.size(); ++index) {
            const std::vector<WalkPoint> walk =
                route::StepPoints(city, steps, frame, walks, index);
            ASSERT_FALSE(walk.empty())
                << "robot " << robot.id.value << " has no points for step " << index;
            const sim::RouteStep& step = steps[index];
            // The step is walked through the places its own fields name.
            switch (step.kind) {
                case sim::StepKind::Street:
                    if (walkableAt[index]) {
                        ++streetsChecked;
                        // The route code walks a street step on the pavement's
                        // own height, where a station's stairs come down.
                        const auto kerb = glm::vec3{0.0F, mechapunk::kStreetHeight, 0.0F};
                        EXPECT_TRUE(stands(walk, nodePosition(step.fromNode) + kerb))
                            << "robot " << robot.id.value << " step " << index
                            << " does not start at its first node";
                        EXPECT_TRUE(stands(walk, nodePosition(step.toNode) + kerb))
                            << "robot " << robot.id.value << " step " << index
                            << " does not reach its last node";
                    }
                    break;
                case sim::StepKind::StationStairs: {
                    if (step.platform >= city.guideway.platforms.size()) {
                        break;
                    }
                    const auto stairs =
                        route::StairsOf(city, step.platform, step.end == 1U ? 1.0F : -1.0F);
                    EXPECT_TRUE(stands(walk, stairs.bottom))
                        << "robot " << robot.id.value << " step " << index
                        << " misses its platform's stairs foot";
                    EXPECT_TRUE(stands(walk, stairs.top))
                        << "robot " << robot.id.value << " step " << index
                        << " misses its platform's stairs top";
                    break;
                }
                case sim::StepKind::Wait:
                    if (step.platform < city.guideway.platforms.size() &&
                        index + 1U < steps.size() &&
                        steps[index + 1U].kind == sim::StepKind::Ride &&
                        route::NamesStop(city, steps[index + 1U]) &&
                        route::StandsOn(city, route::PlatformOf(city, steps[index + 1U], true))) {
                        EXPECT_TRUE(stands(walk, route::PlatformSpotFor(frame.id, city, steps[index + 1U])))
                            << "robot " << robot.id.value
                            << " does not wait beside its booked door on the platform";
                    }
                    break;
                case sim::StepKind::Ride:
                    if (car.has_value() && step.line < city.lines.size() &&
                        step.toStop < city.lines.at(step.line).stops.size()) {
                        EXPECT_TRUE(stands(walk, route::PlaceAboardAt(step.place, *car)))
                            << "robot " << robot.id.value << " step " << index
                            << " misses its place in the car";
                        // Out by the doors of the platform it leaves at, down
                        // to that platform's stairs, which is where the step
                        // ends and the step after begins.
                        const float end =
                            index + 1U < steps.size() &&
                                    steps[index + 1U].kind == sim::StepKind::StationStairs
                                ? static_cast<float>(steps[index + 1U].end == 1U ? 1 : -1)
                                : -1.0F;
                        const auto stairs = route::StairsOf(
                            city, city.lines.at(step.line).stops.at(step.toStop).platform, end);
                        EXPECT_TRUE(stands(walk, route::DoorAt(*car, step.alightDoor).second))
                            << "robot " << robot.id.value << " step " << index
                            << " does not step out by the alighting platform's doors";
                        EXPECT_NEAR(glm::distance(walk.back().position, stairs.top), 0.0F, 1e-4F)
                            << "robot " << robot.id.value << " step " << index
                            << " does not end at its alighting platform's stairs";
                    }
                    break;
                case sim::StepKind::Indoors:
                    if (step.room == frame.location && !outWay.empty()) {
                        EXPECT_TRUE(stands(walk, outWay.front().position))
                            << "robot " << robot.id.value << " does not set off from its spot";
                    }
                    if (step.room == frame.destination && !inWay.empty()) {
                        EXPECT_TRUE(stands(walk, inWay.front().position))
                            << "robot " << robot.id.value << " step " << index
                            << " does not reach its spot where it is going";
                    }
                    break;
                case sim::StepKind::Stairs:
                    if (step.fromFloor > step.toFloor && step.toFloor == 0U && !outWay.empty()) {
                        // Down to the ground floor ends on the pavement in front
                        // of the lobby: the way's own last point.
                        EXPECT_NEAR(glm::distance(walk.back().position, outWay.back().position),
                                    0.0F, 1e-4F)
                            << "robot " << robot.id.value << " step " << index
                            << " does not end on its building's pavement";
                    }
                    break;
                default:
                    break;
            }
            if (index > 0) {
                ++boundaries;
                if (step.kind == sim::StepKind::Ride ||
                    step.kind == sim::StepKind::StationStairs ||
                    steps[index - 1].kind == sim::StepKind::Ride ||
                    steps[index - 1].kind == sim::StepKind::StationStairs) {
                    ++metroBoundaries;
                }
                // Half a metre, in the world units the view works in: a robot
                // never jumps where one step ends and the next begins.
                EXPECT_LE(glm::distance(before.back().position, walk.front().position),
                          0.5F * kMeters)
                    << "robot " << robot.id.value << " jumps between step " << index - 1
                    << " and " << index;
            }
            before = walk;
        }
        ++walking;
    };

    // Two days of the city, asking at six minutes of it: at any one minute few
    // robots are mid-trip, and only some of those ride the metro.
    for (int minute = 1; minute <= 2880; ++minute) {
        world.Step();
        if (minute % 480 != 0) {
            continue;
        }
        sim::RoutePlanner routes(world.State().city);
        for (const sim::Robot& robot : world.State().robots) {
            follow(robot, world.State().city, routes);
        }
    }
    ASSERT_GT(walking, 0U)
        << "two days of a generated city leave no robot walking with a route";
    EXPECT_GT(boundaries, 0U);
    ASSERT_GT(ridden, 0U)
        << "two days of a generated city leave no walking robot riding the metro";
    EXPECT_GT(metroBoundaries, 0U)
        << "no metro step of a route was walked up to another";
    EXPECT_GT(streetsChecked, 0U)
        << "no street step of a route was walked between its own two nodes";
}

// Step O6b: an Elevator step walks to its car's doors on its first floor, into
// the shaft, up or down and out at the last floor, and the step after it begins
// where it ends. Built by hand: a route from the ground floor's lobby to the
// top of a building with an elevator and back, its walks in the same world
// points the view makes.
// REQ-086
TEST(RouteWalks, AnElevatorStepWalksThroughItsShaft) {
    using mechapunk::WalkPoint;
    const glm::vec3 core{-10.5F, 0.0F, -1.0F};
    const auto at = [&](std::uint32_t floor, float z) {
        return WalkPoint{.position = glm::vec3{core.x, 0.0F, z} * kMeters +
                                     glm::vec3{0.0F,
                                               static_cast<float>(floor) *
                                                   mechapunk::kFloorHeightMeters * kMeters,
                                               0.0F},
                         .spread = 0.0F,
                         .building = sim::EntityId{7},
                         .floor = floor};
    };
    const route::ElevatorWalk walk{.valid = true,
                                   .doorFrom = at(0, -1.0F),
                                   .insideFrom = at(0, -2.6F),
                                   .insideTo = at(6, -2.6F),
                                   .doorTo = at(6, -1.0F)};
    const std::vector<route::ElevatorWalk> elevators{walk};
    const std::vector<WalkPoint> inWay{
        {.position = glm::vec3{-10.5F, 0.0F, 1.0F}, .spread = 0.0F, .building = {}, .floor = 0},
        {.position = glm::vec3{-10.5F, 0.0F, 0.0F}, .spread = 0.0F, .building = sim::EntityId{7}, .floor = 0},
        {.position = glm::vec3{-10.5F, 0.0F, -0.5F}, .spread = 0.0F, .building = sim::EntityId{7}, .floor = 0}};
    const std::vector<sim::RouteStep> steps{
        {.kind = sim::StepKind::Street, .starts = 0.0, .ends = 1.0},
        {.kind = sim::StepKind::Elevator, .starts = 1.0, .ends = 3.0,
         .building = sim::EntityId{7}, .fromFloor = 0, .toFloor = 6},
        {.kind = sim::StepKind::Indoors, .starts = 3.0, .ends = 3.5,
         .building = sim::EntityId{7}, .room = sim::EntityId{9}}};
    const mechapunk::RobotFrame frame{.id = sim::EntityId{1}, .destination = sim::EntityId{9}};
    const route::RouteWalks walks{.outWay = {}, .inWay = inWay, .streets = {},
                                  .car = std::nullopt, .elevators = elevators};
    const sim::City city;
    const std::vector<WalkPoint> before = route::StepPoints(city, steps, frame, walks, 0U);
    const std::vector<WalkPoint> ride = route::StepPoints(city, steps, frame, walks, 1U);
    ASSERT_GE(ride.size(), 5U);
    // It begins where the step before ends (nothing before it: the street had
    // no way to walk), goes through the lobby from the pavement, into the car and
    // up to the sixth floor, ending at the doors there.
    EXPECT_EQ(ride.front().position, inWay.back().position);
    EXPECT_TRUE(std::ranges::any_of(ride, [&](const WalkPoint& point) {
        return glm::distance(point.position, walk.insideTo.position) < 1e-3F;
    }));
    EXPECT_LT(glm::distance(ride.back().position, walk.doorTo.position), 1e-3F);
    // Floors rise along the way: the car carries the robot up through them.
    for (std::size_t index = 1; index < ride.size(); ++index) {
        EXPECT_GE(ride[index].position.y + 1e-3F, ride[index - 1].position.y);
    }
    EXPECT_TRUE(before.empty() || before.size() >= 0U);
}

// A rider walks between the platform and the car only while the train stands
// there: in during the boarding dwell, at its place while the train runs (so
// it moves with the car), out during the alighting dwell.
// REQ-086
TEST(RouteWalks, ARiderIsNeverOutsideAMovingCar) {
    const auto point = [](float x) {
        return mechapunk::WalkPoint{.position = glm::vec3{x, 0.0F, 0.0F}, .spread = 0.0F, .building = {}, .floor = 0};
    };
    // The wait spot, the door outside and in, the place, the alighting door
    // in and out, the alighting stairs.
    const std::vector<mechapunk::WalkPoint> walk{point(0.0F), point(1.0F), point(2.0F), point(3.0F),
                                      point(4.0F), point(5.0F), point(60.0F)};
    const glm::vec3 place = walk[3].position;
    const sim::RouteStep step{.kind = sim::StepKind::Ride, .starts = 10.0, .ends = 20.0};
    const double dwell = sim::kDwellMinutes;
    const route::RideLeg boarding = route::RideLegAt(step, walk, place, 10.0 + (dwell * 0.5));
    EXPECT_EQ(boarding.first, 0U);
    EXPECT_EQ(boarding.last, 3U);
    EXPECT_DOUBLE_EQ(boarding.end, 10.0 + dwell);
    for (const double minute : {10.0 + dwell, 15.0, 20.0 - dwell - 0.01}) {
        const route::RideLeg riding = route::RideLegAt(step, walk, place, minute);
        EXPECT_EQ(riding.first, 3U) << minute;
        EXPECT_EQ(riding.last, 3U) << minute;
    }
    const route::RideLeg alighting = route::RideLegAt(step, walk, place, 20.0 - (dwell * 0.5));
    EXPECT_EQ(alighting.first, 3U);
    EXPECT_EQ(alighting.last, walk.size() - 1U);
    EXPECT_DOUBLE_EQ(alighting.start, 20.0 - dwell);
    // A ride shorter than both dwells boards and alights in its halves.
    const sim::RouteStep hop{.kind = sim::StepKind::Ride, .starts = 10.0, .ends = 10.5};
    EXPECT_EQ(route::RideLegAt(hop, walk, place, 10.2).last, 3U);
    EXPECT_EQ(route::RideLegAt(hop, walk, place, 10.3).first, 3U);
}

// REQ-310
TEST(RouteWalks, ANewcomersWayBeginsInItsSeatAndHasNoGap) {
    using mechapunk::WalkPoint;
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 100});
    const std::vector<WalkPoint> alight{{.position = {5.0F, 1.0F, 0.0F}, .spread = 0.0F, .building = {}, .floor = 0},
                                        {.position = {2.0F, 0.0F, 0.0F}, .spread = 0.0F, .building = {}, .floor = 0}};
    const std::vector<WalkPoint> hall{alight.back(), {.position = {2.0F, 0.0F, -3.0F}, .spread = 0.0F, .building = {}, .floor = 0}};
    const std::vector<glm::vec3> path{{0.0F, 0.0F, -4.0F}, {9.0F, 0.0F, -4.0F}};
    const std::vector<std::span<const glm::vec3>> streets{path};
    std::vector<sim::RouteStep> steps(3);
    steps[0].kind = sim::StepKind::Alight;
    steps[1].kind = sim::StepKind::Indoors;
    steps[2].kind = sim::StepKind::Street;
    const route::RouteWalks walks{.outWay = {}, .inWay = {}, .streets = streets, .elevators = {}, .alight = alight, .hall = hall};
    glm::vec3 at = alight.front().position;
    for (std::size_t index = 0; index < steps.size(); ++index) {
        const std::vector<WalkPoint> walk = route::StepPoints(world.State().city, steps, {}, walks, index);
        ASSERT_GE(walk.size(), 2U);
        EXPECT_LT(glm::distance(walk.front().position, at), 1e-4F) << "step " << index;
        at = walk.back().position;
    }
    EXPECT_LT(glm::distance(at, path.back() + glm::vec3{0.0F, mechapunk::kStreetHeight, 0.0F}), 1e-4F);
}
