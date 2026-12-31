// Goods sold abroad: what makers send to customs and what a train takes (REQ-326).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <utility>

#include "TradeRules.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

constexpr sim::Good kMeal{sim::ItemKind::Meal};

// REQ-326, FR-024: what is too much goes to customs, and the next train pays
// its owner with money new to the city.
TEST(TradeExports, TheTrainBuysWhatLiesAtCustoms) {
    sim::World town = sim::World::Generate({.seed = 1, .robots = 30, .settings = sim::TownSettings()});
    sim::TradeRules trade(town);
    const sim::Room& customs = *town.Rooms().RoomsOfKind(sim::RoomKind::Customs).front().room;
    const auto maker = std::ranges::find_if(town.State().economy.organizations,
                                            [](const sim::Organization& each) { return each.sector == sim::Sector::Industry; });
    ASSERT_NE(maker, town.State().economy.organizations.end());
    const sim::EntityId owner = maker->id;
    trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = 10, .owner = owner,
               .place = sim::ItemPlace::Room, .where = customs.id});
    trade.StartBooks();
    const std::int64_t takes = trade.TrainTakes();
    ASSERT_EQ(takes, 2);  // One for every 25 robots.
    town.RunFor(7 * sim::kMinutesPerHour - 1);
    ASSERT_EQ(trade.Count(customs.id, kMeal), 10) << "before the first train";
    const std::int64_t before = town.FindOrganization(owner)->credits;
    trade.TrainAtCustoms();  // Not its minute.
    EXPECT_EQ(trade.Count(customs.id, kMeal), 10);
    town.Step();
    EXPECT_EQ(trade.Count(customs.id, kMeal), 10 - takes);
    const sim::GoodsBooks& books = town.State().trade.today;
    EXPECT_EQ(books.Of(sim::ItemKind::Meal).exported, takes);
    EXPECT_EQ(books.exportIncome, takes * 5 * 80 / 100);
    EXPECT_EQ(town.FindOrganization(owner)->credits, before + books.exportIncome);
    const auto paid = std::ranges::find(town.State().economy.emissions, sim::EmissionReason::Export, &sim::Emission::reason);
    ASSERT_NE(paid, town.State().economy.emissions.end());
    EXPECT_EQ(paid->amount, books.exportIncome);
}

// What a company bought at customs waits for its courier; the train takes only
// the like goods of somebody else that lie beside it.
TEST(TradeExports, TheTrainLeavesWhatWasBought) {
    sim::World built = sim::World::Generate({.seed = 1, .robots = 30, .settings = sim::TownSettings()});
    sim::WorldState state = built.State();
    state.settings.customs.exportRobotsPerUnit = 1;
    const sim::Room& diner = *built.Rooms().RoomsOfKind(sim::RoomKind::Diner).front().room;
    const sim::EntityId customs = built.Rooms().RoomsOfKind(sim::RoomKind::Customs).front().room->id;
    const auto maker = std::ranges::find_if(state.economy.organizations, [&](const sim::Organization& each) {
        return each.sector == sim::Sector::Industry && each.id != diner.owner;
    });
    ASSERT_NE(maker, state.economy.organizations.end());
    const sim::EntityId seller = maker->id;
    const sim::EntityId eater = diner.owner;
    state.trade.deliveries.push_back({.id = sim::EntityId{state.trade.nextDelivery++}, .orderedAt = state.tick, .kind = sim::ItemKind::Meal, .quality = sim::Quality::Plain,
                                      .count = 20, .from = customs, .to = diner.id, .seller = eater, .buyer = eater});
    auto town = sim::World::FromState(std::move(state));
    ASSERT_TRUE(town) << town.error();
    sim::TradeRules trade(*town);
    // The maker's lie there first.
    for (const sim::EntityId owner : {seller, eater}) {
        trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = 20, .owner = owner,
                   .place = sim::ItemPlace::Room, .where = customs});
    }
    trade.Export();
    std::map<std::uint64_t, std::uint32_t> left;
    for (const sim::Item& item : town->ItemsAt(customs)) {
        left[item.owner.value] += item.kind == sim::ItemKind::Meal ? item.count : 0;
    }
    EXPECT_EQ(left[seller.value], 0U);
    EXPECT_EQ(left[diner.owner.value], 20U);
}

// A maker sends goods abroad only when it is short of room and the city has
// enough of them.
TEST(TradeExports, OnlyAFullMakerExports) {
    sim::World town = sim::World::Generate({.seed = 1, .robots = 30, .settings = sim::TownSettings()});
    sim::TradeRules trade(town);
    const auto maker = std::ranges::find_if(town.Rooms().RoomsOfKind(sim::RoomKind::Workspace),
                                            [](const sim::RoomRef& each) { return sim::MakesGoods(*each.room); });
    ASSERT_NE(maker, town.Rooms().RoomsOfKind(sim::RoomKind::Workspace).end());
    const sim::Room& room = *maker->room;
    // Room for goods goes by its places: 200 units for every ten.
    const std::int64_t storage = town.State().settings.goods.makerStorage * ((room.capacity + 9) / 10);
    const auto exports = [&] {
        return std::ranges::count_if(town.State().trade.deliveries, [&](const sim::Delivery& each) {
            return town.Rooms().Find(each.to)->room->kind == sim::RoomKind::Customs;
        });
    };
    const auto put = [&](std::uint32_t count) {
        trade.Put({.kind = sim::ItemKind::Meal, .material = sim::Material::Synthfood, .count = count, .owner = room.owner,
                   .place = sim::ItemPlace::Room, .where = room.id});
    };
    put(static_cast<std::uint32_t>(storage / 2));
    trade.OrderExports();
    EXPECT_EQ(exports(), 0) << "it has room left";
    put(static_cast<std::uint32_t>(storage * 3 / 10));
    trade.OrderExports();
    EXPECT_EQ(exports(), 1);
    trade.OrderExports();
    EXPECT_EQ(exports(), 1) << "the next train is full";
}

}  // namespace
