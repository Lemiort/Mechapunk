#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}
}  // namespace

// Stations sit at every second intersection, so every street node is a
// short walk from one.
TEST(Transit, StationsCoverTheCity) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    std::uint32_t size = 0;
    while ((size + 1) * (size + 1) <= city.nodes.size()) {
        ++size;
    }
    ASSERT_EQ(city.stations.size(), (size / 2) * (size / 2));
    std::set<std::uint32_t> nodes;
    std::set<std::string> names;
    for (const sim::Station& station : city.stations) {
        EXPECT_TRUE(nodes.insert(station.node.value).second);
        EXPECT_TRUE(names.insert(station.name).second);
    }
    sim::RoutePlanner routes(city);
    for (const sim::CityNode& node : city.nodes) {
        std::uint32_t nearest = UINT32_MAX;
        for (const sim::Station& station : city.stations) {
            nearest = std::min(nearest,
                               routes.DistanceMeters(node.id, station.node).value_or(UINT32_MAX));
        }
        // A block each way, plus a detour round a missing street.
        EXPECT_LE(nearest, 4U * 80U) << "node " << node.id.value;
    }
}

// The metro is taken only when it is faster than walking, never inside one
// building, and its parts add up to the whole trip.
TEST(Transit, TripsTakeTheMetroOnlyWhenFaster) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const auto& apartments = world.Rooms().RoomsOfKind(sim::RoomKind::Apartment);
    const auto& workspaces = world.Rooms().RoomsOfKind(sim::RoomKind::Workspace);
    std::uint32_t byMetro = 0;
    for (const sim::RoomRef& home : apartments) {
        for (const sim::RoomRef& work : workspaces) {
            const sim::Trip trip = world.PlanTrip(home.room->id, work.room->id);
            const sim::Trip walk = world.PlanTrip(home.room->id, work.room->id, false);
            EXPECT_FALSE(walk.metro);
            EXPECT_LE(trip.minutes, walk.minutes);
            if (trip.metro) {
                ++byMetro;
                EXPECT_LT(trip.minutes, walk.minutes);
                EXPECT_NE(trip.fromStation, trip.toStation);
                // The walk on can take no time when the station is at the door.
                EXPECT_LE(trip.minutesToStation + trip.minutesUnderground, trip.minutes);
            }
        }
        const sim::RoomRef& neighbour = apartments.front();
        if (neighbour.building == home.building) {
            EXPECT_FALSE(world.PlanTrip(home.room->id, neighbour.room->id).metro);
        }
    }
    EXPECT_GT(byMetro, 0U);
}

// Riders pay the fare and are underground between boarding and alighting;
// a robot that cannot spare the fare walks instead.
TEST(Transit, RidersPayAndBrokeRobotsWalk) {
    sim::World start = sim::World::Generate({.seed = 9, .robots = 2000});
    start.RunFor(60);  // Day 1, 01:00: everyone at home.
    sim::WorldState state = start.State();
    // Of the robots whose commute is fastest by metro, half keep their
    // credits and the other half have none.
    std::set<std::uint64_t> broke;
    std::set<std::uint64_t> commuters;
    for (sim::Robot& robot : state.robots) {
        if (!robot.workspace.IsValid() || robot.commuteAt == sim::kNoCommute ||
            !start.PlanTrip(robot.apartment, robot.workspace).metro) {
            continue;
        }
        commuters.insert(robot.id.value);
        if (commuters.size() % 2 == 0) {
            sim::SetCredits(state, robot, 0);
            robot.savings = 0;
            broke.insert(robot.id.value);
        }
    }
    ASSERT_GE(commuters.size(), 3U);
    sim::World world = Load(std::move(state));
    std::uint64_t paidRides = 0;
    std::uint64_t brokeRides = 0;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind != sim::EventKind::Departed || !event.metro) {
            return;
        }
        if (broke.contains(event.robot.value)) {
            ++brokeRides;
        } else {
            ++paidRides;
            EXPECT_EQ(event.credits, sim::kMetroFare);
        }
        const sim::Robot* robot = world.FindRobot(event.robot);
        ASSERT_NE(robot, nullptr);
        // The ride is in the steps the robot saved with the trip (step O3d
        // took the five ride fields away): it gets onto a train after reaching
        // its platform and off again no later than the minute it next acts.
        const auto span = sim::RideOf(robot->route);
        ASSERT_TRUE(span.has_value()) << robot->name;
        EXPECT_LT(span->boardsAt, span->alightsAt);
        EXPECT_LE(span->alightsAt, static_cast<double>(robot->nextActionAt));
    });
    // The first commute, before anyone has earned a wage.
    world.RunFor(12 * 60);
    EXPECT_GT(paidRides, 0U);
    EXPECT_EQ(brokeRides, 0U);
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// One trip time for a body (task L, step L7): healthy legs get today's
// minutes, slow legs stretch the minutes spent walking but not the ones
// underground, broken legs cannot walk far, and a robot with no legs crawls.
TEST(Transit, TravelMinutesForFollowTheLegs) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 300});
    const sim::BodySettings& settings = world.State().settings.body;
    bool walkedFar = false;
    bool rode = false;
    for (const sim::Robot& original : world.State().robots) {
        if (!original.workspace.IsValid()) {
            continue;
        }
        const sim::Trip trip = world.PlanTrip(original.apartment, original.workspace);
        const std::uint32_t walking = trip.minutes - trip.minutesUnderground;
        sim::Robot robot = original;
        EXPECT_EQ(world.TravelMinutesFor(robot, robot.apartment, robot.workspace), trip.minutes);

        sim::Part(robot.body, sim::BodyPart::Legs).condition =
            static_cast<std::int32_t>(settings.brokenLegsCondition);
        const std::uint32_t broken =
            world.TravelMinutesFor(robot, robot.apartment, robot.workspace);
        if (trip.metro) {
            rode = true;
            EXPECT_EQ(broken, 3 * walking + trip.minutesUnderground);
        } else if (walking > 10) {
            walkedFar = true;
            EXPECT_EQ(broken, sim::kCannotTravel);
        }

        sim::Part(robot.body, sim::BodyPart::Legs).lost = true;
        sim::Part(robot.body, sim::BodyPart::Legs).condition = 0;
        EXPECT_EQ(world.TravelMinutesFor(robot, robot.apartment, robot.workspace),
                  (walking * 5) + trip.minutesUnderground);
    }
    EXPECT_TRUE(walkedFar);
    EXPECT_TRUE(rode);
}

// Step O2: a route is today's trip cut into steps - the same arrival minute,
// steps that join up, a wait opening when the robot reaches the platform,
// and rides on the very legs `PlanTrip` chose.
TEST(Transit, PlanRouteCutsTodaysTrips) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 2000});
    std::vector<sim::EntityId> rooms;
    for (const sim::RoomKind kind : {sim::RoomKind::Apartment, sim::RoomKind::Workspace,
                                     sim::RoomKind::Bar, sim::RoomKind::Diner,
                                     sim::RoomKind::Shop, sim::RoomKind::Arcade}) {
        for (const sim::RoomRef& room : world.Rooms().RoomsOfKind(kind)) {
            rooms.push_back(room.room->id);
        }
    }
    ASSERT_FALSE(rooms.empty());
    const sim::Metro metro(world.State().city);
    const sim::Robot& robot = world.State().robots.front();
    const sim::Tick tick = world.State().tick;
    sim::Pcg32 random = sim::Pcg32::FromSeed(3, 1);
    std::uint32_t byMetro = 0;
    for (std::size_t n = 0; n < 2000; ++n) {
        const sim::EntityId from =
            rooms.at(random.UniformInt(0, static_cast<std::uint32_t>(rooms.size()) - 1));
        const sim::EntityId to =
            rooms.at(random.UniformInt(0, static_cast<std::uint32_t>(rooms.size()) - 1));
        sim::Trip plan = world.PlanTrip(from, to);
        plan = sim::ScaledForLegs(plan, sim::WalkFactorPercent(robot.body,
                                                               world.State().settings.body));
        const std::vector<sim::RouteStep> route = world.PlanRoute(robot, from, to);
        EXPECT_TRUE(sim::Continuous(route)) << "trip " << n;
        EXPECT_EQ(sim::ArrivalTick(route), tick + plan.minutes) << "trip " << n;
        std::vector<sim::RouteStep> rides;
        const sim::RouteStep* wait = nullptr;
        for (const sim::RouteStep& step : route) {
            if (step.kind == sim::StepKind::Ride) {
                rides.push_back(step);
            } else if (step.kind == sim::StepKind::Wait) {
                wait = &step;
            }
        }
        if (plan.metro) {
            ++byMetro;
            EXPECT_FALSE(rides.empty());
            ASSERT_NE(wait, nullptr);
            EXPECT_NEAR(wait->starts, static_cast<double>(tick + plan.minutesToStation), 1e-6);
            // The legs `PlanTrip` chose: the same stations, asked of the
            // timetable at the same ready minute it asked them.
            const sim::Trip raw = world.PlanTrip(from, to);
            const std::vector<sim::Leg> legs = metro.Route(
                raw.fromStation, raw.toStation,
                static_cast<double>(tick + raw.minutesToStation));
            ASSERT_EQ(legs.size(), rides.size()) << "trip " << n;
            for (std::size_t k = 0; k < legs.size(); ++k) {
                EXPECT_EQ(rides[k].line, legs[k].line) << "trip " << n;
                EXPECT_EQ(rides[k].run, legs[k].run) << "trip " << n;
                EXPECT_EQ(rides[k].fromStop, legs[k].fromStop) << "trip " << n;
                EXPECT_EQ(rides[k].toStop, legs[k].toStop) << "trip " << n;
            }
        } else {
            EXPECT_TRUE(rides.empty());
            EXPECT_EQ(wait, nullptr);
        }
    }
    EXPECT_GT(byMetro, 0U);
}

TEST(Transit, WalkFactorRisesLinearlyBetweenSlowAndBroken) {
    sim::BodySettings settings;
    sim::Body body;
    EXPECT_EQ(sim::WalkFactorPercent(body, settings), 100U);
    sim::Part(body, sim::BodyPart::Legs).condition = 500;
    EXPECT_EQ(sim::WalkFactorPercent(body, settings), 100U);
    sim::Part(body, sim::BodyPart::Legs).condition = 300;
    EXPECT_EQ(sim::WalkFactorPercent(body, settings), 200U);
    sim::Part(body, sim::BodyPart::Legs).condition = 100;
    EXPECT_EQ(sim::WalkFactorPercent(body, settings), 300U);
    sim::Part(body, sim::BodyPart::Legs).condition = 0;
    EXPECT_EQ(sim::WalkFactorPercent(body, settings), 300U);
    sim::Part(body, sim::BodyPart::Legs).lost = true;
    EXPECT_EQ(sim::WalkFactorPercent(body, settings), 500U);
}
