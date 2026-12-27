// REQ-285
// The level a building is drawn at (BuildingLevel.hpp): the table of
// specs/005-building-lod/data-model.md "Level".

#include <gtest/gtest.h>

#include <optional>

#include <glm/ext/vector_float3.hpp>

#include "BuildingLevel.hpp"

using mechapunk::BuildingLevel;
using mechapunk::LevelAt;
using enum mechapunk::BuildingLevel;

// REQ-116
TEST(BuildingLevel, ChangesAtTheTablesDistances) {
    EXPECT_EQ(LevelAt(109.0F, Full, true), Full);
    EXPECT_EQ(LevelAt(111.0F, Full, true), Medium);
    EXPECT_EQ(LevelAt(101.0F, Medium, true), Medium);
    EXPECT_EQ(LevelAt(99.0F, Medium, true), Full);
    EXPECT_EQ(LevelAt(439.0F, Medium, true), Medium);
    EXPECT_EQ(LevelAt(441.0F, Medium, true), Simple);
    EXPECT_EQ(LevelAt(401.0F, Simple, true), Simple);
    EXPECT_EQ(LevelAt(399.0F, Simple, true), Medium);
}

TEST(BuildingLevel, SwingingBetweenTwoLimitsChangesNothing) {
    for (const auto& [low, high, level] :
         {std::tuple{101.0F, 109.0F, Full}, std::tuple{101.0F, 109.0F, Medium}, std::tuple{401.0F, 439.0F, Medium},
          std::tuple{401.0F, 439.0F, Simple}}) {
        BuildingLevel now = level;
        for (int step = 0; step < 10; ++step) {
            now = LevelAt(step % 2 == 0 ? high : low, now, true);
            EXPECT_EQ(now, level);
        }
    }
}

TEST(BuildingLevel, AJumpTakesOneStep) {
    EXPECT_EQ(LevelAt(2000.0F, Full, true), Simple);
    EXPECT_EQ(LevelAt(5.0F, Simple, true), Full);
}

TEST(BuildingLevel, ANewBuildingTakesItsLevelWithoutTheMargin) {
    EXPECT_EQ(LevelAt(99.0F, std::nullopt, true), Full);
    EXPECT_EQ(LevelAt(101.0F, std::nullopt, true), Medium);
    EXPECT_EQ(LevelAt(401.0F, std::nullopt, true), Simple);
}

TEST(BuildingLevel, WithoutASimpleFormItStaysMedium) {
    EXPECT_EQ(LevelAt(5000.0F, Medium, false), Medium);
    EXPECT_EQ(LevelAt(5000.0F, Full, false), Medium);
    EXPECT_EQ(LevelAt(5000.0F, std::nullopt, false), Medium);
}

TEST(BuildingLevel, DistanceIsToTheNearestPoint) {
    const glm::vec3 low{0.0F};
    const glm::vec3 high{10.0F, 100.0F, 10.0F};
    EXPECT_FLOAT_EQ(mechapunk::DistanceToBox({5.0F, 50.0F, 5.0F}, low, high), 0.0F);
    EXPECT_FLOAT_EQ(mechapunk::DistanceToBox({30.0F, 50.0F, 5.0F}, low, high), 20.0F);
    EXPECT_FLOAT_EQ(mechapunk::DistanceToBox({13.0F, 104.0F, 5.0F}, low, high), 5.0F);
}
