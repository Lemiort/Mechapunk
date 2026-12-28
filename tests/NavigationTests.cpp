#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Boarding.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

bool HasStep(const std::vector<sim::RouteStep>& route, sim::StepKind kind) {
    return std::ranges::any_of(route, [&](const sim::RouteStep& step) {
        return step.kind == kind;
    });
}

// Every room of a generated city, with the building it stands in.
std::vector<sim::RoomRef> AllRooms(const sim::World& world) {
    std::vector<sim::RoomRef> rooms;
    for (const sim::RoomKind kind : {sim::RoomKind::Apartment, sim::RoomKind::Workspace}) {
        for (const sim::RoomRef& room : world.Rooms().RoomsOfKind(kind)) {
            rooms.push_back(room);
        }
    }
    return rooms;
}

}  // namespace

// Step O5: the high floors of a tall building are mostly reached by its
// elevator (a robot takes whichever arrives first, so not always), the low
// ones on foot.
// REQ-081
TEST(Navigation, TallFloorsTakeTheElevator) {
    std::uint32_t high = 0;
    std::uint32_t highByElevator = 0;
    std::uint32_t low = 0;
    std::uint32_t lowByElevator = 0;
    // Where a car stands depends on its building and on the minute, so look at
    // several cities, each at several minutes of the cycle.
    for (std::uint32_t seed = 1; seed <= 5; ++seed) {
        sim::World world = sim::World::Generate({.seed = seed, .robots = 1000});
        const sim::Robot& robot = world.State().robots.front();
        const std::vector<sim::RoomRef> rooms = AllRooms(world);
        const sim::EntityId elsewhere = rooms.front().room->id;
        for (int round = 0; round < 12; ++round) {
            world.RunFor(7);
            for (const sim::RoomRef& room : rooms) {
                if (room.building == rooms.front().building) {
                    continue;
                }
                const bool tall = room.building->floors >= 10 && room.room->floor >= 8;
                if (!tall && room.room->floor > 1) {
                    continue;
                }
                const auto route = world.PlanRoute(robot, room.room->id, elsewhere, false);
                const std::uint32_t lift = HasStep(route, sim::StepKind::Elevator) ? 1U : 0U;
                world.ReleaseRoute(route);
                (tall ? high : low) += 1;
                (tall ? highByElevator : lowByElevator) += lift;
            }
        }
    }
    ASSERT_GT(high, 0U) << "no room above floor 7 of a tall building in the test cities";
    EXPECT_GT(highByElevator * 4, high);
    EXPECT_LT(lowByElevator * 4, low + 1);
}

// A robot with broken legs takes the elevator wherever there is one.
// REQ-081
TEST(Navigation, BrokenLegsTakeTheElevator) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    sim::Robot robot = world.State().robots.front();
    sim::Part(robot.body, sim::BodyPart::Legs).condition = 0;
    const std::vector<sim::RoomRef> rooms = AllRooms(world);
    const sim::EntityId elsewhere = rooms.front().room->id;
    std::uint32_t tried = 0;
    for (const sim::RoomRef& room : rooms) {
        if (room.building == rooms.front().building || room.building->floors < 4 ||
            room.room->floor < 2) {
            continue;
        }
        const auto route = world.PlanRoute(robot, room.room->id, elsewhere, false);
        EXPECT_TRUE(HasStep(route, sim::StepKind::Elevator));
        EXPECT_FALSE(HasStep(route, sim::StepKind::Stairs) &&
                     route.front().room == room.room->id &&
                     route[1].kind == sim::StepKind::Stairs);
        world.ReleaseRoute(route);
        if (++tried == 50) {
            break;
        }
    }
    EXPECT_GT(tried, 0U);
}

// Nine robots leaving one room at the same minute: no two hold the same place
// of the same car's pass.
// REQ-081
TEST(Navigation, ACarHoldsEightRidersAtOnce) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::Robot& robot = world.State().robots.front();
    const std::vector<sim::RoomRef> rooms = AllRooms(world);
    const sim::EntityId elsewhere = rooms.front().room->id;
    // A room whose first trip rides: from some floors the stairs are quicker at
    // this minute.
    const sim::RoomRef* tall = nullptr;
    for (const sim::RoomRef& room : rooms) {
        if (room.building == rooms.front().building || room.building->floors < 10 ||
            room.room->floor < 8) {
            continue;
        }
        const auto route = world.PlanRoute(robot, room.room->id, elsewhere, false);
        world.ReleaseRoute(route);
        if (HasStep(route, sim::StepKind::Elevator)) {
            tall = &room;
            break;
        }
    }
    ASSERT_NE(tall, nullptr);
    std::set<std::pair<std::uint32_t, std::pair<double, std::uint32_t>>> held;
    std::uint32_t rides = 0;
    for (int rider = 0; rider < 20; ++rider) {
        for (const sim::RouteStep& step :
             world.PlanRoute(robot, tall->room->id, elsewhere, false)) {
            if (step.kind != sim::StepKind::Elevator) {
                continue;
            }
            ++rides;
            EXPECT_TRUE(held.insert({step.car, {step.ends, step.place}}).second)
                << "a place was booked twice";
            EXPECT_LT(step.place, 8U);
        }
    }
    EXPECT_GT(rides, 0U);
}

// A world saved and loaded at 08:00 runs a day on exactly like the one that
// was not: the elevator bookings are a cache of the saved routes.
// REQ-080
TEST(Navigation, ASavedWorldRunsOnLikeTheOneThatWasNot) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 600});
    world.RunFor(8 * 60);
    const auto saved = sim::SerializeWorld(world.State());
    ASSERT_TRUE(saved.has_value());
    auto state = sim::DeserializeWorld(*saved);
    ASSERT_TRUE(state.has_value());
    auto loaded = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(loaded.has_value());
    world.RunFor(sim::kMinutesPerDay);
    loaded->RunFor(sim::kMinutesPerDay);
    const auto expected = sim::SerializeWorld(world.State());
    const auto actual = sim::SerializeWorld(loaded->State());
    ASSERT_TRUE(expected.has_value() && actual.has_value());
    EXPECT_TRUE(*expected == *actual) << "the loaded world went another way";
}

namespace {

// The rooms of a city a robot may ride between, with a route by metro from the
// first to the second, found among random pairs.
struct MetroTrip {
    sim::EntityId from, to;
};

std::vector<MetroTrip> MetroTrips(sim::World& world, std::size_t wanted) {
    const std::vector<sim::RoomRef> rooms = AllRooms(world);
    const sim::Robot& robot = world.State().robots.front();
    sim::Pcg32 random = sim::Pcg32::FromSeed(5, 1);
    std::vector<MetroTrip> trips;
    for (int attempt = 0; attempt < 4000 && trips.size() < wanted; ++attempt) {
        const sim::EntityId from =
            rooms.at(random.UniformInt(0, static_cast<std::uint32_t>(rooms.size()) - 1)).room->id;
        const sim::EntityId to =
            rooms.at(random.UniformInt(0, static_cast<std::uint32_t>(rooms.size()) - 1)).room->id;
        const auto route = world.PlanRoute(robot, from, to);
        const bool rides = HasStep(route, sim::StepKind::Ride);
        world.ReleaseRoute(route);
        if (rides) {
            trips.push_back({from, to});
        }
    }
    return trips;
}

}  // namespace

// Step O8: a train of two cars of two places takes four of six waiting robots;
// the other two let it go and board the next run.
// REQ-082
TEST(Navigation, AFullTrainLeavesTheRestForTheNextRun) {
    sim::SimSettings settings;
    settings.metro.seatsPerCar = 2;
    settings.metro.standingPerCar = 0;
    sim::WorldState state = sim::World::Generate({.seed = 3, .robots = 1500, .settings = settings}).State();
    // Nobody else sets out, so every place of the train is these riders'.
    for (sim::Robot& robot : state.robots) {
        robot.nextActionAt = state.tick + sim::kMinutesPerDay;
    }
    auto loaded = sim::World::FromState(std::move(state));
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    sim::World& world = *loaded;
    world.RunFor(7 * 60);
    const sim::Robot& robot = world.State().robots.front();
    const std::vector<MetroTrip> trips = MetroTrips(world, 1);
    ASSERT_FALSE(trips.empty()) << "no metro trip in the test city";
    std::vector<sim::RouteStep> rides;
    for (int rider = 0; rider < 6; ++rider) {
        for (const sim::RouteStep& step : world.PlanRoute(robot, trips[0].from, trips[0].to)) {
            if (step.kind == sim::StepKind::Ride) {
                rides.push_back(step);
                break;
            }
        }
    }
    ASSERT_EQ(rides.size(), 6U);
    std::uint32_t onFirstRun = 0;
    for (const sim::RouteStep& ride : rides) {
        onFirstRun += ride.run == rides[0].run && ride.line == rides[0].line ? 1U : 0U;
        EXPECT_LT(ride.place, 2U);
    }
    EXPECT_EQ(onFirstRun, 4U);
    EXPECT_GT(rides[5].starts, rides[0].starts);
    EXPECT_GE(world.State().today.leftOnPlatform, 2);
}

// A robot that gets off where the exit is ahead of its train rides car 0.
// REQ-083
TEST(Navigation, TheCarIsTheOneNearerTheExit) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 1500});
    world.RunFor(7 * 60);
    const sim::Robot& robot = world.State().robots.front();
    const std::vector<MetroTrip> trips = MetroTrips(world, 150);
    ASSERT_FALSE(trips.empty());
    std::uint32_t checked = 0;
    for (const MetroTrip& trip : trips) {
        const auto route = world.PlanRoute(robot, trip.from, trip.to);
        std::vector<const sim::RouteStep*> rides;
        for (const sim::RouteStep& step : route) {
            if (step.kind == sim::StepKind::Ride) {
                rides.push_back(&step);
            }
        }
        if (rides.size() == 1) {
            const sim::RouteStep& ride = *rides[0];
            const sim::RouteStep* out = nullptr;
            for (const sim::RouteStep& step : route) {
                if (step.kind == sim::StepKind::StationStairs && !step.up) {
                    out = &step;
                }
            }
            ASSERT_NE(out, nullptr);
            const std::uint8_t ahead =
                sim::AheadEndOfStop(world.State().city, ride.line, ride.toStop);
            EXPECT_EQ(ride.car, out->end == ahead ? 0U : 1U);
            EXPECT_LT(ride.door, 4U);
            EXPECT_LT(ride.alightDoor, 4U);
            ++checked;
        }
        world.ReleaseRoute(route);
    }
    EXPECT_GT(checked, 0U);
}

// A crowded line costs money to nobody: the economy still adds up, and the
// world a save loads runs on like the one that was not saved.
TEST(Navigation, ACrowdedMorningKeepsTheMoneyAndTheSave) {
    sim::SimSettings settings;
    settings.metro.seatsPerCar = 1;
    settings.metro.standingPerCar = 1;
    sim::World world = sim::World::Generate({.seed = 3, .robots = 800, .settings = settings});
    world.RunFor(8 * 60);
    EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
    const auto saved = sim::SerializeWorld(world.State());
    ASSERT_TRUE(saved.has_value());
    auto state = sim::DeserializeWorld(*saved);
    ASSERT_TRUE(state.has_value());
    auto loaded = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(loaded.has_value());
    world.RunFor(sim::kMinutesPerDay);
    loaded->RunFor(sim::kMinutesPerDay);
    EXPECT_TRUE(*sim::SerializeWorld(world.State()) == *sim::SerializeWorld(loaded->State()));
    EXPECT_TRUE(sim::ValidateEconomy(world.State()).has_value());
}

// A Ride step runs from the doors opening at the boarding platform to their
// shutting at the alighting one, so the view can walk a rider in and out
// while the train stands there - never beside a car that has left. Its train
// stands with its doors open a moment after the step starts and a moment
// before it ends.
// REQ-083
TEST(Navigation, ARideStartsAndEndsWithTheTrainsDoorsOpen) {
    sim::World world = sim::World::Generate({.seed = 1, .robots = 2000});
    const double moment = sim::kDwellMinutes * 0.5;
    std::size_t checked = 0;
    for (int half = 0; half < 48; ++half) {
        world.RunFor(30);
        const sim::Metro& metro = world.GetMetro();
        for (const sim::Robot& robot : world.State().robots) {
            for (const sim::RouteStep& step : robot.route) {
                if (step.kind != sim::StepKind::Ride) {
                    continue;
                }
                const std::uint32_t train = metro.TrainOfRun(step.line, step.run);
                EXPECT_GT(metro.TrainAt(step.line, train, step.starts + moment).doors, 0.0)
                    << robot.name << " boards run " << step.run << " of line " << step.line;
                EXPECT_GT(metro.TrainAt(step.line, train, step.ends - moment).doors, 0.0)
                    << robot.name << " alights from run " << step.run << " of line " << step.line;
                ++checked;
            }
        }
    }
    EXPECT_GT(checked, 100U);
}
