// Interiors of the building lab's homes (LabInterior.hpp): on every lot
// a home style accepts, each floor is cut into a core, a corridor and units
// that do not overlap, fill the floor, and meet the facade between windows.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "BuildingKit.hpp"
#include "LabInterior.hpp"

using mechapunk::KitParams;
using mechapunk::LabRect;
using mechapunk::LabSpace;
using mechapunk::LabStyle;

namespace {

constexpr float kTolerance = 0.01F;

bool Overlap(const LabRect& a, const LabRect& b) {
    return a.x0 < b.x1 - kTolerance && b.x0 < a.x1 - kTolerance && a.z0 < b.z1 - kTolerance && b.z0 < a.z1 - kTolerance;
}

bool Inside(const LabRect& inner, const LabRect& outer) {
    return inner.x0 >= outer.x0 - kTolerance && inner.x1 <= outer.x1 + kTolerance && inner.z0 >= outer.z0 - kTolerance &&
           inner.z1 <= outer.z1 + kTolerance;
}

float Area(const LabRect& rect) { return rect.Width() * rect.Depth(); }

void ExpectSound(const KitParams& raw, const char* what) {
    const KitParams params = mechapunk::Clamped(raw);
    const auto interior = mechapunk::PlanInterior(params);
    ASSERT_EQ(interior.floors.size(), params.floors) << what;
    const LabRect firstCore = interior.floors.front().core;
    for (const auto& plan : interior.floors) {
        std::vector<LabRect> spaces{plan.core};
        if (plan.corridor) {
            spaces.push_back({plan.inside.x0, plan.inside.x1, plan.corridorZ0, plan.corridorZ1});
        }
        // The core stands at the same place on every floor.
        EXPECT_NEAR(plan.core.x0, firstCore.x0, kTolerance) << what;
        EXPECT_NEAR(plan.core.x1, firstCore.x1, kTolerance) << what;
        EXPECT_GE(plan.core.Width(), 6.0F) << what;
        EXPECT_GE(plan.core.Depth(), 3.5F) << what;
        for (const auto& unit : plan.units) {
            EXPECT_TRUE(Inside(unit.rect, plan.inside)) << what << " floor " << plan.floor;
            EXPECT_GE(unit.rect.Depth(), 3.5F) << what;
            EXPECT_GT(unit.doorX, unit.rect.x0) << what;
            EXPECT_LT(unit.doorX, unit.rect.x1) << what;
            // Party walls stand on bay lines, or the unit runs to the outside wall.
            for (const float x : {unit.rect.x0, unit.rect.x1}) {
                const bool face = std::abs(x - plan.inside.x0) < kTolerance || std::abs(x - plan.inside.x1) < kTolerance;
                const bool bay = std::ranges::any_of(plan.bayLines, [&](float line) { return std::abs(line - x) < kTolerance; });
                EXPECT_TRUE(face || bay) << what << " x " << x;
            }
            if (params.style == LabStyle::Dorm) {
                EXPECT_TRUE(unit.kind == LabSpace::DormRoom || unit.kind == LabSpace::Shop || unit.kind == LabSpace::Lobby) << what;
            }
            spaces.push_back(unit.rect);
        }
        float area = 0.0F;
        for (std::size_t a = 0; a < spaces.size(); ++a) {
            area += Area(spaces[a]);
            for (std::size_t b = a + 1; b < spaces.size(); ++b) {
                EXPECT_FALSE(Overlap(spaces[a], spaces[b])) << what << " floor " << plan.floor << " spaces " << a << ", " << b;
            }
        }
        // Nothing of the floor is left over.
        EXPECT_NEAR(area, Area(plan.inside), 0.5F) << what << " floor " << plan.floor;
    }
    const bool lobby = std::ranges::any_of(interior.floors.front().units, [](const auto& unit) { return unit.kind == LabSpace::Lobby; });
    EXPECT_EQ(lobby, mechapunk::RulesOf(params.style).shopfront) << what;
}

}  // namespace

TEST(LabInterior, EveryHomeIsCutCleanlyOnEveryLot) {
    for (const auto style : {LabStyle::Dorm, LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced, LabStyle::Gallery}) {
        const auto& rules = mechapunk::RulesOf(style);
        for (int size = 0; size < 3; ++size) {
            for (std::uint64_t seed = 1; seed <= 4; ++seed) {
                KitParams params = mechapunk::DefaultsOf(style);
                params.seed = seed;
                if (size != 1) {
                    params.lotWidth = size == 0 ? rules.minWidth : rules.maxWidth;
                    params.lotDepth = size == 0 ? rules.minDepth : rules.maxDepth;
                    params.floors = size == 0 ? rules.minFloors : rules.maxFloors;
                }
                ExpectSound(params, rules.name);
            }
        }
    }
}

TEST(LabInterior, BlocksHaveCornerFlatsAndADormHasRooms) {
    const auto slab = mechapunk::PlanInterior(mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Slab)));
    const auto& upper = slab.floors.at(2);
    const auto flats = std::ranges::count_if(upper.units, [](const auto& unit) { return unit.kind == LabSpace::Flat; });
    EXPECT_GE(flats, 2);
    const auto dorm = mechapunk::PlanInterior(mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Dorm)));
    EXPECT_GT(std::ranges::count_if(dorm.floors.at(1).units, [](const auto& unit) { return unit.kind == LabSpace::DormRoom; }), 6);
}

TEST(LabInterior, OnlyHomesHaveInteriors) {
    EXPECT_TRUE(mechapunk::PlanInterior(mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Skyscraper))).floors.empty());
    KitParams params = mechapunk::DefaultsOf(LabStyle::Slab);
    const auto with = mechapunk::GenerateBuilding(params);
    params.interiors = false;
    const auto without = mechapunk::GenerateBuilding(params);
    EXPECT_GT(std::ranges::count(with, mechapunk::PieceKind::Partition, &mechapunk::KitPiece::kind), 50);
    EXPECT_EQ(std::ranges::count(without, mechapunk::PieceKind::Partition, &mechapunk::KitPiece::kind), 0);
}

TEST(LabInterior, EveryHomeIsFurnishedAndNothingOverlaps) {
    using mechapunk::Ornament;
    using mechapunk::PieceKind;
    for (const auto style : {LabStyle::Dorm, LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced, LabStyle::Gallery}) {
        const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(style));
        const auto interior = mechapunk::PlanInterior(params);
        std::vector<mechapunk::KitPiece> pieces;
        mechapunk::BuildInterior(params, interior, pieces);
        std::vector<mechapunk::KitPiece> furniture;
        std::ranges::copy_if(pieces, std::back_inserter(furniture), [](const auto& piece) { return piece.kind == PieceKind::Furniture; });
        ASSERT_FALSE(furniture.empty()) << mechapunk::RulesOf(style).name;
        for (std::size_t a = 0; a < furniture.size(); ++a) {
            const auto& one = furniture[a];
            const auto& plan = interior.floors.at(one.floor);
            EXPECT_TRUE(Inside({one.minimum.x, one.maximum.x, one.minimum.z, one.maximum.z}, plan.inside))
                << mechapunk::RulesOf(style).name << " " << mechapunk::OrnamentName(one.ornament);
            for (std::size_t b = a + 1; b < furniture.size(); ++b) {
                const auto& two = furniture[b];
                if (two.floor != one.floor || one.ornament == Ornament::WallScreen || two.ornament == Ornament::WallScreen) {
                    continue;
                }
                EXPECT_FALSE(Overlap({one.minimum.x, one.maximum.x, one.minimum.z, one.maximum.z},
                                     {two.minimum.x, two.maximum.x, two.minimum.z, two.maximum.z}))
                    << mechapunk::RulesOf(style).name << " " << mechapunk::OrnamentName(one.ornament) << " and "
                    << mechapunk::OrnamentName(two.ornament);
            }
        }
        // Every home has a bed in it; every shop a counter.
        for (const auto& plan : interior.floors) {
            for (const auto& unit : plan.units) {
                const bool home = unit.kind == LabSpace::DormRoom || unit.kind == LabSpace::Studio || unit.kind == LabSpace::Flat;
                const auto in = [&](Ornament ornament) {
                    return std::ranges::any_of(furniture, [&](const auto& piece) {
                        const float x = (piece.minimum.x + piece.maximum.x) * 0.5F;
                        const float z = (piece.minimum.z + piece.maximum.z) * 0.5F;
                        return piece.floor == plan.floor && piece.ornament == ornament && x > unit.rect.x0 && x < unit.rect.x1 &&
                               z > unit.rect.z0 && z < unit.rect.z1;
                    });
                };
                if (home) {
                    EXPECT_TRUE(in(Ornament::Bed) || in(Ornament::BedSingle))
                        << mechapunk::RulesOf(style).name << " floor " << plan.floor << " " << mechapunk::LabSpaceName(unit.kind);
                }
                if (unit.kind == LabSpace::Shop) {
                    EXPECT_TRUE(in(Ornament::ShopCounter)) << mechapunk::RulesOf(style).name;
                }
            }
        }
    }
}
