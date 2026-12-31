// Who orders what from whom, and what waits for a courier (REQ-325), and the
// surplus for the trains (REQ-326).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr sim::Tick kNine = 9 * sim::kMinutesPerHour;
constexpr sim::Good kMeal{sim::ItemKind::Meal};

sim::Room& RoomIn(sim::WorldState& state, sim::EntityId id) {
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.id == id) {
                return room;
            }
        }
    }
    throw std::logic_error("no such room");
}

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

// A diner of ten seats, a factory and a warehouse, each with an owner of its
// own if the stage gives it one. Nothing lies in the diner.
struct Scene {
    staged::Stage stage{1, kNine};
    sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 10);
    sim::EntityId factory = stage.Workspace();
    sim::EntityId racks = stage.Workspace();

    Scene() {
        RoomIn(stage.State(), factory).name = "Production Line 1-01";
        RoomIn(stage.State(), racks).name = "Pallet Racks 1-01";
        stage.State().settings.items.platesPerSeat = 0;
        // Someone sends out what the warehouse sells (REQ-330).
        stage.Robot({.name = "Packer", .home = stage.Home(), .job = racks});
    }
    // Built, with `made` meals in the factory and `kept` in the warehouse.
    sim::World Build(std::uint32_t made, std::uint32_t kept, sim::Quality quality = sim::Quality::Plain) {
        sim::World world = WithMoney(stage.Build());
        sim::TradeRules trade(world);
        while (trade.TakeOne(diner, kMeal)) {
        }
        for (const auto& [room, count] : {std::pair{factory, made}, std::pair{racks, kept}}) {
            trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .quality = quality, .count = count,
                       .owner = world.Rooms().Find(room)->room->owner, .place = sim::ItemPlace::Room, .where = room});
        }
        trade.StartBooks();
        return world;
    }
};

std::int64_t Ordered(const sim::World& world) {
    std::int64_t count = 0;
    for (const sim::Delivery& each : world.State().trade.deliveries) {
        count += each.count;
    }
    return count;
}

// FR-014, FR-015: a load at a time, from the warehouse first; what waits is
// promised, and ordered once.
TEST(TradeOrders, AnEmptyRoomOrdersFromTheWarehouseFirst) {
    Scene scene;
    sim::World world = scene.Build(500, 50);
    sim::TradeRules trade(world);
    trade.Order(false);
    const std::vector<sim::Delivery>& deliveries = world.State().trade.deliveries;
    ASSERT_EQ(deliveries.size(), 3U);
    EXPECT_EQ(Ordered(world), 90);  // Nine a seat.
    EXPECT_EQ(deliveries[0].from, scene.racks);
    EXPECT_EQ(deliveries[0].count, 40);
    EXPECT_EQ(deliveries[1].from, scene.racks);
    EXPECT_EQ(deliveries[1].count, 10);
    EXPECT_EQ(deliveries[2].from, scene.factory);
    for (const sim::Delivery& each : deliveries) {
        EXPECT_EQ(each.to, scene.diner);
        EXPECT_EQ(each.state, sim::DeliveryState::Waiting);
        // The warehouse lives off its margin.
        const std::int64_t price = each.from == scene.racks && each.seller != each.buyer ? 6 : each.seller != each.buyer ? 5 : 0;
        EXPECT_EQ(each.price, price * each.count);
    }
    EXPECT_EQ(trade.Count(scene.diner, kMeal), 0) << "nothing moves by itself";
    trade.Order(false);
    EXPECT_EQ(Ordered(world), 90) << "ordered once";
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// FR-016.
TEST(TradeOrders, WithoutAWarehouseTheMakerSells) {
    Scene scene;
    RoomIn(scene.stage.State(), scene.racks).name = "Office Floor 1-01";
    sim::World world = scene.Build(100, 100);
    sim::TradeRules(world).Order(false);
    ASSERT_FALSE(world.State().trade.deliveries.empty());
    EXPECT_TRUE(std::ranges::all_of(world.State().trade.deliveries,
                                    [&](const sim::Delivery& each) { return each.from == scene.factory; }));
}

// A little missing is no order: a courier brings many at once.
TEST(TradeOrders, HalfFullIsEnough) {
    for (const std::uint32_t there : {45U, 46U}) {
        Scene scene;
        sim::World world = scene.Build(500, 0);
        sim::TradeRules trade(world);
        trade.Put({.kind = sim::ItemKind::Meal, .count = there, .owner = world.Rooms().Find(scene.diner)->room->owner,
                   .place = sim::ItemPlace::Room, .where = scene.diner});
        trade.Order(false);
        EXPECT_EQ(Ordered(world), there == 45 ? 45 : 0);
    }
}

// FR-015: the emptiest buyer first.
TEST(TradeOrders, TheEmptiestComesFirst) {
    Scene scene;
    const sim::EntityId other = scene.stage.Venue(sim::RoomKind::Diner, 10);
    sim::World world = scene.Build(60, 0);
    sim::TradeRules trade(world);
    while (trade.TakeOne(other, kMeal)) {
    }
    trade.Put({.kind = sim::ItemKind::Meal, .count = 9, .owner = world.Rooms().Find(scene.diner)->room->owner,
               .place = sim::ItemPlace::Room, .where = scene.diner});
    trade.Order(false);
    ASSERT_FALSE(world.State().trade.deliveries.empty());
    EXPECT_EQ(world.State().trade.deliveries.front().to, other);
    EXPECT_EQ(Ordered(world), 60) << "no more than there is";
}

// A buyer orders only what it can pay, fee included, and a dear thing hides no
// cheaper one.
TEST(TradeOrders, OnlyWithMoneyItHas) {
    Scene scene;
    sim::World built = scene.Build(1, 0, sim::Quality::Masterwork);
    sim::WorldState state = built.State();
    const sim::EntityId buyer = RoomIn(state, scene.diner).owner;
    ASSERT_NE(buyer, RoomIn(state, scene.factory).owner);
    sim::Organization& firm = *std::ranges::find(state.economy.organizations, buyer, &sim::Organization::id);
    const std::int64_t money = state.settings.delivery.fee + 12;
    state.economy.created += money - firm.credits;
    firm.credits = money;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world) << world.error();
    sim::TradeRules trade(*world);
    trade.Order(false);
    EXPECT_TRUE(world->State().trade.deliveries.empty()) << "a masterwork costs 25";
    trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = 9,
               .owner = world->Rooms().Find(scene.factory)->room->owner, .place = sim::ItemPlace::Room, .where = scene.factory});
    trade.Order(false);
    ASSERT_EQ(world->State().trade.deliveries.size(), 1U);
    EXPECT_EQ(world->State().trade.deliveries.front().count, 2);
    EXPECT_EQ(world->State().trade.deliveries.front().price, 10);
    EXPECT_EQ(world->State().trade.deliveries.front().quality, sim::Quality::Plain);
}

// A warehouse keeps some days of what the city uses, bought from makers.
TEST(TradeOrders, AWarehouseStocksByTheCitysUse) {
    Scene scene;
    sim::World built = scene.Build(500, 0);
    sim::WorldState state = built.State();
    state.trade.yesterday.Of(sim::ItemKind::Meal).used = 30;
    state.settings.items.mealsPerSeat = 0;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world) << world.error();
    sim::TradeRules trade(*world);
    const sim::Room& racks = *world->Rooms().Find(scene.racks)->room;
    const std::vector<sim::GoodTarget> targets = trade.WarehouseTargets(racks);
    ASSERT_EQ(targets.size(), 1U);
    EXPECT_EQ(targets.front().count, 30 * world->State().settings.goods.warehouseDays);
    trade.Order(false);
    EXPECT_EQ(Ordered(*world), 210);
    EXPECT_TRUE(std::ranges::all_of(world->State().trade.deliveries, [&](const sim::Delivery& each) {
        return each.from == scene.factory && each.to == scene.racks;
    }));
}

// Closed: orders lapse, and what lay there goes to a warehouse with room.
TEST(TradeOrders, AClosedRoomsGoodsAndOrdersFindAPlace) {
    Scene scene;
    sim::World built = scene.Build(200, 0);
    sim::TradeRules(built).Order(false);
    ASSERT_FALSE(built.State().trade.deliveries.empty());
    sim::WorldState state = built.State();
    RoomIn(state, scene.factory).kind = sim::RoomKind::VacantStore;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world) << world.error();
    sim::TradeRules trade(*world);
    trade.Night();
    EXPECT_TRUE(world->State().trade.deliveries.empty());
    EXPECT_EQ(trade.Count(scene.factory, kMeal), 0);
    EXPECT_EQ(trade.Count(scene.racks, kMeal), 200);
    EXPECT_EQ(world->State().trade.yesterday.Of(sim::ItemKind::Meal).writtenOff, 0);
}

// A dear offer next door hides no cheaper one further away.
TEST(TradeOrders, WhatItCannotPayForIsPassedOver) {
    Scene scene;
    sim::World built = scene.Build(0, 0);
    sim::WorldState state = built.State();
    const sim::EntityId buyer = RoomIn(state, scene.diner).owner;
    sim::Organization& firm = *std::ranges::find(state.economy.organizations, buyer, &sim::Organization::id);
    const std::int64_t money = state.settings.delivery.fee + 12;
    state.economy.created += money - firm.credits;
    firm.credits = money;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world) << world.error();
    sim::TradeRules trade(*world);
    // A warehouse is asked before any maker.
    for (const auto& [room, quality] : {std::pair{scene.racks, sim::Quality::Masterwork}, std::pair{scene.factory, sim::Quality::Plain}}) {
        trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .quality = quality, .count = 9,
                   .owner = world->Rooms().Find(room)->room->owner, .place = sim::ItemPlace::Room, .where = room});
    }
    trade.Order(false);
    ASSERT_EQ(world->State().trade.deliveries.size(), 1U);
    EXPECT_EQ(world->State().trade.deliveries.front().from, scene.factory);
    EXPECT_EQ(world->State().trade.deliveries.front().count, 2);
}

// The cup in use of a bar that closed is thrown away; a warehouse sells the rest.
TEST(TradeOrders, AWarehouseTakesOnlyWhatIsNew) {
    Scene scene;
    sim::World world = scene.Build(0, 0);
    sim::TradeRules trade(world);
    trade.Put({.kind = sim::ItemKind::Cup, .count = 60, .condition = 700, .owner = world.Rooms().Find(scene.factory)->room->owner,
               .place = sim::ItemPlace::Room, .where = scene.factory});
    trade.StartBooks();
    sim::WorldState state = world.State();
    RoomIn(state, scene.factory).kind = sim::RoomKind::VacantStore;
    auto closed = sim::World::FromState(std::move(state));
    ASSERT_TRUE(closed) << closed.error();
    sim::TradeRules after(*closed);
    after.Night();
    std::uint32_t fresh = 0;
    for (const sim::Item& item : closed->ItemsAt(scene.racks)) {
        fresh += item.kind == sim::ItemKind::Cup && item.condition == 1000 ? item.count : 0;
    }
    EXPECT_EQ(fresh, 59U);
    EXPECT_EQ(closed->State().trade.yesterday.Of(sim::ItemKind::Cup).writtenOff, 1);
}

}  // namespace
