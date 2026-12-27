// The building kit's massing (BuildingStyles.cpp, `MassingOf`): every style
// at the ends of its rules gives masses on its lot, each at least a floor
// high. Kept apart from BuildingKitTests.cpp to keep that module small.

#include <gtest/gtest.h>

#include <cstdint>

#include "BuildingKit.hpp"

using mechapunk::KitParams;
using mechapunk::LabStyle;

// Every style at its rules' ends - smallest and biggest lot, fewest and most
// floors - over 40 seeds (so every megatower shape): its masses stay on the
// lot and each holds a floor. A short spiral tower of six bodies once dropped
// a roof below its base and wrapped the floor count round (task X, X8d).
// REQ-038
TEST(Massing, MassesStayOnTheLotAndHoldAFloor) {
    for (int index = 0; index < mechapunk::kLabStyles; ++index) {
        const mechapunk::StyleRules& rules = mechapunk::RulesOf(static_cast<LabStyle>(index));
        for (const bool big : {false, true}) {
            for (const std::uint32_t floors : {rules.minFloors, (rules.minFloors + rules.maxFloors) / 2, rules.maxFloors}) {
                for (std::uint64_t seed = 1; seed <= 40; ++seed) {
                    KitParams params = mechapunk::DefaultsOf(static_cast<LabStyle>(index));
                    params.lotWidth = big ? rules.maxWidth : rules.minWidth;
                    params.lotDepth = big ? rules.maxDepth : rules.minDepth;
                    params.floors = floors;
                    params.seed = seed;
                    params = mechapunk::Clamped(params);
                    const auto masses = mechapunk::MassingOf(params);
                    ASSERT_FALSE(masses.empty()) << rules.name;
                    for (const auto& mass : masses) {
                        ASSERT_GE(mass.x0, 0) << rules.name << " seed " << seed;
                        ASSERT_LE(mass.x1, params.lotWidth) << rules.name << " seed " << seed;
                        ASSERT_GE(mass.z0, 0) << rules.name << " seed " << seed;
                        ASSERT_LE(mass.z1, params.lotDepth) << rules.name << " seed " << seed;
                        ASSERT_LT(mass.firstFloor, mass.endFloor) << rules.name << " seed " << seed;
                        // A mall's roof deck stands one floor up, a megatower's shafts three.
                        ASSERT_LE(mass.endFloor, params.floors + 3) << rules.name << " seed " << seed;
                    }
                }
            }
        }
    }
}

// The home and office styles take the old 26 by 22 lot and the heights the
// game gives them.
// REQ-114
TEST(Massing, HomesAndOfficesTakeTheGamesLotAndFloors) {
    for (int index = 0; index <= static_cast<int>(LabStyle::Shed); ++index) {
        const auto& rules = mechapunk::RulesOf(static_cast<LabStyle>(index));
        EXPECT_LE(rules.minWidth, 26) << rules.name;
        EXPECT_GE(rules.maxWidth, 26) << rules.name;
        EXPECT_LE(rules.minDepth, 22) << rules.name;
        EXPECT_GE(rules.maxDepth, 22) << rules.name;
    }
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::Dorm).minFloors, 1U);
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::Dorm).maxFloors, 40U);
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::OfficeTower).maxFloors, 40U);
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::Skyscraper).minFloors, 16U);
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::TwinTowers).minFloors, 8U);
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::Gallery).maxFloors, 16U);
    EXPECT_EQ(mechapunk::RulesOf(LabStyle::Shed).maxFloors, 3U);
    // However high it steps back, a terraced block stays 12 m deep.
    const auto& terraced = mechapunk::RulesOf(LabStyle::Terraced);
    for (int depth = terraced.minDepth; depth <= terraced.maxDepth; ++depth) {
        KitParams params = mechapunk::DefaultsOf(LabStyle::Terraced);
        params.lotDepth = depth;
        params.floors = terraced.maxFloors;
        for (const auto& mass : mechapunk::MassingOf(mechapunk::Clamped(params))) {
            EXPECT_GE(mass.z1 - mass.z0, 12) << "lot depth " << depth;
        }
    }
}
