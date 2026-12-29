#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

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

// Trips between a few hundred pairs of rooms, as the world plans them now.
std::vector<sim::Trip> SomeTrips(sim::World& world) {
    const auto& homes = world.Rooms().RoomsOfKind(sim::RoomKind::Apartment);
    const auto& works = world.Rooms().RoomsOfKind(sim::RoomKind::Workspace);
    std::vector<sim::Trip> trips;
    for (std::size_t n = 0; n != 400; ++n) {
        const sim::EntityId home = homes[(n * 37) % homes.size()].room->id;
        const sim::EntityId work = works[(n * 101) % works.size()].room->id;
        trips.push_back(world.PlanTrip(home, work));
        trips.push_back(world.PlanTrip(work, home));
    }
    return trips;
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
    // One at every second crossing, and one more where the line below the centre
    // would have none beyond the interchange to the west. REQ-314
    ASSERT_EQ(city.stations.size(), ((size / 2) * (size / 2)) + 1);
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
        // A block each way, plus a detour round a missing street: four blocks
        // of the grid, at most blockMaxMeters each (task X2).
        EXPECT_LE(nearest, 4U * sim::CityParams{}.blockMaxMeters)
            << "node " << node.id.value;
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
    // The robots whose commute is fastest by metro, read at the generated
    // midnight while the last trains still run: `PlanTrip` plans for the
    // world's minute, and at 01:00 no train runs, so a compact town walks
    // everywhere then. A ride that wins at midnight wins in the morning too.
    std::set<std::uint64_t> riders;
    for (const sim::Robot& robot : start.State().robots) {
        if (robot.workspace.IsValid() && robot.commuteAt != sim::kNoCommute &&
            start.PlanTrip(robot.apartment, robot.workspace).metro) {
            riders.insert(robot.id.value);
        }
    }
    start.RunFor(60);  // Day 1, 01:00: everyone at home.
    sim::WorldState state = start.State();
    // Of them, half keep their credits and the other half have none.
    std::set<std::uint64_t> broke;
    std::set<std::uint64_t> commuters;
    for (sim::Robot& robot : state.robots) {
        if (!riders.contains(robot.id.value)) {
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
        if (event.kind != sim::EventKind::Departed && event.credits > 0) {
            broke.erase(event.robot.value);  // Paid for a short shift: not broke any more.
        }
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

// Steps O2 and O5: a route is the trip cut into steps that join up, with a wait
// opening when the robot reaches the platform and rides on the very legs the
// timetable gives from that minute. Its arrival is its own, never before the
// next minute.
// REQ-079
TEST(Transit, PlanRouteCutsTrips) {
    sim::World world = sim::World::Generate({.seed = 9, .robots = 2000});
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
    sim::Pcg32 random = sim::Pcg32::FromSeed(9, 1);
    std::uint32_t byMetro = 0;
    for (std::size_t n = 0; n < 2000; ++n) {
        const sim::EntityId from =
            rooms.at(random.UniformInt(0, static_cast<std::uint32_t>(rooms.size()) - 1));
        const sim::EntityId to =
            rooms.at(random.UniformInt(0, static_cast<std::uint32_t>(rooms.size()) - 1));
        const sim::Trip plan = world.PlanTrip(from, to);
        const std::vector<sim::RouteStep> route = world.PlanRoute(robot, from, to);
        // Given back at once, as navigation tests do: left booked, cars fill.
        world.ReleaseRoute(route);
        EXPECT_TRUE(sim::Continuous(route)) << "trip " << n;
        EXPECT_GT(sim::ArrivalTick(route), tick) << "trip " << n;
        std::vector<sim::RouteStep> rides;
        const sim::RouteStep* wait = nullptr;
        for (const sim::RouteStep& step : route) {
            if (step.kind == sim::StepKind::Ride) {
                rides.push_back(step);
            } else if (step.kind == sim::StepKind::Wait) {
                wait = &step;
            }
        }
        if (rides.empty()) {
            EXPECT_EQ(wait, nullptr);
            continue;
        }
        // Only a trip the estimate sent by metro rides it.
        EXPECT_TRUE(plan.metro) << "trip " << n;
        ++byMetro;
        ASSERT_NE(wait, nullptr);
        const std::vector<sim::Leg> legs =
            metro.Route(plan.fromStation, plan.toStation, wait->starts);
        ASSERT_EQ(legs.size(), rides.size()) << "trip " << n;
        for (std::size_t k = 0; k < legs.size(); ++k) {
            EXPECT_EQ(rides[k].line, legs[k].line) << "trip " << n;
            EXPECT_EQ(rides[k].run, legs[k].run) << "trip " << n;
            EXPECT_EQ(rides[k].fromStop, legs[k].fromStop) << "trip " << n;
            EXPECT_EQ(rides[k].toStop, legs[k].toStop) << "trip " << n;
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

// What a world remembers about rides never shows: it plans as one just loaded
// from its save does, which remembers nothing, also after its metro has grown.
// REQ-272
TEST(Transit, PlansAsAFreshlyLoadedWorldDoes) {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 3000, .settings = settings});
    const std::size_t stationsAtFirst = world.State().city.stations.size();
    const std::size_t linesAtFirst = world.State().city.lines.size();
    for (int day = 0; day != 20; ++day) {
        // The metro changes at midnight, so what is asked just before it is
        // asked again just after, about the same trains or the ones instead.
        while (sim::MinuteOfDay(world.State().tick) != sim::kMinutesPerDay - 1) {
            world.Step();
        }
        const std::vector<sim::Trip> before = SomeTrips(world);
        EXPECT_EQ(before, SomeTrips(world)) << "day " << day;
        world.RunFor(3);
        sim::World fresh = Load(world.State());
        EXPECT_EQ(SomeTrips(world), SomeTrips(fresh)) << "day " << day;
    }
    EXPECT_GT(world.State().city.stations.size() + world.State().city.lines.size(),
              stationsAtFirst + linesAtFirst);
}

// REQ-272
TEST(Transit, FloorMinutesFollowTheWorldsOwnSettings) {
    const sim::WorldParams usual{.seed = 3, .robots = 1000};
    sim::WorldParams slow = usual;
    slow.settings.nav.stairFloorsPerMinute = 1;
    slow.settings.nav.elevatorFloorsPerMinute = 2;
    sim::World first = sim::World::Generate(usual);
    sim::World second = sim::World::Generate(slow);
    const std::vector<sim::Trip> fast = SomeTrips(first);
    const std::vector<sim::Trip> slower = SomeTrips(second);
    EXPECT_NE(fast, slower);
    // Neither has touched what the other knows.
    EXPECT_EQ(SomeTrips(first), fast);
    // And a world whose settings are changed forgets the old ones.
    first.SetSettings(slow.settings);
    EXPECT_EQ(SomeTrips(first), slower);
}
