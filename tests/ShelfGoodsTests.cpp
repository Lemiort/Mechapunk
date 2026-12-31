// REQ-334: the goods of a room on its own shelves.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <numeric>
#include <vector>

#include "ShelfGoods.hpp"

using namespace mechapunk;

namespace {

constexpr LabRect kRoom{0.0F, 10.0F, 0.0F, 10.0F};

KitPiece Piece(Ornament ornament, float x, float z) {
    const ModelSize size = ModelSizeOf(ornament);
    KitPiece piece{};
    piece.minimum = {x - (size.width * 0.5F), 0.0F, z - (size.depth * 0.5F)};
    piece.maximum = {x + (size.width * 0.5F), size.height, z + (size.depth * 0.5F)};
    piece.kind = PieceKind::Furniture;
    piece.ornament = ornament;
    return piece;
}

std::int64_t& Of(sim::StockCounts& stock, sim::ItemKind kind) { return stock.at(static_cast<std::size_t>(kind)); }

}  // namespace

TEST(ShelfGoods, AShelfHoldsTwelveCartonsWithinItsSides) {
    const std::vector<KitPiece> pieces{Piece(Ornament::ShopShelf, 5.0F, 5.0F), Piece(Ornament::ShopShelf, 15.0F, 5.0F)};
    const std::vector<PlacedCarton> places = ShelfPlaces(pieces, kRoom, 0);
    ASSERT_EQ(places.size(), 12U) << "the shelf in the next room is not this room's";
    const ModelSize size = ModelSizeOf(Ornament::Carton);
    for (const PlacedCarton& place : places) {
        EXPECT_GE(place.position.x - (size.width * 0.5F), pieces[0].minimum.x);
        EXPECT_LE(place.position.x + (size.width * 0.5F), pieces[0].maximum.x);
    }
    EXPECT_TRUE(ShelfPlaces(pieces, kRoom, 1).empty());
}

TEST(ShelfGoods, ShelvesShowTheStockAndNothingElse) {
    const std::vector<PlacedCarton> places = ShelfPlaces(std::vector{Piece(Ornament::ShopShelf, 5.0F, 5.0F)}, kRoom, 0);
    sim::StockCounts none{};
    EXPECT_TRUE(FillShelves(places, none).cartons.empty());

    sim::StockCounts some{};
    Of(some, sim::ItemKind::Snack) = 25;
    const CartonLoad load = FillShelves(places, some);
    EXPECT_EQ(std::ssize(load.cartons), CartonsOf(sim::ItemKind::Snack, 25));
    EXPECT_EQ(some, sim::StockCounts{}) << "all of it is on the shelf";
}

TEST(ShelfGoods, AFullShelfShowsEveryKindAndLeavesTheRest) {
    const std::vector<PlacedCarton> places = ShelfPlaces(std::vector{Piece(Ornament::ShopShelf, 5.0F, 5.0F)}, kRoom, 0);
    sim::StockCounts much{};
    Of(much, sim::ItemKind::Snack) = 300;
    Of(much, sim::ItemKind::Coolant) = 100;
    const CartonLoad load = FillShelves(places, much);
    EXPECT_EQ(load.cartons.size(), 12U);
    EXPECT_EQ(std::ranges::count(load.cartons, sim::ItemKind::Coolant, &PlacedCarton::kind), 3);
    EXPECT_EQ(Of(much, sim::ItemKind::Snack) + Of(much, sim::ItemKind::Coolant), 400 - 120);
}

TEST(ShelfGoods, ABackBarShowsABottleForEachOfTheBars) {
    const std::vector<KitPiece> pieces{Piece(Ornament::BarShelf, 5.0F, 5.0F)};
    sim::StockCounts stock{};
    Of(stock, sim::ItemKind::Bottle) = 7;
    EXPECT_EQ(FillBackBars(pieces, kRoom, 0, stock).bottles.size(), 7U);
    EXPECT_EQ(Of(stock, sim::ItemKind::Bottle), 0);
    Of(stock, sim::ItemKind::Bottle) = 100;
    const CartonLoad full = FillBackBars(pieces, kRoom, 0, stock);
    EXPECT_EQ(std::ssize(full.bottles) + Of(stock, sim::ItemKind::Bottle), 100);
    for (const PlacedBottle& bottle : full.bottles) {
        EXPECT_GT(bottle.position.x, pieces[0].minimum.x);
        EXPECT_LT(bottle.position.x, pieces[0].maximum.x);
    }
}
