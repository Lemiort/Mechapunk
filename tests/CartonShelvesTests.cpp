// REQ-329: goods in store as standard cartons on a warehouse's racks.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <vector>

#include "CartonShelves.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"

using namespace mechapunk;

namespace {

constexpr float kFoot = 0.2F;

// Racks in a row, each turned its own way.
std::vector<KitPiece> Racks(int count) {
    std::vector<KitPiece> pieces;
    for (int index = 0; index < count; ++index) {
        const ModelSize size = ModelSizeOf(Ornament::Rack);
        const bool turned = index % 2 == 1;
        const float x = static_cast<float>(index) * 5.0F;
        KitPiece piece{.minimum = {x, kFoot, 0.0F},
                       .maximum = {x + (turned ? size.depth : size.width), kFoot + size.height, turned ? size.width : size.depth},
                       .kind = PieceKind::Furniture};
        piece.ornament = Ornament::Rack;
        piece.facing = static_cast<std::uint8_t>(index % 4);
        pieces.push_back(piece);
    }
    return pieces;
}

sim::StockCounts Stock(const std::map<sim::ItemKind, std::int64_t>& units) {
    sim::StockCounts stock{};
    for (const auto& [kind, count] : units) {
        stock.at(static_cast<std::size_t>(kind)) = count;
    }
    return stock;
}

std::int64_t Boxes(const std::vector<PlacedCarton>& cartons, sim::ItemKind kind) {
    return std::ranges::count(cartons, kind, &PlacedCarton::kind);
}

}  // namespace

TEST(CartonShelves, ACartonHoldsTenSmallThingsOrOneBigOne) {
    EXPECT_EQ(CartonsOf(sim::ItemKind::Meal, 0), 0);
    EXPECT_EQ(CartonsOf(sim::ItemKind::Meal, 1), 1);
    EXPECT_EQ(CartonsOf(sim::ItemKind::Meal, 10), 1);
    EXPECT_EQ(CartonsOf(sim::ItemKind::Meal, 11), 2);
    EXPECT_EQ(CartonsOf(sim::ItemKind::BodyPart, 3), 3);
    EXPECT_EQ(CartonsOf(sim::ItemKind::Garment, 2), 2);
}

TEST(CartonShelves, LabelsTellFoodDrinksPartsAndClothesApart) {
    const auto key = [](sim::ItemKind kind) {
        const glm::vec3 color = LabelColor(kind);
        return std::tuple{color.x, color.y, color.z};
    };
    const std::set<std::tuple<float, float, float>> colors{
        key(sim::ItemKind::Meal),  key(sim::ItemKind::Coolant),  key(sim::ItemKind::Cup),     key(sim::ItemKind::Wrench),
        key(sim::ItemKind::Baton), key(sim::ItemKind::BodyPart), key(sim::ItemKind::Garment), key(sim::ItemKind::Parcel)};
    EXPECT_EQ(colors.size(), 8U);
    EXPECT_EQ(key(sim::ItemKind::Meal), key(sim::ItemKind::Snack));
}

TEST(CartonShelves, AsManyBoxesAsTheStockFills) {
    const std::vector<PlacedCarton> cartons =
        CartonsOn(Racks(10), Stock({{sim::ItemKind::Meal, 95}, {sim::ItemKind::Cup, 2}, {sim::ItemKind::BodyPart, 7}})).cartons;
    EXPECT_EQ(Boxes(cartons, sim::ItemKind::Meal), 10);
    EXPECT_EQ(Boxes(cartons, sim::ItemKind::Cup), 1);
    EXPECT_EQ(Boxes(cartons, sim::ItemKind::BodyPart), 7);
    EXPECT_EQ(cartons.size(), 18U);
}

TEST(CartonShelves, NothingInStoreOrNoRacksMeansNoBoxes) {
    EXPECT_TRUE(CartonsOn(Racks(10), {}).cartons.empty());
    EXPECT_TRUE(CartonsOn(Racks(10), {}).pallets.empty());
    EXPECT_TRUE(CartonsOn({}, Stock({{sim::ItemKind::Meal, 95}})).cartons.empty());
}

TEST(CartonShelves, BoxesStandOnThePalletsInsideTheirRackAndApart) {
    const std::vector<KitPiece> racks = Racks(8);
    // Enough for all three levels.
    const std::vector<PlacedCarton> cartons = CartonsOn(racks, Stock({{sim::ItemKind::Meal, 3000}, {sim::ItemKind::Garment, 60}})).cartons;
    ASSERT_EQ(cartons.size(), 360U);
    const ModelSize size = ModelSizeOf(Ornament::Carton);
    std::set<int> levels;
    for (const PlacedCarton& carton : cartons) {
        levels.insert(static_cast<int>((carton.position.y - kFoot) / 1.3F));
        EXPECT_TRUE(std::ranges::any_of(racks, [&](const KitPiece& rack) {
            return carton.position.x - (size.depth * 0.5F) > rack.minimum.x && carton.position.x + (size.depth * 0.5F) < rack.maximum.x &&
                   carton.position.z - (size.depth * 0.5F) > rack.minimum.z && carton.position.z + (size.depth * 0.5F) < rack.maximum.z &&
                   carton.position.y > rack.minimum.y + 0.3F;
        })) << carton.position.x << ' ' << carton.position.y << ' ' << carton.position.z;
    }
    EXPECT_EQ(levels, (std::set{0, 1, 2}));
    for (std::size_t a = 0; a < cartons.size(); ++a) {
        for (std::size_t b = a + 1; b < cartons.size(); ++b) {
            const glm::vec3 apart = cartons[a].position - cartons[b].position;
            EXPECT_TRUE(std::abs(apart.y) > size.height - 0.001F || std::hypot(apart.x, apart.z) > size.depth) << a << ' ' << b;
        }
    }
}

TEST(CartonShelves, TheLowestPalletsFillFirst) {
    const std::vector<PlacedCarton> cartons = CartonsOn(Racks(10), Stock({{sim::ItemKind::Coolant, 800}})).cartons;
    EXPECT_EQ(cartons.size(), 80U);
    for (const PlacedCarton& carton : cartons) {
        EXPECT_LT(carton.position.y, kFoot + 1.3F);
    }
}

TEST(CartonShelves, MoreThanTheRacksHoldKeepsSomeOfEveryKind) {
    const std::vector<PlacedCarton> cartons =
        CartonsOn(Racks(2), Stock({{sim::ItemKind::Plate, 5}, {sim::ItemKind::Coolant, 100000}, {sim::ItemKind::Garment, 500}})).cartons;
    EXPECT_LE(static_cast<std::int64_t>(cartons.size()), 2 * kPalletsPerRack * kCartonsPerPallet);
    EXPECT_EQ(Boxes(cartons, sim::ItemKind::Plate), 1);
    EXPECT_GE(Boxes(cartons, sim::ItemKind::Garment), kCartonsPerPallet);
    EXPECT_GT(Boxes(cartons, sim::ItemKind::Coolant), Boxes(cartons, sim::ItemKind::Garment));
}

TEST(CartonShelves, EveryBoxIsDrawnWithItsLabel) {
    const std::vector<KitDraw> draws = CartonDraws(CartonsOn(Racks(1), Stock({{sim::ItemKind::Garment, 1}})));
    ASSERT_EQ(draws.size(), 3U);  // The pallet under it first.
    EXPECT_EQ(draws[0].ornament, Ornament::None);
    EXPECT_FLOAT_EQ(draws[0].transform.position.y + draws[0].transform.scale.y, draws[1].transform.position.y);
    EXPECT_EQ(draws[1].ornament, Ornament::Carton);
    EXPECT_FALSE(draws[1].soft);
    EXPECT_TRUE(draws[2].soft);
    EXPECT_EQ(draws[2].color, LabelColor(sim::ItemKind::Garment));
    EXPECT_EQ(draws[1].transform.position, draws[2].transform.position);
}

TEST(CartonShelves, AWarehousesPlanHasRacksForItsStock) {
    KitParams params = DefaultsOf(LabStyle::Warehouse);
    params.interiors = true;
    EXPECT_EQ(CartonsOn(GenerateBuilding(Clamped(params)), Stock({{sim::ItemKind::Snack, 1200}})).cartons.size(), 120U);
}
