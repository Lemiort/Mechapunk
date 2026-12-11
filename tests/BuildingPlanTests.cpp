// A game building as kit params, and the lot it stands on (task S, steps
// S1 and S4a).

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

#include "BuildingKit.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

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
                    // The dormitory: its own style, not dorm rooms read off
                    // a home style (task S5a).
                    sim::Building dorm{.id = sim::EntityId{id}, .kind = kind, .floors = floors};
                    dorm.style = sim::BuildingStyle::Dorm;
                    buildings.push_back(dorm);
                }
            }
        }
    }
    return buildings;
}

TEST(BuildingPlan, KeepsTheLotsFloorsAndStorey) {
    for (const sim::Building& building : Buildings()) {
        const KitParams params = PlanParamsOf(building);
        const KitParams clamped = Clamped(params);
        // The kit's params carry the building's own lot (task S4a); the
        // test buildings stand on the game's old 26 x 22.
        EXPECT_EQ(clamped.lotWidth, building.lotWidth) << RulesOf(params.style).name << " " << building.floors;
        EXPECT_EQ(clamped.lotDepth, building.lotDepth) << RulesOf(params.style).name << " " << building.floors;
        EXPECT_EQ(clamped.floors, building.floors) << RulesOf(params.style).name;
        EXPECT_FLOAT_EQ(clamped.floorHeight, 3.2F);
        EXPECT_FALSE(clamped.interiors);
    }
}

TEST(BuildingPlan, StylesFollowKindAndRooms) {
    sim::Building home{.id = sim::EntityId{3}, .kind = sim::BuildingKind::Habitat, .floors = 6};
    home.style = sim::BuildingStyle::Terraced;
    EXPECT_EQ(PlanStyleOf(home), LabStyle::Terraced);
    home.style = sim::BuildingStyle::Dorm;
    EXPECT_EQ(PlanStyleOf(home), LabStyle::Dorm);
    sim::Building work{.id = sim::EntityId{4}, .kind = sim::BuildingKind::Workplace, .floors = 6};
    work.style = sim::BuildingStyle::Setback;
    EXPECT_EQ(PlanStyleOf(work), LabStyle::OfficeTower);
    work.style = sim::BuildingStyle::Shed;
    EXPECT_EQ(PlanStyleOf(work), LabStyle::Shed);
    work.style = sim::BuildingStyle::Skyscraper;
    EXPECT_EQ(PlanStyleOf(work), LabStyle::Skyscraper);
}

bool Same(const KitPiece& a, const KitPiece& b) {
    return a.minimum == b.minimum && a.maximum == b.maximum && a.kind == b.kind && a.floor == b.floor &&
           a.ornament == b.ornament && a.facing == b.facing;
}

TEST(BuildingPlan, PiecesStayOnTheLot) {
    int buildings = 0;
    for (const sim::Building& building : Buildings()) {
        ++buildings;
        const KitParams params = PlanParamsOf(building);
        const std::vector<KitPiece> pieces = GenerateBuilding(params);
        const std::vector<KitPiece> again = GenerateBuilding(params);
        ASSERT_EQ(pieces.size(), again.size());
        for (std::size_t index = 0; index < pieces.size(); ++index) {
            ASSERT_TRUE(Same(pieces[index], again[index])) << index;
        }
        const char* name = RulesOf(params.style).name;
        // The bounds are the building's own lot (task S4a).
        const float halfW = static_cast<float>(building.lotWidth) * 0.5F;
        const float halfD = static_cast<float>(building.lotDepth) * 0.5F;
        for (const KitPiece& piece : pieces) {
            // Blade signs and their frames hang 2 m out over the pavement;
            // sills and slab edges stand out less.
            const float out = 2.0F;
            ASSERT_GE(piece.minimum.x, -halfW - out) << name << " " << building.floors;
            ASSERT_LE(piece.maximum.x, halfW + out) << name << " " << building.floors;
            ASSERT_GE(piece.minimum.z, -halfD - out) << name << " " << building.floors;
            ASSERT_LE(piece.maximum.z, halfD + out) << name << " " << building.floors;
        }
    }
}

// A building costs the view a draw per mesh and material (task S, step
// S2): no more than its materials and its ornaments' meshes, whatever its
// style, with every ornament loaded and a lit part on every third.
TEST(BuildingPlan, ABuildingDrawsOncePerMaterialAndOrnament) {
    KitMeshes meshes;
    for (std::size_t ornament = 1; ornament < static_cast<std::size_t>(kOrnaments); ++ornament) {
        meshes.bounds.at(ornament) = KitMeshBounds{};
        meshes.accent.at(ornament) = ornament % 3 == 0;
    }
    for (const sim::Building& building : Buildings()) {
        const KitParams params = PlanParamsOf(building);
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

// The lab style whose rules LotFor reads a building's lot from: the plan's
// mapping. A dormitory wears its own style (task S5a), so its lot follows
// the dorm rules.
LabStyle RulesStyleOf(sim::BuildingKind kind, sim::BuildingStyle style) {
    using enum sim::BuildingStyle;
    if (kind == sim::BuildingKind::Workplace) {
        switch (style) {
            case Shed: return LabStyle::Shed;
            case Skyscraper: return LabStyle::Skyscraper;
            case Mall: return LabStyle::Mall;
            case MiniMarket: return LabStyle::MiniMarket;
            case PoliceStation: return LabStyle::PoliceStation;
            case Hospital: return LabStyle::Hospital;
            case Warehouse: return LabStyle::Warehouse;
            case Factory: return LabStyle::Factory;
            default: return LabStyle::OfficeTower;
        }
    }
    switch (style) {
        case Dorm: return LabStyle::Dorm;
        case Slab: return LabStyle::Slab;
        case Setback: return LabStyle::Setback;
        case Terraced: return LabStyle::Terraced;
        case Gallery: return LabStyle::Gallery;
        case PointTower: return LabStyle::PointTower;
        case Skyscraper: return LabStyle::Skyscraper;
        case TwinTowers: return LabStyle::TwinTowers;
        case Shed:
        case Mall:
        case MiniMarket:
        case PoliceStation:
        case Hospital:
        case Warehouse:
        case Cinema:
        case Theater:
        case Factory: return LabStyle::Slab;
    }
    return LabStyle::Slab;
}

// Every style StyleOf gives a kind, at every floor count it gives it (dorm
// habitats are not covered here: `StyleOf` never gives the dorm style, and
// `RulesStyleOf` above maps it), is stood on a lot within the style's rules
// and the corner's 32 m, and the same building gives the same lot twice
// (rule 1).
TEST(BuildingPlan, LotFitsTheStylesRulesAndTheCorner) {
    for (const sim::BuildingKind kind : {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
        for (const std::uint32_t floors : {1U, 2U, 3U, 4U, 6U, 8U, 12U, 16U, 24U, 40U}) {
            for (std::uint64_t id = 1; id < 400; ++id) {
                const sim::BuildingStyle style = sim::StyleOf(kind, sim::EntityId{id}, floors);
                const StyleRules& rules = RulesOf(RulesStyleOf(kind, style));
                for (const double centrality : {0.0, 0.25, 0.5, 0.75, 1.0}) {
                    const Lot lot = LotFor(kind, style, floors, sim::EntityId{id}, centrality);
                    const Lot again = LotFor(kind, style, floors, sim::EntityId{id}, centrality);
                    EXPECT_EQ(lot, again) << "id " << id << " " << rules.name;
                    EXPECT_GE(lot.width, static_cast<std::uint32_t>(rules.minWidth))
                        << "id " << id << " " << rules.name;
                    EXPECT_LE(lot.width, kLotCornerMeters) << "id " << id << " " << rules.name;
                    EXPECT_GE(lot.depth, static_cast<std::uint32_t>(rules.minDepth))
                        << "id " << id << " " << rules.name;
                    EXPECT_LE(lot.depth, kLotCornerMeters) << "id " << id << " " << rules.name;
                }
            }
        }
    }
}

// A rectangle of the ground, in meters, for the overlap check.
struct Rect {
    float minX{};
    float maxX{};
    float minZ{};
    float maxZ{};
};

bool Overlaps(const Rect& a, const Rect& b) {
    return a.minX < b.maxX && b.minX < a.maxX && a.minZ < b.maxZ && b.minZ < a.maxZ;
}

// A generated city's buildings never overlap: each stands on its own lot
// in a corner of its intersection - the corners in id order, as the view
// numbers them, half a street, a pavement and half the lot from the node -
// and a node holds at most four buildings, one per corner (task S4a).
TEST(BuildingPlan, GeneratedBuildingsNeverOverlap) {
    // The corners around an intersection, as the view numbers them:
    // (+x,+z), (-x,+z), (+x,-z), (-x,-z).
    constexpr std::array<std::pair<float, float>, 4> kCorners{
        std::pair{1.0F, 1.0F}, std::pair{-1.0F, 1.0F},
        std::pair{1.0F, -1.0F}, std::pair{-1.0F, -1.0F}};
    for (const std::uint64_t seed : {11ULL, 22ULL, 33ULL}) {
        sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
        sim::EntityIdAllocator ids;
        const sim::City city = sim::GenerateCity({.residents = 250}, random, ids);
        std::map<std::uint32_t, std::uint32_t> usedSlots;
        std::map<std::uint32_t, std::vector<Rect>> lotsAt;
        for (const sim::Building& building : city.buildings) {
            const std::uint32_t slot = usedSlots[building.entrance.value]++;
            ASSERT_LT(slot, static_cast<std::uint32_t>(kCorners.size()))
                << "seed " << seed << " node " << building.entrance.value
                << " has a fifth building";
            const auto [signX, signZ] = kCorners.at(slot);
            const float halfW = static_cast<float>(building.lotWidth) * 0.5F;
            const float halfD = static_cast<float>(building.lotDepth) * 0.5F;
            const float centerX = signX * (5.0F + 1.6F + halfW);
            const float centerZ = signZ * (5.0F + 1.6F + halfD);
            lotsAt[building.entrance.value].push_back(
                Rect{centerX - halfW, centerX + halfW, centerZ - halfD, centerZ + halfD});
        }
        for (const auto& [node, lots] : lotsAt) {
            for (std::size_t first = 0; first < lots.size(); ++first) {
                for (std::size_t second = first + 1; second < lots.size(); ++second) {
                    EXPECT_FALSE(Overlaps(lots[first], lots[second]))
                        << "seed " << seed << " node " << node;
                }
            }
        }
    }
}

}  // namespace
}  // namespace mechapunk
