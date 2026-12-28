// The building lab's generator (BuildingKit.hpp): every style on every lot
// it accepts gives whole pieces on its lot, glass where it has windows, and
// a roof on top; lots are kept inside each style's rules.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <vector>

#include "BuildingKit.hpp"
#include "mechapunk/sim/Settings.hpp"

using mechapunk::KitParams;
using mechapunk::LabStyle;
using mechapunk::PieceKind;

namespace {

void ExpectWhole(const KitParams& params, const char* what) {
    const auto pieces = mechapunk::GenerateBuilding(params);
    ASSERT_FALSE(pieces.empty()) << what;
    const KitParams clamped = mechapunk::Clamped(params);
    const float halfW = static_cast<float>(clamped.lotWidth) * 0.5F;
    const float halfD = static_cast<float>(clamped.lotDepth) * 0.5F;
    float top = 0.0F;
    for (const auto& piece : pieces) {
        ASSERT_LT(piece.minimum.x, piece.maximum.x) << what;
        ASSERT_LT(piece.minimum.y, piece.maximum.y) << what;
        ASSERT_LT(piece.minimum.z, piece.maximum.z) << what;
        // Slab edges, fins, canopies and signs stand out of the lot a little;
        // only canopies and marquees reach over the pavement.
        ASSERT_GE(piece.minimum.x, -halfW - 1.0F) << what;
        ASSERT_LE(piece.maximum.x, halfW + 1.0F) << what;
        ASSERT_GE(piece.minimum.z, -halfD - 1.0F) << what;
        ASSERT_LE(piece.maximum.z, halfD + 4.5F) << what;
        top = std::max(top, piece.maximum.y);
    }
    EXPECT_GT(top, static_cast<float>(clamped.floors) * clamped.floorHeight - 0.01F) << what;
}

}  // namespace

TEST(BuildingKit, EveryStyleBuildsOnTheSmallestAndBiggestLot) {
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const auto style = static_cast<LabStyle>(index);
        const auto& rules = mechapunk::RulesOf(style);
        for (const bool big : {false, true}) {
            KitParams params = mechapunk::DefaultsOf(style);
            params.lotWidth = big ? rules.maxWidth : rules.minWidth;
            params.lotDepth = big ? rules.maxDepth : rules.minDepth;
            params.floors = big ? rules.maxFloors : rules.minFloors;
            ExpectWhole(params, rules.name);
        }
    }
}

TEST(BuildingKit, LotsStayInsideTheStyleRules) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::PoliceStation);
    params.lotWidth = 5;
    params.lotDepth = 500;
    params.floors = 40;
    const KitParams clamped = mechapunk::Clamped(params);
    EXPECT_EQ(clamped.lotWidth, 30);
    EXPECT_EQ(clamped.lotDepth, 24);
    EXPECT_EQ(clamped.floors, 3U);
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const auto& rules = mechapunk::RulesOf(static_cast<LabStyle>(index));
        EXPECT_GE(rules.minWidth, 10) << rules.name;  // No one-tile buildings.
        EXPECT_GE(rules.minDepth, 10) << rules.name;
        EXPECT_LE(rules.minWidth, rules.maxWidth) << rules.name;
        EXPECT_LE(rules.minFloors, rules.maxFloors) << rules.name;
    }
}

TEST(BuildingKit, ASkyscraperIsATowerOnAPodium) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::Skyscraper);
    params = mechapunk::Clamped(params);
    const auto masses = mechapunk::MassingOf(params);
    ASSERT_GE(masses.size(), 2U);
    const auto& podium = masses.front();
    EXPECT_EQ(podium.x1 - podium.x0, params.lotWidth);
    const auto& tower = masses.at(1);
    EXPECT_LT(tower.x1 - tower.x0, params.lotWidth);
    EXPECT_EQ(tower.firstFloor, podium.endFloor);
}

// REQ-304: City Hall is a broad block under a tower without windows that stands
// higher than any home the default settings allow.
TEST(BuildingKit, CityHallIsABroadBlockUnderATallTower) {
    const KitParams params = mechapunk::DefaultsOf(LabStyle::CityHall);
    const auto masses = mechapunk::MassingOf(params);
    ASSERT_EQ(masses.size(), 4U);
    EXPECT_EQ(masses[0].x1 - masses[0].x0, params.lotWidth);
    EXPECT_EQ(masses[1].endFloor, mechapunk::kCityHallBlockFloors);
    EXPECT_EQ(masses[2].kind, mechapunk::MassKind::Hall);
    EXPECT_EQ(masses[2].firstFloor, masses[1].endFloor);
    EXPECT_EQ(masses[3].endFloor, params.floors);
    const mechapunk::sim::CitySettings city;
    // A habitat's rooms start on its first floor: one more than the setting.
    const auto highestHome = static_cast<std::uint32_t>(std::max(city.maxFloors, city.maxCentralFloors)) + 1U;
    EXPECT_GE(masses[2].endFloor, highestHome + 3U);
    for (const auto& piece : mechapunk::GenerateBuilding(params)) {
        if (piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama) {
            EXPECT_LT(piece.maximum.y, static_cast<float>(mechapunk::kCityHallBlockFloors) * params.floorHeight);
        }
    }
}

TEST(BuildingKit, WindowsFollowTheFacade) {
    for (const auto style : {LabStyle::Dorm, LabStyle::OfficeTower, LabStyle::Hospital}) {
        const auto pieces = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(style));
        const auto glass = std::ranges::count_if(pieces, [](const auto& piece) {
            return piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama;
        });
        EXPECT_GT(glass, 20) << mechapunk::RulesOf(style).name;
    }
    // A warehouse is blind but for its office.
    const auto warehouse = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(LabStyle::Warehouse));
    EXPECT_GT(std::ranges::count(warehouse, PieceKind::Glass, &mechapunk::KitPiece::kind), 0);
}

TEST(BuildingKit, ArtDecoTopsStepIn) {
    KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Slab));
    params.crownSteps = 2;
    const auto masses = mechapunk::MassingOf(params);
    ASSERT_EQ(masses.size(), 3U);
    EXPECT_EQ(masses.at(1).x0, masses.front().x0 + 2);
    EXPECT_EQ(masses.at(2).x0, masses.front().x0 + 4);
    EXPECT_EQ(masses.back().endFloor, params.floors);
}

TEST(BuildingKit, TerracesStartAboveTheBase) {
    const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Terraced));
    const auto masses = mechapunk::MassingOf(params);
    ASSERT_GE(masses.size(), 2U);
    EXPECT_EQ(masses.front().z1, params.lotDepth);
    EXPECT_EQ(masses.front().endFloor, params.podiumFloors);
    EXPECT_LT(masses.at(1).z1, params.lotDepth);
}

TEST(BuildingKit, OrnamentsFaceOutOfTheirWalls) {
    using mechapunk::Ornament;
    const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Setback));
    const auto pieces = mechapunk::GenerateBuilding(params);
    const auto with = [&](Ornament ornament) {
        return std::ranges::count(pieces, ornament, &mechapunk::KitPiece::ornament);
    };
    EXPECT_EQ(with(Ornament::Portal), 1);
    EXPECT_EQ(with(Ornament::Mask), 2);
    // Cyberpunk homes have no sash windows, but air conditioners on the walls.
    EXPECT_EQ(with(Ornament::SashOne) + with(Ornament::SashTwo) + with(Ornament::SashSix), 0);
    EXPECT_GT(with(Ornament::AirCon), 0);
    // A dorm's homes have sash windows under stone.
    const auto dorm = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(LabStyle::Dorm));
    const auto inDorm = [&](Ornament ornament) { return std::ranges::count(dorm, ornament, &mechapunk::KitPiece::ornament); };
    const auto sashes = inDorm(Ornament::SashOne) + inDorm(Ornament::SashTwo) + inDorm(Ornament::SashSix);
    EXPECT_GT(sashes, 0);
    EXPECT_EQ(inDorm(Ornament::Surround), sashes);
    // Its walls are clean: no air conditioners, no pipes.
    EXPECT_EQ(inDorm(Ornament::WindowUnit) + inDorm(Ornament::AirCon) + inDorm(Ornament::BoxFan), 0);
    const KitParams dormParams = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Dorm));
    const float roof = static_cast<float>(dormParams.floors) * dormParams.floorHeight;
    EXPECT_EQ(std::ranges::count_if(dorm, [&](const auto& piece) {
                  return piece.kind == PieceKind::Clutter && piece.minimum.y < roof - 0.5F;  // Roof gear may stay.
              }),
              0);
    // An art deco facade has chevron friezes and relief panels.
    KitParams deco = params;
    deco.kitFromStyle = false;
    deco.kit = mechapunk::FacadeKit::Deco;
    const auto decoPieces = mechapunk::GenerateBuilding(deco);
    EXPECT_GT(std::ranges::count(decoPieces, Ornament::Chevron, &mechapunk::KitPiece::ornament), 0);
    EXPECT_GT(std::ranges::count(decoPieces, Ornament::Relief, &mechapunk::KitPiece::ornament), 0);
    for (const auto& piece : pieces) {
        if (piece.ornament == Ornament::Chevron || piece.ornament == Ornament::Relief) {
            // A flat ornament is thin along the way it faces.
            const glm::vec3 size = piece.maximum - piece.minimum;
            EXPECT_EQ(size.z < size.x, piece.facing % 2U == 0U);
        }
    }
    KitParams plain = params;
    plain.ornaments = false;
    EXPECT_EQ(std::ranges::count_if(mechapunk::GenerateBuilding(plain),
                                    [](const auto& piece) { return piece.ornament != Ornament::None; }),
              0);
}

TEST(BuildingKit, OfficesHaveClearGlassAndNoAirConditioners) {
    using mechapunk::Ornament;
    const auto pieces = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(LabStyle::Skyscraper));
    EXPECT_GT(std::ranges::count(pieces, PieceKind::Panorama, &mechapunk::KitPiece::kind), 0);
    EXPECT_EQ(std::ranges::count(pieces, Ornament::AirCon, &mechapunk::KitPiece::ornament), 0);
}

TEST(BuildingKit, AMegatowerIsBodiesWeldedTogether) {
    const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Skyscraper));
    const auto masses = mechapunk::MassingOf(params);
    EXPECT_GE(std::ranges::count(masses, true, &mechapunk::Mass::ownFacade), 8);
    EXPECT_GE(std::ranges::count(masses, mechapunk::FacadeKit::Louvres, &mechapunk::Mass::facade), 2);
    // Every tier stands on what is below it but for a rim: 1 m over a tier,
    // 3 m over a machine waist (2 m in, plus the tier's 1 m out), which the
    // kit bevels over a whole floor.
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        KitParams seeded = params;
        seeded.seed = seed;
        const auto tiers = mechapunk::MassingOf(seeded);
        const auto covered = [&](int x, int z, std::uint32_t floor) {
            return std::ranges::any_of(tiers, [&](const auto& mass) {
                return mass.firstFloor <= floor && floor < mass.endFloor && mass.x0 <= x && x < mass.x1 &&
                       mass.z0 <= z && z < mass.z1;
            });
        };
        for (const auto& mass : tiers) {
            if (mass.firstFloor <= params.podiumFloors || !mass.ownFacade) {
                continue;
            }
            for (int x = mass.x0 + 3; x < mass.x1 - 3; ++x) {
                for (int z = mass.z0 + 3; z < mass.z1 - 3; ++z) {
                    EXPECT_TRUE(covered(x, z, mass.firstFloor - 1)) << seed;
                }
            }
        }
    }
    // A pyramid or a level tower is mirrored left to right: each tier has its twin across the
    // tower's middle, on the same floors with the same facade.
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        for (const LabStyle style : {LabStyle::Skyscraper, LabStyle::PointTower, LabStyle::TwinTowers}) {
            KitParams seeded = mechapunk::Clamped(mechapunk::DefaultsOf(style));
            seeded.seed = seed;
            seeded.towerShape = seed % 2U == 0U ? mechapunk::TowerShape::Pyramid : mechapunk::TowerShape::Level;
            std::vector<mechapunk::Mass> tiers;
            for (const auto& mass : mechapunk::MassingOf(seeded)) {
                if (mass.ownFacade) {
                    tiers.push_back(mass);
                }
            }
            ASSERT_FALSE(tiers.empty());
            const int left = std::ranges::min(tiers, {}, &mechapunk::Mass::x0).x0;
            const int right = std::ranges::max(tiers, {}, &mechapunk::Mass::x1).x1;
            for (const auto& mass : tiers) {
                const bool twin = std::ranges::any_of(tiers, [&](const auto& other) {
                    return std::abs((other.x1 - right) + (mass.x0 - left)) <= 1 &&
                           std::abs((other.x0 - left) + (mass.x1 - right)) <= 1 && other.z0 == mass.z0 &&
                           other.z1 == mass.z1 && other.firstFloor == mass.firstFloor &&
                           other.endFloor == mass.endFloor && other.facade == mass.facade;
                });
                EXPECT_TRUE(twin) << seed << " " << mechapunk::RulesOf(style).name;
            }
        }
    }
    const auto pieces = mechapunk::GenerateBuilding(params);
    EXPECT_GT(std::ranges::count(pieces, PieceKind::Louvre, &mechapunk::KitPiece::kind), 0);
}

TEST(BuildingKit, AMegatowerTakesItsShape) {
    using mechapunk::TowerShape;
    KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Skyscraper));
    // The roofs of the bodies, highest first.
    const auto roofs = [&](TowerShape shape) {
        params.towerShape = shape;
        std::vector<std::uint32_t> ends;
        for (const auto& mass : mechapunk::MassingOf(params)) {
            if (mass.ownFacade && mass.facade != mechapunk::FacadeKit::Louvres) {
                ends.push_back(mass.endFloor);
            }
        }
        std::ranges::sort(ends, std::greater{});
        // Each body's roof is the end of its last tier: keep the tops.
        std::vector<std::uint32_t> tops;
        for (const auto end : ends) {
            if (std::ranges::find(tops, end) == tops.end()) {
                tops.push_back(end);
            }
        }
        return tops;
    };
    for (std::uint64_t seed = 1; seed <= 10; ++seed) {
        params.seed = seed;
        EXPECT_EQ(roofs(TowerShape::Level).front(), params.floors);
        // A spiral's bodies all end at different floors, a step apart.
        const auto spiral = roofs(TowerShape::Spiral);
        EXPECT_EQ(spiral.front(), params.floors) << seed;
        EXPECT_GE(spiral.size(), 4U) << seed;
        // A ramp is tallest at one side.
        const auto ramp = roofs(TowerShape::Ramp);
        EXPECT_EQ(ramp.front(), params.floors) << seed;
    }
}

TEST(BuildingKit, CyberpunkHomesWearEveryKindOfWindow) {
    using mechapunk::HomeWindow;
    for (const auto style : {LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced, LabStyle::Gallery}) {
        for (int index = 1; index < mechapunk::kHomeWindows; ++index) {
            KitParams params = mechapunk::DefaultsOf(style);
            params.homeWindow = static_cast<HomeWindow>(index);
            const auto pieces = mechapunk::GenerateBuilding(params);
            EXPECT_GT(std::ranges::count(pieces, PieceKind::Glass, &mechapunk::KitPiece::kind), 20)
                << mechapunk::RulesOf(style).name << " window " << index;
            ExpectWhole(params, mechapunk::RulesOf(style).name);
        }
    }
    // Two kinds a building: a slab's ends differ from its long faces.
    KitParams slab = mechapunk::DefaultsOf(LabStyle::Slab);
    slab.homeWindow = HomeWindow::Pods;
    slab.neon = false;
    const auto pods = mechapunk::GenerateBuilding(slab);
    slab.homeWindow = HomeWindow::Bands;
    const auto bands = mechapunk::GenerateBuilding(slab);
    EXPECT_NE(pods.size(), bands.size());
    // Nothing stands out onto a deck access block's walkways.
    KitParams deck = mechapunk::DefaultsOf(LabStyle::Gallery);
    deck.homeWindow = HomeWindow::Pods;
    const float face = (static_cast<float>(mechapunk::Clamped(deck).lotDepth) * 0.5F) - 2.0F;
    for (const auto& piece : mechapunk::GenerateBuilding(deck)) {
        if (piece.kind == PieceKind::Glass) {
            EXPECT_LT(piece.minimum.z, face + 0.05F);
        }
    }
}

TEST(BuildingKit, ADormHasNoBladeSigns) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::Dorm);
    params.billboards = false;
    const auto pieces = mechapunk::GenerateBuilding(params);
    const float street = static_cast<float>(mechapunk::Clamped(params).lotDepth) * 0.5F;
    EXPECT_EQ(std::ranges::count_if(pieces, [&](const auto& piece) {
                  return piece.kind == PieceKind::Sign && piece.minimum.z > street && piece.maximum.y - piece.minimum.y > 3.0F;
              }),
              0);
}

// REQ-218
TEST(BuildingKit, BillboardsOnlyOnSomeRoofs) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::Gallery);
    const float street = static_cast<float>(mechapunk::Clamped(params).lotDepth) * 0.5F;
    const auto billboards = [&](float chance) {
        params.billboardChance = chance;
        const auto pieces = mechapunk::GenerateBuilding(params);
        return std::ranges::count_if(pieces, [&](const auto& piece) {
            return piece.kind == PieceKind::Sign && piece.minimum.z <= street && piece.minimum.y > 3.0F * params.floorHeight;
        });
    };
    // The seed's roll keeps most roofs clear: no chance, no billboard; all
    // of it, one on the roof (the gallery's low block has no other high sign).
    EXPECT_EQ(billboards(0.0F), 0);
    EXPECT_EQ(billboards(1.0F), 1);
}
