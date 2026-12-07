// A game building as kit params (task S, step S1).

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <set>
#include <tuple>

#include "BuildingKit.hpp"
#include "GameKit.hpp"
#include "Interior.hpp"
#include "KitLook.hpp"
#include "Plates.hpp"
#include "mechapunk/sim/BuildingForm.hpp"
#include "mechapunk/sim/City.hpp"

namespace mechapunk {
namespace {

// One building of each kind, style and floor count StyleOf gives, from 1 to
// 40 floors (a sample of the counts, to keep the test quick), with a dorm
// habitat of each count too.
std::vector<sim::Building> Buildings() {
    std::vector<sim::Building> buildings;
    std::set<std::tuple<int, int, std::uint32_t>> seen;
    for (const sim::BuildingKind kind : {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
        for (const std::uint32_t floors : {1U, 2U, 3U, 4U, 6U, 8U, 12U, 16U, 24U, 40U}) {
            for (std::uint64_t id = 1; id < 400; ++id) {
                const sim::BuildingStyle style = sim::StyleOf(kind, sim::EntityId{id}, floors);
                if (!seen.insert({static_cast<int>(kind), static_cast<int>(style), floors}).second) {
                    continue;
                }
                sim::Building building{.id = sim::EntityId{id}, .kind = kind, .floors = floors};
                building.style = style;
                buildings.push_back(building);
                if (kind == sim::BuildingKind::Habitat && floors > 1 &&
                    style == sim::BuildingStyle::Slab) {
                    sim::Room dorm{.floor = 1, .apartmentClass = sim::ApartmentClass::Dorm};
                    building.rooms.push_back(dorm);
                    buildings.push_back(building);
                }
            }
        }
    }
    return buildings;
}

TEST(GameKit, KeepsTheGamesLotFloorsAndStorey) {
    for (const sim::Building& building : Buildings()) {
        const KitParams params = KitOf(building);
        const KitParams clamped = Clamped(params);
        EXPECT_EQ(clamped.lotWidth, 26) << RulesOf(params.style).name << " " << building.floors;
        EXPECT_EQ(clamped.lotDepth, 22) << RulesOf(params.style).name << " " << building.floors;
        EXPECT_EQ(clamped.floors, building.floors) << RulesOf(params.style).name;
        EXPECT_EQ(clamped.floorHeight, kFloorHeightMeters);
        EXPECT_FALSE(clamped.interiors);
    }
}

TEST(GameKit, StylesFollowKindAndRooms) {
    sim::Building home{.id = sim::EntityId{3}, .kind = sim::BuildingKind::Habitat, .floors = 6};
    home.style = sim::BuildingStyle::Terraced;
    EXPECT_EQ(LabStyleOf(home), LabStyle::Terraced);
    home.rooms.push_back({.floor = 1, .apartmentClass = sim::ApartmentClass::Dorm});
    EXPECT_EQ(LabStyleOf(home), LabStyle::Dorm);
    sim::Building work{.id = sim::EntityId{4}, .kind = sim::BuildingKind::Workplace, .floors = 6};
    work.style = sim::BuildingStyle::Setback;
    EXPECT_EQ(LabStyleOf(work), LabStyle::OfficeTower);
    work.style = sim::BuildingStyle::Shed;
    EXPECT_EQ(LabStyleOf(work), LabStyle::Shed);
    work.style = sim::BuildingStyle::Skyscraper;
    EXPECT_EQ(LabStyleOf(work), LabStyle::Skyscraper);
}

bool Same(const KitPiece& a, const KitPiece& b) {
    return a.minimum == b.minimum && a.maximum == b.maximum && a.kind == b.kind && a.floor == b.floor &&
           a.ornament == b.ornament && a.facing == b.facing;
}

TEST(GameKit, PiecesStayOnTheLotAndTheDoorAtTheLobby) {
    int portals = 0;
    int buildings = 0;
    for (const sim::Building& building : Buildings()) {
        ++buildings;
        const KitParams params = KitOf(building);
        const std::vector<KitPiece> pieces = GenerateBuilding(params);
        const std::vector<KitPiece> again = GenerateBuilding(params);
        ASSERT_EQ(pieces.size(), again.size());
        for (std::size_t index = 0; index < pieces.size(); ++index) {
            ASSERT_TRUE(Same(pieces[index], again[index])) << index;
        }
        const char* name = RulesOf(params.style).name;
        for (const KitPiece& piece : pieces) {
            // Blade signs and their frames hang 2 m out over the pavement;
            // sills, slab edges and portals stand out less.
            const float out = 2.0F;
            ASSERT_GE(piece.minimum.x, -13.0F - out) << name << " " << building.floors;
            ASSERT_LE(piece.maximum.x, 13.0F + out) << name << " " << building.floors;
            ASSERT_GE(piece.minimum.z, -11.0F - out) << name << " " << building.floors;
            ASSERT_LE(piece.maximum.z, 11.0F + out) << name << " " << building.floors;
        }
        const float door = CoreMiddle(sim::CoreOf(building.style));
        for (const KitPiece& piece : pieces) {
            if (piece.ornament == Ornament::Portal) {
                ++portals;
                EXPECT_NEAR((piece.minimum.x + piece.maximum.x) * 0.5F, door, 0.5F)
                    << name << " " << building.floors;
            }
        }
    }
    EXPECT_GT(portals, buildings / 4) << "the homes' fronts have their portals";
}

// A building costs the view a draw per mesh and material (task S, step
// S2): no more than its materials and its ornaments' meshes, whatever its
// style, with every ornament loaded and a lit part on every third.
TEST(GameKit, ABuildingDrawsOncePerMaterialAndOrnament) {
    KitMeshes meshes;
    for (std::size_t ornament = 1; ornament < static_cast<std::size_t>(kOrnaments); ++ornament) {
        meshes.bounds.at(ornament) = KitMeshBounds{};
        meshes.accent.at(ornament) = ornament % 3 == 0;
    }
    for (const sim::Building& building : Buildings()) {
        const KitParams params = KitOf(building);
        const std::vector<KitPiece> pieces = GenerateBuilding(params);
        const std::vector<KitDraw> draws = LookOf(pieces, params.seed, meshes);
        using Look = std::tuple<float, float, float, float, float, float>;
        std::set<std::tuple<int, bool, Look>> batches;
        std::set<Look> materials;
        std::set<std::pair<int, bool>> ornaments;
        for (const KitDraw& draw : draws) {
            const Look look{draw.color.x, draw.color.y, draw.color.z, draw.glow.x, draw.glow.y, draw.glow.z};
            batches.insert({static_cast<int>(draw.ornament), draw.accent, look});
            materials.insert(look);
            if (draw.ornament != Ornament::None) {
                ornaments.insert({static_cast<int>(draw.ornament), draw.accent});
            }
        }
        EXPECT_LE(batches.size(), materials.size() + ornaments.size())
            << RulesOf(params.style).name << " " << building.floors;
        EXPECT_LE(batches.size(), 40U) << RulesOf(params.style).name << " " << building.floors;
    }
}

}  // namespace
}  // namespace mechapunk
