// The daily figures of goods (REQ-327).

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "Staged.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/World.hpp"

namespace {

namespace sim = mechapunk::sim;

// User Story 5: what came less what went is the change in stock, on every day
// of a town that uses, makes, buys and sells goods, and the figures are the
// day's books.
TEST(StatisticsGoods, EveryDayAddsUp) {
    sim::World town = sim::World::Generate({.seed = 3, .robots = 30, .settings = sim::TownSettings()});
    std::int64_t before = 0;
    for (const std::int64_t count : town.State().trade.stock) {
        before += count;
    }
    sim::GoodsCount whole;
    for (int day = 0; day != 30; ++day) {
        town.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(town.CurrentTick()));
        const sim::DailyStats& stats = town.State().history.back();
        ASSERT_EQ(stats.goods, sim::DayOf(town.State().trade.yesterday, town.State().trade.stock));
        ASSERT_EQ(stats.goods.stock, before + stats.goods.all.Change()) << "day " << stats.day;
        std::int64_t there = 0;
        for (const sim::Item& item : town.State().items) {
            there += item.count;
        }
        // Robots have had the first minute of the new day already.
        ASSERT_EQ(sim::DayOf(town.State().trade.today, town.State().trade.stock).all.Change() + stats.goods.stock, there);
        before = stats.goods.stock;
        whole.made += stats.goods.all.made;
        whole.used += stats.goods.all.used;
        whole.sold += stats.goods.all.sold;
        whole.delivered += stats.goods.all.delivered;
    }
    EXPECT_GT(whole.made, 0);
    EXPECT_GT(whole.used, 0);
    EXPECT_GT(whole.delivered, 0);
}

// Every figure is its own.
TEST(StatisticsGoods, ADayTakesEveryFigureOfTheBooks) {
    sim::GoodsBooks books{.guestsServed = 1, .guestsUnserved = 2, .shoppers = 3, .importers = 4, .importCost = 5, .customsFees = 6,
                          .makerIncome = 7, .deliveries = 8, .deliveriesInTime = 9, .courierFees = 10, .exportIncome = 11};
    const sim::GoodsCount one{.brought = 1, .made = 2, .imported = 3, .delivered = 4, .exported = 5, .sold = 6, .used = 7, .broken = 8,
                              .scrapped = 9, .writtenOff = 10};
    books.Of(sim::ItemKind::Meal) = one;
    books.Of(sim::ItemKind::Cup) = one;
    sim::StockCounts stock{};
    stock.front() = 20;
    stock.back() = 30;
    const sim::GoodsDay want{
        .all = {.brought = 2, .made = 4, .imported = 6, .delivered = 8, .exported = 10, .sold = 12, .used = 14, .broken = 16,
                .scrapped = 18, .writtenOff = 20},
        .stock = 50, .guestsServed = 1, .guestsUnserved = 2, .shoppers = 3, .importers = 4, .importCost = 5, .customsFees = 6, .exportIncome = 11,
        .makerIncome = 7, .deliveries = 8, .deliveriesInTime = 9, .courierFees = 10};
    EXPECT_EQ(sim::DayOf(books, stock), want);
}

// What rooms should have, and what of it there is: more than enough in one
// room is no more than enough.
TEST(StatisticsGoods, WantsAreCountedAtNight) {
    staged::Stage stage;
    const sim::EntityId diner = stage.Venue(sim::RoomKind::Diner, 10);
    const sim::EntityId other = stage.Venue(sim::RoomKind::Diner, 10);
    stage.State().settings.items.mealsPerSeat = 2;
    sim::World world = stage.Build();
    sim::TradeRules trade(world);
    const auto meal = static_cast<std::size_t>(sim::ItemKind::Meal);
    for (int n = 0; n != 15; ++n) {
        static_cast<void>(trade.TakeOne(diner, {sim::ItemKind::Meal}));
    }
    trade.Night();
    EXPECT_EQ(world.State().trade.wanted.at(meal), 40);
    EXPECT_EQ(world.State().trade.ready.at(meal), 25);
    trade.Put({.kind = sim::ItemKind::Meal, .count = 100, .place = sim::ItemPlace::Room, .where = other});
    trade.Night();
    EXPECT_EQ(world.State().trade.ready.at(meal), 25) << "the other diner's do not feed this one's guests";
}

}  // namespace
