// The city's stock and its nightly books (REQ-322).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

sim::Item Thing(sim::ItemKind kind, sim::EntityId room, std::uint32_t count = 1) {
    return {.kind = kind, .material = sim::RulesOf(kind).materials[0], .count = count, .place = sim::ItemPlace::Room, .where = room};
}

// The stock there is, against yesterday's plus what the books say came and went.
void ExpectBalanced(const sim::World& world) {
    const sim::Trade& trade = world.State().trade;
    const sim::StockCounts now = sim::CountStock(world.State());
    for (std::size_t kind = 0; kind != sim::kItemKindCount; ++kind) {
        EXPECT_EQ(now.at(kind), trade.stock.at(kind) + trade.today.kinds.at(kind).Change())
            << sim::ItemKindName(static_cast<sim::ItemKind>(kind)) << " at " << world.CurrentTick();
    }
}

TEST(TradeStock, LikeThingsStackAndOthersDoNot) {
    staged::Stage stage;
    const sim::EntityId shop = stage.Venue(sim::RoomKind::Shop);
    stage.State().settings.items.shopGoods = 0;
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    ASSERT_TRUE(trade.At(shop).empty());
    trade.Put(Thing(sim::ItemKind::Snack, shop, 3));
    trade.Put(Thing(sim::ItemKind::Snack, shop, 4));
    EXPECT_EQ(trade.At(shop).size(), 1U);
    EXPECT_EQ(trade.Count(shop, {sim::ItemKind::Snack}), 7);
    sim::Item fine = Thing(sim::ItemKind::Snack, shop);
    fine.quality = sim::Quality::Fine;
    trade.Put(fine);
    trade.Put(Thing(sim::ItemKind::Battery, shop));
    trade.Put(Thing(sim::ItemKind::Battery, shop));
    EXPECT_EQ(trade.At(shop).size(), 4U);
    EXPECT_EQ(trade.Count(shop, {sim::ItemKind::Snack}), 8);
    EXPECT_EQ(trade.Count(shop, {sim::ItemKind::Battery}), 2);
}

TEST(TradeStock, TakingTheLastUnitLeavesNothing) {
    staged::Stage stage;
    const sim::EntityId shop = stage.Venue(sim::RoomKind::Shop);
    stage.State().settings.items.shopGoods = 0;
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    trade.Put(Thing(sim::ItemKind::Coolant, shop, 2));
    ASSERT_TRUE(trade.TakeOne(shop, {sim::ItemKind::Coolant}));
    ASSERT_TRUE(trade.TakeOne(shop, {sim::ItemKind::Coolant}));
    EXPECT_FALSE(trade.TakeOne(shop, {sim::ItemKind::Coolant}));
    EXPECT_TRUE(trade.At(shop).empty());
    // It is swept out at midnight.
    const std::size_t before = world.State().items.size();
    trade.Night();
    EXPECT_EQ(world.State().items.size(), before - 1);
}

TEST(TradeStock, AWornCupBreaksAndTheNextOneIsWhole) {
    staged::Stage stage;
    const sim::EntityId bar = stage.Venue(sim::RoomKind::Bar);
    stage.State().settings.items.cupsPerSeat = 0;
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    trade.Put(Thing(sim::ItemKind::Cup, bar, 2));
    // A plain glass cup wears 10 of its 1000 a use.
    for (int use = 0; use != 100; ++use) {
        ASSERT_TRUE(trade.WearOne(bar, sim::ItemKind::Cup));
    }
    EXPECT_EQ(trade.Count(bar, {sim::ItemKind::Cup}), 1);
    EXPECT_EQ(world.State().trade.today.Of(sim::ItemKind::Cup).broken, 1);
    for (int use = 0; use != 100; ++use) {
        ASSERT_TRUE(trade.WearOne(bar, sim::ItemKind::Cup));
    }
    EXPECT_FALSE(trade.WearOne(bar, sim::ItemKind::Cup));
}

// With no City Hall the order is placed all the same.
TEST(TradeStock, AnOrderFillsWhatWasUsed) {
    staged::Stage stage;
    const sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 10);
    stage.State().settings.items.mealsPerSeat = 1;
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    ASSERT_EQ(trade.Count(diner, {sim::ItemKind::Meal}), 10);
    for (int n = 0; n != 5; ++n) {
        static_cast<void>(trade.TakeOne(diner, {sim::ItemKind::Meal}));
    }
    trade.Order(true);
    EXPECT_EQ(trade.Count(diner, {sim::ItemKind::Meal}), 10);
    trade.Night();
    EXPECT_EQ(world.State().trade.yesterday.Of(sim::ItemKind::Meal).imported, 5);
}

TEST(TradeStock, ThingsFollowTheirRobotAndClosedRoomsAreCleared) {
    staged::Stage stage;
    const sim::EntityId old = stage.Home();
    const sim::EntityId home = stage.Home();
    const sim::EntityId unit = stage.Venue(sim::RoomKind::VacantStore);
    const sim::EntityId robot = stage.Robot({.name = "Mover", .home = home, .holdUntil = 2 * sim::kMinutesPerDay});
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    sim::Item snack = Thing(sim::ItemKind::Snack, old);
    snack.owner = robot;
    trade.Put(snack);
    trade.Put(Thing(sim::ItemKind::Cup, unit, 5));
    trade.StartBooks();
    trade.Night();
    EXPECT_EQ(trade.Count(old, {sim::ItemKind::Snack}), 0);
    EXPECT_EQ(trade.Count(home, {sim::ItemKind::Snack}), 1);
    EXPECT_EQ(trade.Count(unit, {sim::ItemKind::Cup}), 0);
    EXPECT_EQ(world.State().trade.yesterday.Of(sim::ItemKind::Cup).writtenOff, 5);
    ExpectBalanced(world);
}

// What lay in a building taken down is written off, not lost.
TEST(TradeStock, ADemolitionIsInTheBooks) {
    staged::Stage stage;
    const sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 10);
    sim::WorldState state = stage.Build().State();
    const auto building = std::ranges::find_if(state.city.buildings, [&](const sim::Building& each) {
        return std::ranges::contains(each.rooms, diner, &sim::Room::id);
    });
    ASSERT_NE(building, state.city.buildings.end());
    const auto owner = std::ranges::find(state.economy.organizations, sim::Sector::Utilities, &sim::Organization::sector);
    ASSERT_NE(owner, state.economy.organizations.end());
    state.projects.push_back({.building = building->id, .owner = owner->id, .daysLeft = 1, .kind = sim::ProjectKind::Demolish});
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world) << world.error();
    ExpectBalanced(*world);
    const sim::StockCounts before = world->State().trade.stock;
    world->RunFor(sim::kMinutesPerDay);
    ASSERT_FALSE(world->Rooms().Find(diner)) << "the building still stands";
    const sim::Trade& trade = world->State().trade;
    for (std::size_t kind = 0; kind != sim::kItemKindCount; ++kind) {
        EXPECT_EQ(trade.stock.at(kind), before.at(kind) + trade.yesterday.kinds.at(kind).Change()) << kind;
    }
    EXPECT_GT(trade.yesterday.Of(sim::ItemKind::Plate).writtenOff, 0);
}

// FR-018, FR-020: over days of a whole city every item is accounted for, and a
// city saved at any minute goes on the same.
TEST(TradeStock, TheBooksBalanceAndASavedCityGoesOnTheSame) {
    sim::World world = sim::World::Generate({.seed = 5, .robots = 300});
    ExpectBalanced(world);
    for (int part = 0; part != 5; ++part) {
        world.RunFor(777);
        ExpectBalanced(world);
    }
    EXPECT_GT(world.State().trade.yesterday.guestsServed, 0);
    auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json) << json.error();
    auto state = sim::DeserializeWorld(*json);
    ASSERT_TRUE(state) << state.error();
    auto again = sim::World::FromState(std::move(*state));
    ASSERT_TRUE(again) << again.error();
    world.RunFor(2 * sim::kMinutesPerDay);
    again->RunFor(2 * sim::kMinutesPerDay);
    EXPECT_EQ(world.State().items, again->State().items);
    EXPECT_EQ(world.State().trade, again->State().trade);
    EXPECT_EQ(sim::SerializeWorld(world.State()), sim::SerializeWorld(again->State()));
}

TEST(TradeStock, ALoadRefusesGoodsInNoRoomAndNegativeBooks) {
    staged::Stage stage;
    const sim::EntityId shop = stage.Venue(sim::RoomKind::Shop);
    const sim::World world = stage.Build();
    ASSERT_TRUE(sim::ValidateWorldState(world.State()));
    sim::WorldState lost = world.State();
    std::ranges::find(lost.items, shop, &sim::Item::where)->where = sim::EntityId{987654321};
    EXPECT_FALSE(sim::ValidateWorldState(lost));
    sim::WorldState held = world.State();
    std::ranges::find(held.items, shop, &sim::Item::where)->place = sim::ItemPlace::Held;
    EXPECT_FALSE(sim::ValidateWorldState(held));
    sim::WorldState negative = world.State();
    negative.trade.today.Of(sim::ItemKind::Meal).used = -1;
    EXPECT_FALSE(sim::ValidateWorldState(negative));
}

}  // namespace
