// One night's review of homes on a set stage: who is evicted to where when a
// flatmate stays behind, and which home an owner can trade its own for.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// A city a minute before midnight in which nobody has any money, moves up or
// moves in with a friend, but for what a test changes.
sim::WorldState BeforeMidnight() {
    sim::World start = sim::World::Generate({.seed = 7, .robots = 400});
    start.RunFor(sim::kMinutesPerDay);
    while (sim::MinuteOfDay(start.State().tick) != sim::kMinutesPerDay - 1) {
        start.Step();
    }
    sim::WorldState state = start.State();
    state.settings.careers.shareHomePercent = 0;
    state.settings.careers.moveUpPercent = 0;
    state.settings.population.immigration = 0;
    for (sim::Robot& robot : state.robots) {
        robot.savings = 0;
        robot.rentOwed = 0;
        sim::SetCredits(state, robot, 0);
    }
    return state;
}

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

sim::Room& RoomOf(sim::WorldState& state, sim::EntityId id) {
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.id == id) {
                return room;
            }
        }
    }
    throw std::logic_error("no such room");
}

// The rent `RentFor` (Units.cpp) asks for a home on the market.
std::int64_t RentAsked(const sim::WorldState& state, const sim::Room& room) {
    const auto kind = static_cast<std::size_t>(room.apartmentClass);
    return std::max<std::int64_t>(1, static_cast<std::int64_t>(room.rent) *
                                         state.economy.rentPercent.at(kind - 2) / 100);
}

bool OnTheMarket(const sim::Room& room) {
    return static_cast<std::size_t>(room.apartmentClass) >= 2;
}

std::set<std::uint64_t> LivedIn(const sim::WorldState& state) {
    std::set<std::uint64_t> homes;
    for (const sim::Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
    }
    return homes;
}

// REQ-274
TEST(CareersHomes, AFlatAFlatmateStaysInIsNotFree) {
    sim::WorldState state = BeforeMidnight();
    // Three robots at home, in the order the review comes to them.
    std::vector<sim::Robot*> resting;
    for (sim::Robot& robot : state.robots) {
        if (robot.activity == sim::RobotActivity::Resting && resting.size() < 3) {
            resting.push_back(&robot);
        }
    }
    ASSERT_EQ(resting.size(), 3U);
    // The first and the last share the cheapest flat in town.
    sim::EntityId flat;
    const std::set<std::uint64_t> lived = LivedIn(state);
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (!flat.IsValid() && OnTheMarket(room) && room.capacity >= 2 &&
                !lived.contains(room.id.value)) {
                flat = room.id;
            }
        }
    }
    ASSERT_TRUE(flat.IsValid());
    RoomOf(state, flat).rent = 1;
    for (sim::Robot* sharer : {resting[0], resting[2]}) {
        sharer->apartment = flat;
        sharer->location = flat;
    }
    // The first two are evicted. The flat would be the cheapest place there is
    // for the second, were it free.
    for (sim::Robot* evicted : {resting[0], resting[1]}) {
        evicted->rentOwed = 100000;
    }
    const sim::EntityId first = resting[0]->id;
    const sim::EntityId second = resting[1]->id;
    const sim::EntityId stays = resting[2]->id;

    sim::World world = Load(std::move(state));
    world.Step();
    EXPECT_NE(world.FindRobot(first)->apartment, flat);
    EXPECT_NE(world.FindRobot(second)->apartment, flat);
    EXPECT_EQ(world.FindRobot(stays)->apartment, flat);
    EXPECT_EQ(world.FindRobot(first)->rentOwed, 0) << "evicted, its debt written off";
    EXPECT_EQ(world.FindRobot(second)->rentOwed, 0);
}

// An owner sells its home and buys the dearest it can pay for and then keep: a
// home between the cheapest and the dearest, the first of its rent in the city.
// REQ-274
TEST(CareersHomes, AnOwnerMovesUpToWhatItsHomeAndSavingsPayFor) {
    sim::WorldState state = BeforeMidnight();
    state.settings.careers.moveUpPercent = 100;
    state.settings.careers.moveUpSavings = 0;
    ASSERT_TRUE(state.projects.empty());
    const std::set<std::uint64_t> lived = LivedIn(state);
    // The free homes on the market, in the city's order.
    std::vector<const sim::Room*> market;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (OnTheMarket(room) && !lived.contains(room.id.value)) {
                market.push_back(&room);
            }
        }
    }
    std::set<std::int64_t> rents;
    for (const sim::Room* room : market) {
        rents.insert(RentAsked(state, *room));
    }
    ASSERT_GE(rents.size(), 4U);
    const auto withRent = [&](std::int64_t rent) {
        return (*std::ranges::find_if(market, [&](const sim::Room* room) {
                   return RentAsked(state, *room) == rent;
               }))->id;
    };
    const sim::EntityId home = withRent(*rents.begin());
    const std::int64_t wanted = *std::next(rents.begin(), static_cast<std::ptrdiff_t>(rents.size() / 2));
    const std::int64_t dearer = *std::next(rents.find(wanted));
    const sim::EntityId expected = withRent(wanted);

    const auto found = std::ranges::find_if(state.robots, [](const sim::Robot& robot) {
        return robot.activity == sim::RobotActivity::Resting;
    });
    ASSERT_NE(found, state.robots.end());
    const sim::EntityId id = found->id;
    found->apartment = home;
    found->location = home;
    RoomOf(state, home).owner = id;
    // Enough for that home and half the way to the next: tonight's upkeep comes
    // off it first, and must not decide.
    const std::int64_t nights =
        state.settings.economy.priceNights + state.settings.careers.affordNights;
    const std::int64_t sale = *rents.begin() * state.settings.economy.priceNights *
                              state.settings.economy.sellPercent / 100;
    const std::int64_t money = (wanted * nights) + ((dearer - wanted) * nights / 2) - sale;
    ASSERT_GT(money, 0);
    sim::SetCredits(state, *found, money);

    sim::World world = Load(std::move(state));
    world.Step();
    EXPECT_EQ(world.FindRobot(id)->apartment, expected);
    EXPECT_EQ(world.Rooms().Find(expected)->room->owner, id);
    EXPECT_NE(world.Rooms().Find(home)->room->owner, id);
}

}  // namespace
