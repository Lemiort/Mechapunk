// REQ-357: which things a box stands for, and how a click meets it.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "GoodsLists.hpp"
#include "StoredBoxes.hpp"

using namespace mechapunk;

namespace {

constexpr sim::EntityId kPlace{7};

CartonLoad Boxes(sim::ItemKind kind, int count, std::int64_t open = 0) {
    CartonLoad load;
    for (int at = 0; at < count; ++at) {
        load.cartons.push_back({.position = {static_cast<float>(at), 0.0F, 0.0F}, .kind = kind});
    }
    if (open > 0) {
        load.cartons.back().open = open;
    }
    return load;
}

sim::StockCounts Stock(sim::ItemKind kind, std::int64_t units) {
    sim::StockCounts stock{};
    stock.at(static_cast<std::size_t>(kind)) = units;
    return stock;
}

// The boxes hold all of the stock, each thing once.
void ExpectShared(const CartonLoad& load, std::int64_t units) {
    std::vector<SeenBox> boxes = SeenBoxesOf(load, 0);
    std::ranges::sort(boxes, {}, &SeenBox::first);
    std::int64_t next = 0;
    for (const SeenBox& box : boxes) {
        EXPECT_EQ(box.first, next);
        EXPECT_GT(box.units, 0);
        next = box.first + box.units;
    }
    EXPECT_EQ(next, units);
}

}  // namespace

TEST(StoredBoxes, EveryThingInStoreIsInOneBox) {
    const std::int64_t each = InCarton(sim::ItemKind::Snack);
    CartonLoad begun = Boxes(sim::ItemKind::Snack, 3, 4);
    NumberBoxes(begun, kPlace, Stock(sim::ItemKind::Snack, (2 * each) + 4));
    ExpectShared(begun, (2 * each) + 4);
    EXPECT_EQ(begun.cartons.back().share.units, 4);
    EXPECT_TRUE(SeenBoxesOf(begun, 1).empty()) << "a hall below the open floor";

    // Fewer boxes than the stock fills: each stands for several.
    CartonLoad few = Boxes(sim::ItemKind::Snack, 3);
    NumberBoxes(few, kPlace, Stock(sim::ItemKind::Snack, 1000));
    ExpectShared(few, 1000);
}

TEST(StoredBoxes, ABottleOnTheBarIsOneThing) {
    CartonLoad load = Boxes(sim::ItemKind::Bottle, 1);
    load.bottles.resize(2);
    const std::int64_t units = 2 + InCarton(sim::ItemKind::Bottle);
    NumberBoxes(load, kPlace, Stock(sim::ItemKind::Bottle, units));
    ExpectShared(load, units);
    EXPECT_EQ(load.bottles.back().share.units, 1);
}

TEST(StoredBoxes, AnEmptyCartonIsNobodysToSelect) {
    CartonLoad load;
    load.cartons.push_back({.position = {}, .kind = std::nullopt});
    NumberBoxes(load, kPlace, {});
    EXPECT_TRUE(SeenBoxesOf(load, 0).empty());
}

TEST(StoredBoxes, AClickMeetsATurnedBoxWhereItStands) {
    const ModelSize size = ModelSizeOf(Ornament::Carton);
    ASSERT_GT(size.width, size.depth);
    const float between = (size.width + size.depth) * 0.25F;
    SeenBox box{.position = {5.0F, 1.0F, 5.0F}};
    const Ray down{.origin = {5.0F + between, 9.0F, 5.0F}, .direction = {0.0F, -1.0F, 0.0F}};
    const auto met = EntryOfBox(down, box, 1.0F);
    ASSERT_TRUE(met);
    EXPECT_NEAR(*met, 8.0F - size.height, 1e-4F);
    box.yawDegrees = 90.0F;
    EXPECT_FALSE(EntryOfBox(down, box, 1.0F)) << "its narrow side is there now";
}

TEST(StoredBoxes, ABoxListsItsOwnPartOfTheStore) {
    const std::vector<sim::Item> stored{{.kind = sim::ItemKind::Snack, .count = 8, .maker = sim::EntityId{1}},
                                        {.kind = sim::ItemKind::Snack, .count = 5, .maker = sim::EntityId{2}}};
    const std::vector<sim::Item> things = ThingsIn(stored, 6, 5);
    ASSERT_EQ(things.size(), 2U);
    EXPECT_EQ(things[0].count, 2U);
    EXPECT_EQ(things[1].count, 3U);
    EXPECT_TRUE(ThingsIn(stored, 13, 10).empty()) << "sold meanwhile";
}
