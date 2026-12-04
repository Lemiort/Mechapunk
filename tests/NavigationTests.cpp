#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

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
TEST(Navigation, TallFloorsTakeTheElevator) {
    sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::Robot& robot = world.State().robots.front();
    const std::vector<sim::RoomRef> rooms = AllRooms(world);
    const sim::EntityId elsewhere = rooms.front().room->id;
    std::uint32_t high = 0;
    std::uint32_t highByElevator = 0;
    std::uint32_t low = 0;
    std::uint32_t lowByElevator = 0;
    // A car's place depends on the minute, so look at the same rooms at
    // several minutes of the cycle.
    for (int round = 0; round < 12; ++round) {
        world.RunFor(7);
        for (const sim::RoomRef& room : rooms) {
            if (room.building == rooms.front().building) {
                continue;
            }
            const bool tall = room.building->floors >= 10;
            if (tall && room.room->floor >= 8) {
                ++high;
                const auto route = world.PlanRoute(robot, room.room->id, elsewhere, false);
                highByElevator += HasStep(route, sim::StepKind::Elevator) ? 1U : 0U;
                world.ReleaseRoute(route);
            } else if (room.room->floor <= 1) {
                ++low;
                const auto route = world.PlanRoute(robot, room.room->id, elsewhere, false);
                lowByElevator += HasStep(route, sim::StepKind::Elevator) ? 1U : 0U;
                world.ReleaseRoute(route);
            }
        }
    }
    ASSERT_GT(high, 0U) << "no room above floor 7 of a tall building in the test city";
    EXPECT_GT(highByElevator * 4, high);
    EXPECT_LT(lowByElevator * 4, low + 1);
}

// A robot with broken legs takes the elevator wherever there is one.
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
