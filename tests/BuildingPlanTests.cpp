// A game building as kit params, and the lot it stands on (task S, steps
// S1 and S4a).

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "BuildingKit.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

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

// REQ-111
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

// REQ-112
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

// REQ-115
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
// REQ-117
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

// Every style StyleOf gives a kind, at every floor count it gives it, and a
// dormitory of each, is stood on a lot within its drawn style's rules and,
// for a habitat, its interior's (`HabitatInteriorStyle`: the plan must stand
// inside the shell), and the same building gives the same lot twice (rule 1).
// REQ-123
TEST(BuildingPlan, LotFitsTheStylesRules) {
    const auto within = [](const Lot& lot, const StyleRules& rules, const std::string& where) {
        EXPECT_GE(lot.width, static_cast<std::uint32_t>(rules.minWidth)) << where;
        EXPECT_LE(lot.width, static_cast<std::uint32_t>(std::max(rules.minWidth, rules.maxWidth))) << where;
        EXPECT_GE(lot.depth, static_cast<std::uint32_t>(rules.minDepth)) << where;
        EXPECT_LE(lot.depth, static_cast<std::uint32_t>(std::max(rules.minDepth, rules.maxDepth))) << where;
    };
    for (const sim::BuildingKind kind : {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
        for (const std::uint32_t floors : {1U, 2U, 3U, 4U, 6U, 8U, 12U, 16U, 24U, 40U}) {
            for (std::uint64_t id = 1; id < 400; ++id) {
                const sim::BuildingStyle style = sim::StyleOf(kind, sim::EntityId{id}, floors);
                for (const char* name : {"Hab Block 1", "Dormitory 1"}) {
                    const sim::Building building{.id = sim::EntityId{id}, .name = name, .kind = kind,
                                                 .floors = floors, .style = style};
                    for (const double centrality : {0.0, 0.5, 1.0}) {
                        const Lot lot = LotFor(building, centrality);
                        const std::string where = std::string(name) + " id " + std::to_string(id);
                        EXPECT_EQ(lot, LotFor(building, centrality)) << where;
                        within(lot, RulesOf(PlanStyleOf(building)), where);
                        if (kind == sim::BuildingKind::Habitat) {
                            within(lot, RulesOf(HabitatInteriorStyle(building)), where);
                        }
                    }
                }
            }
        }
    }
}

// The lot is drawn from the building's id and place, never its height, so a
// building that grows keeps it.
// REQ-123
TEST(BuildingPlan, ALotDoesNotFollowTheFloors) {
    std::set<std::uint32_t> widths;
    for (std::uint64_t id = 1; id <= 200; ++id) {
        sim::Building building{.id = sim::EntityId{id}, .kind = sim::BuildingKind::Habitat,
                               .floors = 2, .style = sim::BuildingStyle::Slab};
        const Lot low = LotFor(building, 0.5);
        widths.insert(low.width);
        for (const std::uint32_t floors : {3U, 8U, 20U, 40U}) {
            building.floors = floors;
            EXPECT_EQ(LotFor(building, 0.5), low) << "id " << id << " floors " << floors;
        }
    }
    EXPECT_GT(widths.size(), 5U);
}

// The old test, kept for the workplaces' and plain habitats' drawn style.
TEST(BuildingPlan, LotFitsTheDrawnStylesRules) {
    for (const sim::BuildingKind kind : {sim::BuildingKind::Habitat, sim::BuildingKind::Workplace}) {
        for (const std::uint32_t floors : {1U, 2U, 3U, 4U, 6U, 8U, 12U, 16U, 24U, 40U}) {
            for (std::uint64_t id = 1; id < 400; ++id) {
                const sim::BuildingStyle style = sim::StyleOf(kind, sim::EntityId{id}, floors);
                const StyleRules& rules = RulesOf(RulesStyleOf(kind, style));
                const sim::Building building{.id = sim::EntityId{id}, .kind = kind, .style = style};
                for (const double centrality : {0.0, 0.25, 0.5, 0.75, 1.0}) {
                    const Lot lot = LotFor(building, centrality);
                    const Lot again = LotFor(building, centrality);
                    EXPECT_EQ(lot, again) << "id " << id << " " << rules.name;
                    EXPECT_GE(lot.width, static_cast<std::uint32_t>(rules.minWidth))
                        << "id " << id << " " << rules.name;
                    EXPECT_LE(lot.width, static_cast<std::uint32_t>(std::max(rules.minWidth, rules.maxWidth))) << "id " << id << " " << rules.name;
                    EXPECT_GE(lot.depth, static_cast<std::uint32_t>(rules.minDepth))
                        << "id " << id << " " << rules.name;
                    EXPECT_LE(lot.depth, static_cast<std::uint32_t>(std::max(rules.minDepth, rules.maxDepth))) << "id " << id << " " << rules.name;
                }
            }
        }
    }
}

// No corner cap (task X, D4 of X8): an apartment slab may stand on a lot
// wider than the old corner's 32 m.
// REQ-172
TEST(BuildingPlan, ASlabsLotMayPassTheOldCorner) {
    std::uint32_t widest = 0;
    for (std::uint64_t id = 1; id <= 200; ++id) {
        for (const double centrality : {0.0, 1.0}) {
            const sim::Building slab{.id = sim::EntityId{id}, .kind = sim::BuildingKind::Habitat,
                                     .style = sim::BuildingStyle::Slab};
            widest = std::max(widest, LotFor(slab, centrality).width);
        }
    }
    EXPECT_GT(widest, 32U);
}

// A generated city's buildings never overlap: each stands on its own
// frontage's lot (task X, step X7c2) - `LotRect` over the frontage's width
// and depth - and no two lots share a cell of the 1 m land grid, the proof
// `LandMap::Fits` gave where each building was made, checked here pairwise
// with `Overlaps`.
TEST(BuildingPlan, GeneratedBuildingsNeverOverlap) {
    for (const std::uint64_t seed : {11ULL, 22ULL, 33ULL}) {
        sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
        sim::EntityIdAllocator ids;
        const sim::City city = sim::GenerateCity({.residents = 250}, random, ids);
        std::vector<sim::LandRect> lots;
        lots.reserve(city.buildings.size());
        for (const sim::Building& building : city.buildings) {
            ASSERT_TRUE(building.frontage.IsSet())
                << "seed " << seed << " " << building.name;
            lots.push_back(sim::LotRect(city, building.frontage,
                                        building.lotWidth, building.lotDepth));
        }
        for (std::size_t first = 0; first < lots.size(); ++first) {
            for (std::size_t second = first + 1; second < lots.size(); ++second) {
                EXPECT_FALSE(sim::Overlaps(lots[first], lots[second]))
                    << "seed " << seed;
            }
        }
    }
}

}  // namespace
}  // namespace mechapunk
