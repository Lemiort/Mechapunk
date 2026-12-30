// The rows of the goods tables in the inspector (REQ-322).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "GoodsLists.hpp"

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

}  // namespace
