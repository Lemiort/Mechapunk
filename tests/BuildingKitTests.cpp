// The building lab's generator (BuildingKit.hpp): every style on every lot
// it accepts gives whole pieces on its lot, glass where it has windows, and
// a roof on top; lots are kept inside each style's rules.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>

#include "BuildingKit.hpp"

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

TEST(BuildingKit, MassesStayOnTheLot) {
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(static_cast<LabStyle>(index)));
        const auto masses = mechapunk::MassingOf(params);
        ASSERT_FALSE(masses.empty()) << mechapunk::RulesOf(params.style).name;
        for (const auto& mass : masses) {
            EXPECT_GE(mass.x0, 0);
            EXPECT_LE(mass.x1, params.lotWidth);
            EXPECT_GE(mass.z0, 0);
            EXPECT_LE(mass.z1, params.lotDepth);
            // A mall's roof deck stands one floor up, a megatower's shafts three.
            EXPECT_LE(mass.endFloor, params.floors + 3);
        }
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
    // Homes have sash windows under stone, and air conditioners.
    EXPECT_GT(with(Ornament::SashOne) + with(Ornament::SashTwo) + with(Ornament::SashSix), 0);
    EXPECT_EQ(with(Ornament::Surround), with(Ornament::SashOne) + with(Ornament::SashTwo) + with(Ornament::SashSix));
    EXPECT_GT(with(Ornament::WindowUnit) + with(Ornament::AirCon), 0);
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

TEST(BuildingKit, AMegatowerStacksBlocksOverMachineFloors) {
    const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Skyscraper));
    const auto masses = mechapunk::MassingOf(params);
    const auto own = std::ranges::count(masses, true, &mechapunk::Mass::ownFacade);
    const auto louvres = std::ranges::count(masses, mechapunk::FacadeKit::Louvres, &mechapunk::Mass::facade);
    EXPECT_GE(own, 5);
    EXPECT_GE(louvres, 2);
    // A block stands out past the block below it by 1 m at most.
    for (std::uint32_t seed = 1; seed <= 20; ++seed) {
        KitParams seeded = params;
        seeded.seed = seed;
        std::vector<mechapunk::Mass> blocks;
        for (const auto& mass : mechapunk::MassingOf(seeded)) {
            if (mass.ownFacade && mass.facade != mechapunk::FacadeKit::Louvres &&
                mass.facade != mechapunk::FacadeKit::Blank) {
                blocks.push_back(mass);
            }
        }
        for (std::size_t index = 1; index < blocks.size(); ++index) {
            const auto& lower = blocks.at(index - 1);
            const auto& upper = blocks.at(index);
            EXPECT_GE(upper.x0, lower.x0 - 1) << seed;
            EXPECT_LE(upper.x1, lower.x1 + 1) << seed;
            EXPECT_GE(upper.z0, lower.z0 - 1) << seed;
            EXPECT_LE(upper.z1, lower.z1 + 1) << seed;
        }
    }
    // A shaft rises past the roof.
    EXPECT_GT(std::ranges::max(masses, {}, &mechapunk::Mass::endFloor).endFloor, params.floors);
    const auto pieces = mechapunk::GenerateBuilding(params);
    EXPECT_GT(std::ranges::count(pieces, PieceKind::Louvre, &mechapunk::KitPiece::kind), 0);
}
