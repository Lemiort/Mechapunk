// A courier's shift (REQ-325).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr sim::Tick kNine = 9 * sim::kMinutesPerHour;
constexpr sim::Good kMeal{sim::ItemKind::Meal};

// Money for every company of a stage, which starts with next to none.
sim::World WithMoney(const sim::World& poor) {
    sim::WorldState state = poor.State();
    for (sim::Organization& each : state.economy.organizations) {
        each.credits += 10000;
        state.economy.created += 10000;
    }
    auto world = sim::World::FromState(std::move(state));
    if (!world) {
        throw std::logic_error(world.error());
    }
    return std::move(*world);
}

// A courier at its depot since seven, a diner without meals and a factory with
// a hundred. It is nine; the hour's orders are made in the first minute.
struct Scene {
    staged::Stage stage;
    sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 5);
    sim::EntityId factory = stage.Workspace();
    sim::EntityId depot = stage.Venue(sim::RoomKind::CourierDepot, 2);
    sim::EntityId home = stage.Home();
    sim::EntityId courier;

    explicit Scene(sim::Tick now = kNine) : stage(1, now) {
        for (sim::Building& building : stage.State().city.buildings) {
            for (sim::Room& room : building.rooms) {
                room.name = room.id == factory ? "Production Line 1-01" : room.name;
            }
        }
        stage.State().settings.items.platesPerSeat = 0;
        courier = stage.Robot({.name = "Runner", .home = home, .job = depot, .at = depot,
                               .activity = sim::RobotActivity::Working, .holdUntil = now});
        stage.RobotOf(courier).shiftStartsAt = 7 * sim::kMinutesPerHour;
    }
    sim::World Build() {
        sim::World world = WithMoney(stage.Build());
        sim::TradeRules trade(world);
        while (trade.TakeOne(diner, kMeal)) {
        }
        trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = 100,
                   .owner = world.Rooms().Find(factory)->room->owner, .place = sim::ItemPlace::Room, .where = factory});
        trade.StartBooks();
        trade.Order(false);
        return world;
    }
};

const sim::Organization& OwnerOf(const sim::World& world, sim::EntityId room) {
    return *world.FindOrganization(world.Rooms().Find(room)->room->owner);
}

void ExpectBalanced(const sim::World& world) {
    const sim::StockCounts now = sim::CountStock(world.State());
    for (std::size_t kind = 0; kind != sim::kItemKindCount; ++kind) {
        EXPECT_EQ(now.at(kind), world.State().trade.stock.at(kind) + world.State().trade.today.kinds.at(kind).Change()) << kind;
    }
    const auto valid = sim::ValidateWorldState(world.State());
    EXPECT_TRUE(valid) << valid.error();
}

// Runs until the courier's hands are full.
void RunToLoad(sim::World& world, sim::EntityId courier) {
    for (int n = 0; n != 300 && world.FindRobot(courier)->held.empty(); ++n) {
        world.Step();
    }
}

// FR-014, FR-015, FR-026: it walks there, loads, walks on, unloads, and
// everyone is paid once.
TEST(TradeCouriers, ACourierBringsTheGoodsAndAllArePaid) {
    Scene scene;
    sim::World world = scene.Build();
    sim::TradeRules trade(world);
    ASSERT_EQ(world.State().trade.deliveries.size(), 2U);  // 40 and 5.
    const std::int64_t maker = OwnerOf(world, scene.factory).credits;
    const std::int64_t buyer = OwnerOf(world, scene.diner).credits;
    const std::int64_t company = OwnerOf(world, scene.depot).credits;
    RunToLoad(world, scene.courier);
    const sim::Robot& runner = *world.FindRobot(scene.courier);
    EXPECT_EQ(runner.location, scene.factory);
    EXPECT_EQ(runner.held, (std::vector{sim::HeldItem::Load, sim::HeldItem::Load}));
    EXPECT_EQ(trade.Count(scene.courier, kMeal), 40);
    EXPECT_EQ(trade.Count(scene.factory, kMeal), 60);
    EXPECT_EQ(trade.Count(scene.diner, kMeal), 0);
    EXPECT_EQ(OwnerOf(world, scene.factory).credits, maker) << "paid on arrival";
    ExpectBalanced(world);
    world.RunFor(3 * sim::kMinutesPerHour);
    EXPECT_EQ(trade.Count(scene.diner, kMeal), 45);
    EXPECT_TRUE(world.State().trade.deliveries.empty());
    EXPECT_TRUE(runner.held.empty());
    EXPECT_EQ(runner.location, scene.depot) << "and back to wait for more";
    const std::int64_t fee = world.State().trade.courierFee;
    EXPECT_EQ(OwnerOf(world, scene.factory).credits, maker + (45 * 5));
    EXPECT_EQ(OwnerOf(world, scene.depot).credits, company + (2 * fee));
    EXPECT_EQ(OwnerOf(world, scene.diner).credits, buyer - (45 * 5) - (2 * fee));
    const sim::GoodsBooks& books = world.State().trade.today;
    EXPECT_EQ(books.deliveries, 2);
    EXPECT_EQ(books.deliveriesInTime, 2);
    EXPECT_EQ(books.courierFees, 2 * fee);
    EXPECT_EQ(books.Of(sim::ItemKind::Meal).delivered, 45);
    ExpectBalanced(world);
}

// Who cannot pay gets nothing: the goods go back.
TEST(TradeCouriers, WithoutMoneyTheGoodsGoBack) {
    Scene scene;
    sim::World world = scene.Build();
    RunToLoad(world, scene.courier);
    sim::WorldState state = world.State();
    const sim::EntityId buyer = OwnerOf(world, scene.diner).id;
    for (sim::Organization& each : state.economy.organizations) {
        if (each.id == buyer) {
            state.economy.created -= each.credits;
            each.credits = 0;
        }
    }
    auto broke = sim::World::FromState(std::move(state));
    ASSERT_TRUE(broke) << broke.error();
    broke->RunFor(2 * sim::kMinutesPerHour);
    sim::TradeRules trade(*broke);
    EXPECT_EQ(trade.Count(scene.factory, kMeal), 100);
    EXPECT_EQ(trade.Count(scene.diner, kMeal), 0);
    EXPECT_EQ(broke->State().trade.today.deliveries, 0);
    EXPECT_EQ(broke->State().trade.today.courierFees, 0);
    ExpectBalanced(*broke);
}

// What a scrapped courier carried is back where it came from, and what it was
// on its way to waits for another.
TEST(TradeCouriers, AScrappedCourierLosesNothing) {
    for (const bool loaded : {false, true}) {
        Scene scene;
        sim::World world = scene.Build();
        if (loaded) {
            RunToLoad(world, scene.courier);
        } else {
            world.RunFor(2);
        }
        sim::TradeRules trade(world);
        ASSERT_EQ(world.State().trade.deliveries.front().state,
                  loaded ? sim::DeliveryState::Carrying : sim::DeliveryState::Collecting);
        const std::size_t waiting = world.State().trade.deliveries.size();
        trade.DropLoad(*world.FindRobot(scene.courier));
        EXPECT_EQ(trade.Count(scene.factory, kMeal), 100);
        EXPECT_EQ(trade.Count(scene.courier, kMeal), 0);
        EXPECT_EQ(world.State().trade.deliveries.size(), loaded ? waiting - 1 : waiting);
        EXPECT_TRUE(std::ranges::all_of(world.State().trade.deliveries, [](const sim::Delivery& each) {
            return each.state == sim::DeliveryState::Waiting && !each.courier.IsValid();
        }));
        ExpectBalanced(world);
    }
}

// Late in its shift it takes nothing it could not bring, but what it carries
// it brings, however late.
TEST(TradeCouriers, WhatItCarriesItBringsAfterItsShift) {
    Scene late(16 * sim::kMinutesPerHour + 58);
    sim::World idle = late.Build();
    idle.RunFor(1);
    EXPECT_TRUE(std::ranges::all_of(idle.State().trade.deliveries, [](const sim::Delivery& each) {
        return each.state == sim::DeliveryState::Waiting;
    }));

    Scene scene;
    sim::World world = scene.Build();
    RunToLoad(world, scene.courier);
    sim::WorldState state = world.State();
    // Its shift was over long ago.
    for (sim::Robot& robot : state.robots) {
        robot.shiftStartsAt = robot.id == scene.courier ? 0 : robot.shiftStartsAt;
    }
    auto over = sim::World::FromState(std::move(state));
    ASSERT_TRUE(over) << over.error();
    for (int n = 0; n != 200 && !over->FindRobot(scene.courier)->held.empty(); ++n) {
        over->Step();
    }
    EXPECT_EQ(sim::TradeRules(*over).Count(scene.diner, kMeal), 40);
}

// Without hands it carries nothing.
TEST(TradeCouriers, ItTakesHandsToCarry) {
    Scene scene;
    sim::Robot& robot = scene.stage.RobotOf(scene.courier);
    sim::Part(robot.body, sim::BodyPart::LeftHand) = {.condition = 0, .lost = true};
    sim::Part(robot.body, sim::BodyPart::RightHand) = {.condition = 0, .lost = true};
    sim::World world = scene.Build();
    world.RunFor(sim::kMinutesPerHour);
    EXPECT_EQ(world.State().trade.today.deliveries, 0);
    EXPECT_EQ(world.FindRobot(scene.courier)->location, scene.depot);
}

// FR-020: saved on the way, it arrives the same; and a broken delivery does
// not load.
TEST(TradeCouriers, ADeliveryIsSavedOnItsWay) {
    Scene scene;
    sim::World world = scene.Build();
    RunToLoad(world, scene.courier);
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json) << json.error();
    auto state = sim::DeserializeWorld(*json);
    ASSERT_TRUE(state) << state.error();
    EXPECT_EQ(state->trade, world.State().trade);
    const sim::WorldState good = *state;
    auto again = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(again) << again.error();
    world.RunFor(5 * sim::kMinutesPerHour);
    again->RunFor(5 * sim::kMinutesPerHour);
    EXPECT_EQ(sim::SerializeWorld(world.State()), sim::SerializeWorld(again->State()));

    const auto refused = [&](auto&& change) {
        sim::WorldState wrong = good;
        change(wrong);
        return !sim::ValidateWorldState(wrong);
    };
    EXPECT_FALSE(refused([](sim::WorldState&) {}));
    EXPECT_TRUE(refused([](sim::WorldState& wrong) { wrong.trade.deliveries.front().courier = {}; }));
    EXPECT_TRUE(refused([](sim::WorldState& wrong) { wrong.trade.deliveries.front().count = 41; }));
    EXPECT_TRUE(refused([](sim::WorldState& wrong) { wrong.trade.deliveries.front().to = sim::EntityId{999999}; }));
    EXPECT_TRUE(refused([](sim::WorldState& wrong) { wrong.trade.deliveries.push_back(wrong.trade.deliveries.front()); }));
    EXPECT_TRUE(refused([](sim::WorldState& wrong) { wrong.trade.nextDelivery = 1; }));
}

}  // namespace
