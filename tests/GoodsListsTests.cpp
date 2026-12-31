// The rows of the goods tables in the inspector (REQ-322).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "GoodsLists.hpp"
#include "mechapunk/sim/City.hpp"

namespace {

namespace sim = mechapunk::sim;

TEST(GoodsLists, LikeThingsShareARowAndWornOnesHaveNone) {
    const std::vector<sim::Item> items{
        {.kind = sim::ItemKind::Cup, .count = 3, .condition = 800},
        {.kind = sim::ItemKind::Plate, .count = 4},
        {.kind = sim::ItemKind::Cup, .count = 2, .condition = 500},
        {.kind = sim::ItemKind::Cup, .quality = sim::Quality::Fine},
        {.kind = sim::ItemKind::Snack, .count = 0},
        {.kind = sim::ItemKind::Garment, .place = sim::ItemPlace::Worn, .design = "Hat"},
        {.kind = sim::ItemKind::BodyPart, .design = "left hand"},
    };
    const std::vector<mechapunk::GoodsRow> rows = mechapunk::GoodsRows(items);
    ASSERT_EQ(rows.size(), 4U);
    EXPECT_EQ(rows[0].name, "Plate");
    EXPECT_EQ(rows[0].count, 4);
    EXPECT_EQ(rows[1].name, "Cup");
    EXPECT_EQ(rows[1].count, 5);
    EXPECT_EQ(rows[1].condition, 500);
    EXPECT_EQ(rows[2].name, "Fine cup");
    EXPECT_EQ(rows[3].name, "Left hand");
}

// REQ-324
TEST(GoodsLists, ARowNamesTheMakerOfItsNewestThing) {
    const std::vector<sim::Item> items{
        {.kind = sim::ItemKind::Meal, .count = 3, .maker = sim::EntityId{7}, .madeAt = 100},
        {.kind = sim::ItemKind::Meal, .count = 2, .maker = sim::EntityId{8}, .madeAt = 200},
        {.kind = sim::ItemKind::Meal},
        {.kind = sim::ItemKind::Plate},
    };
    const std::vector<mechapunk::GoodsRow> rows = mechapunk::GoodsRows(items);
    ASSERT_EQ(rows.size(), 2U);
    EXPECT_FALSE(rows[0].maker.IsValid());
    EXPECT_EQ(rows[1].count, 6);
    EXPECT_EQ(rows[1].maker, sim::EntityId{8});
    EXPECT_EQ(rows[1].madeAt, 200U);
}

// REQ-324
TEST(GoodsLists, ABatchSaysHowFarItIs) {
    sim::SimSettings settings;
    sim::Batch batch{.kind = sim::ItemKind::Meal, .units = 40, .minutesDone = 80};
    EXPECT_EQ(mechapunk::BatchText(batch, settings), "40 x meal, 25% done");
    settings.goods.workPercent = 200;
    EXPECT_EQ(mechapunk::BatchText(batch, settings), "40 x meal, 12% done");
    batch.units = 0;
    EXPECT_TRUE(mechapunk::BatchText(batch, settings).starts_with("nothing"));
}

// REQ-330
TEST(GoodsLists, AWarehouseSaysHowItsBusinessGoes) {
    const sim::GoodsSettings goods;
    sim::Room room;
    room.capacity = 8;
    sim::WarehouseBooks books{.yesterday = {.sales = 5400, .income = 900, .wages = 500, .fees = 100}, .profitAverage = 250};
    ASSERT_EQ(mechapunk::WarehouseLines(books, room, goods).size(), 1U) << "nothing to say of its first day yet";
    EXPECT_EQ(mechapunk::WarehouseLines(books, room, goods).front(), "32 racks, room for 1536 cartons");
    books.nights = 3;
    EXPECT_NE(mechapunk::WarehouseLines(books, room, goods).at(1).find("900 cr earned on 5400 cr of sales, 500 cr wages, 100 cr couriers"), std::string::npos);
    books.lossNights = 4;
    EXPECT_TRUE(mechapunk::WarehouseLines(books, room, goods).at(2).starts_with("Losing money for 4 of the 21 nights"));
    books.closing = true;
    EXPECT_TRUE(mechapunk::WarehouseLines(books, room, goods).at(2).starts_with("Closing"));
}

// REQ-323
TEST(GoodsLists, CustomsListsWhatItSellsWithTheFee) {
    const sim::SimSettings settings;
    sim::StockCounts shelf{};
    shelf.at(static_cast<std::size_t>(sim::ItemKind::Battery)) = 7;
    const std::vector<mechapunk::CustomsRow> rows = mechapunk::CustomsRows(shelf, settings);
    const auto battery = std::ranges::find(rows, "Battery", &mechapunk::CustomsRow::name);
    ASSERT_NE(battery, rows.end());
    EXPECT_EQ(battery->count, 7);
    EXPECT_EQ(battery->fee, 12);
    EXPECT_EQ(battery->price, 72);
    EXPECT_TRUE(std::ranges::contains(rows, "Meal", &mechapunk::CustomsRow::name)) << "sold out, but listed";
    EXPECT_FALSE(std::ranges::contains(rows, "Pistol", &mechapunk::CustomsRow::name));
}

// REQ-327
TEST(GoodsLists, TheShortestKindComesFirst) {
    sim::Trade trade;
    const auto at = [](sim::ItemKind kind) { return static_cast<std::size_t>(kind); };
    trade.wanted.at(at(sim::ItemKind::Plate)) = 100;
    trade.ready.at(at(sim::ItemKind::Plate)) = 50;
    trade.wanted.at(at(sim::ItemKind::Meal)) = 100;
    trade.ready.at(at(sim::ItemKind::Meal)) = 49;
    trade.yesterday.Of(sim::ItemKind::Meal) = {.made = 7, .imported = 6, .exported = 1, .used = 5, .broken = 4};
    trade.stock.at(at(sim::ItemKind::Pistol)) = 3;
    const std::vector<mechapunk::KindRow> rows = mechapunk::KindRows(trade);
    ASSERT_EQ(rows.size(), 3U);
    EXPECT_EQ(rows[0].name, "Meal");
    EXPECT_TRUE(rows[0].isShort);
    EXPECT_EQ(rows[0].made, 7);
    EXPECT_EQ(rows[0].imported, 6);
    EXPECT_EQ(rows[0].gone, 9);
    EXPECT_EQ(rows[0].exported, 1);
    EXPECT_EQ(rows[1].name, "Plate");
    EXPECT_FALSE(rows[1].isShort);
    EXPECT_EQ(rows[2].name, "Pistol");
    EXPECT_EQ(rows[2].stock, 3);
    EXPECT_FALSE(rows[2].readyPercent.has_value()) << "no room wants any";
}

// REQ-325
TEST(GoodsLists, DeliveriesOnTheirWayComeFirst) {
    const std::vector<sim::Delivery> deliveries{
        {.kind = sim::ItemKind::Meal, .count = 12, .from = sim::EntityId{1}, .to = sim::EntityId{2}},
        {.kind = sim::ItemKind::BodyPart, .design = "left hand", .count = 2, .state = sim::DeliveryState::Carrying, .courier = sim::EntityId{9}},
        {.kind = sim::ItemKind::Cup, .count = 3, .state = sim::DeliveryState::Collecting, .courier = sim::EntityId{8}},
    };
    const std::vector<mechapunk::DeliveryRow> rows = mechapunk::DeliveryRows(deliveries);
    ASSERT_EQ(rows.size(), 3U);
    EXPECT_EQ(rows[0].what, "2 x left hand");
    EXPECT_EQ(rows[0].courier, sim::EntityId{9});
    EXPECT_EQ(rows[1].state, "is being collected");
    EXPECT_EQ(rows[2].what, "12 x meal");
    EXPECT_EQ(rows[2].to, sim::EntityId{2});
    EXPECT_FALSE(rows[2].courier.IsValid());
}

// REQ-328
TEST(GoodsLists, ABackpackSaysHowFullItIs) {
    std::vector<sim::Item> goods{{.kind = sim::ItemKind::Garment, .place = sim::ItemPlace::Worn}};
    EXPECT_EQ(mechapunk::BackpackText(goods, 40), "The backpack is empty.");
    goods.push_back({.kind = sim::ItemKind::Meal, .count = 12, .place = sim::ItemPlace::Held});
    EXPECT_EQ(mechapunk::BackpackText(goods, 40), "The backpack is 30% full.");
    goods.back().count = 90;  // One large delivery may be more than a load.
    EXPECT_EQ(mechapunk::BackpackText(goods, 40), "The backpack is 100% full.");
}

}  // namespace
