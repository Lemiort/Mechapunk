// REQ-329: goods in store as standard cartons on racks and on the floor.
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

namespace {

struct Footprint {
    float x0, x1, z0, z1;
};

Footprint FootprintOf(const LoadedPallet& pallet) {
    const bool turned = pallet.yawDegrees != 0.0F;
    const float x = turned ? 0.5F : 0.575F;
    const float z = turned ? 0.575F : 0.5F;
    return {pallet.top.x - x, pallet.top.x + x, pallet.top.z - z, pallet.top.z + z};
}

RoomPlan Hall(float width, float depth) {
    return {.room = {}, .unit = {}, .minimum = {0.0F, 0.0F, 0.0F}, .maximum = {width, 3.0F, depth}, .spots = {}};
}

}  // namespace

TEST(CartonShelves, PalletsOnTheFloorStandInTheirRoomClearOfThingsPeopleAndDoors) {
    RoomPlan room = Hall(12.0F, 9.0F);
    room.spots.push_back({.position = {6.0F, 0.0F, 8.3F}});
    room.spots.push_back({.position = {2.0F, 0.0F, 8.3F}});  // Of nobody: the room has one place.
    std::vector<KitPiece> pieces;
    pieces.push_back({.minimum = {3.0F, kFoot, 3.0F}, .maximum = {5.0F, kFoot + 1.0F, 5.0F}, .kind = PieceKind::Furniture});
    pieces.push_back({.minimum = {9.0F, kFoot, 8.9F}, .maximum = {10.0F, kFoot + 2.0F, 9.0F}, .kind = PieceKind::Wall});
    pieces.back().door = true;
    const std::vector<NavPoint> way{{.position = {0.0F, 0.0F, 6.0F}}, {.position = {12.0F, 0.0F, 6.0F}}};
    const std::vector<LoadedPallet> pallets = FloorPallets(room, 1, pieces, way, {}, 0, kFoot, 100);
    ASSERT_GT(pallets.size(), 10U);
    EXPECT_GT(pallets.front().top.z, 8.0F);  // The street side first.
    const auto clear = [](const Footprint& a, const Footprint& b) { return a.x1 <= b.x0 || b.x1 <= a.x0 || a.z1 <= b.z0 || b.z1 <= a.z0; };
    for (std::size_t a = 0; a < pallets.size(); ++a) {
        const Footprint at = FootprintOf(pallets[a]);
        EXPECT_TRUE(at.x0 >= 0.0F && at.x1 <= 12.0F && at.z0 >= 0.0F && at.z1 <= 9.0F) << a;
        EXPECT_TRUE(clear(at, {3.0F, 5.0F, 3.0F, 5.0F})) << a << " in the furniture";
        EXPECT_TRUE(clear(at, {5.7F, 6.3F, 8.0F, 8.6F})) << a << " on a robot";
        EXPECT_TRUE(clear(at, {9.0F, 10.0F, 7.6F, 9.0F})) << a << " before the door";
        EXPECT_TRUE(clear(at, {0.0F, 12.0F, 5.5F, 6.5F})) << a << " in the way";
        for (std::size_t b = a + 1; b < pallets.size(); ++b) {
            EXPECT_TRUE(clear(at, FootprintOf(pallets[b]))) << a << ' ' << b;
        }
    }
    EXPECT_EQ(FloorPallets(room, 1, pieces, way, {}, 0, kFoot, 3).size(), 3U);
}

TEST(CartonShelves, PalletsStandOnlyWhereThereIsAFloor) {
    const std::vector<LabRect> drawn{{.x0 = 0.0F, .x1 = 6.0F, .z0 = 0.0F, .z1 = 9.0F}};
    const std::vector<LoadedPallet> pallets = FloorPallets(Hall(12.0F, 9.0F), 0, {}, {}, drawn, 0, kFoot, 100);
    ASSERT_FALSE(pallets.empty());
    for (const LoadedPallet& pallet : pallets) {
        EXPECT_LE(FootprintOf(pallet).x1, 6.0F);
    }
}

TEST(CartonShelves, OnTheFloorEachPalletIsFilledBeforeTheNext) {
    const std::vector<LoadedPallet> pallets = FloorPallets(Hall(12.0F, 9.0F), 0, {}, {}, {}, 0, kFoot, 6);
    const CartonLoad load = CartonsOnFloor(pallets, Stock({{sim::ItemKind::Meal, 120}, {sim::ItemKind::BodyPart, 2}}));
    EXPECT_EQ(load.pallets.size(), 3U);
    EXPECT_EQ(Boxes(load.cartons, sim::ItemKind::Meal), 12);
    EXPECT_EQ(Boxes(load.cartons, sim::ItemKind::BodyPart), 2);
    // What customs has would fill a hall: some of every kind is seen.
    const CartonLoad much = CartonsOnFloor(pallets, Stock({{sim::ItemKind::Meal, 2400}, {sim::ItemKind::Battery, 2400}}));
    EXPECT_LE(much.pallets.size(), 6U);
    EXPECT_GT(Boxes(much.cartons, sim::ItemKind::Meal), 0);
    EXPECT_GT(Boxes(much.cartons, sim::ItemKind::Battery), Boxes(much.cartons, sim::ItemKind::Meal));
}

TEST(CartonShelves, KindsShareAPalletWhenThereAreTooFew) {
    const std::vector<LoadedPallet> pallets = FloorPallets(Hall(12.0F, 9.0F), 0, {}, {}, {}, 0, kFoot, 2);
    const CartonLoad load = CartonsOnFloor(
        pallets, Stock({{sim::ItemKind::Meal, 40}, {sim::ItemKind::Snack, 40}, {sim::ItemKind::Cup, 40}, {sim::ItemKind::BodyPart, 3}}));
    EXPECT_EQ(load.pallets.size(), 2U);
    EXPECT_EQ(load.cartons.size(), 15U);
    EXPECT_EQ(Boxes(load.cartons, sim::ItemKind::BodyPart), 3);
}

TEST(CartonShelves, EmptyCartonsHaveNoLabel) {
    const std::vector<LoadedPallet> pallets = FloorPallets(Hall(12.0F, 9.0F), 0, {}, {}, {}, 0, kFoot, 6);
    const CartonLoad load = EmptyCartons(pallets, 12);
    EXPECT_EQ(load.cartons.size(), 12U);
    EXPECT_EQ(load.pallets.size(), 2U);
    EXPECT_TRUE(std::ranges::none_of(CartonDraws(load), &KitDraw::soft));
    EXPECT_TRUE(EmptyCartons(pallets, 0).pallets.empty());
}


// REQ-348: no box stands on one that is open.
TEST(CartonShelves, OnAPalletTheBegunCartonIsOneOnTop) {
    const std::vector<LoadedPallet> pallets{{.top = {0.0F, 0.14F, 0.0F}}};
    sim::StockCounts stock{};
    stock.at(static_cast<std::size_t>(sim::ItemKind::Snack)) = 33;
    stock.at(static_cast<std::size_t>(sim::ItemKind::Coolant)) = 31;
    const CartonLoad load = CartonsOnFloor(pallets, stock);
    ASSERT_EQ(load.cartons.size(), 8U);
    int open = 0;
    for (const PlacedCarton& one : load.cartons) {
        if (one.open == 0) {
            continue;
        }
        ++open;
        EXPECT_EQ(one.open, stock.at(static_cast<std::size_t>(one.kind.value())) % 10);
        for (const PlacedCarton& other : load.cartons) {
            const glm::vec3 up = other.position - one.position;
            EXPECT_FALSE(up.y > 0.1F && std::abs(up.x) < 0.1F && std::abs(up.z) < 0.1F);
        }
    }
    EXPECT_EQ(open, 1) << "the four below are under the other kind's";
}
