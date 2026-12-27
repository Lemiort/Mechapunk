// REQ-294: the levels of detail the viewer's switch offers.
#include <gtest/gtest.h>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "BuildingLevel.hpp"
#include "LooseParts.hpp"
#include "ObjectLevels.hpp"

namespace mechapunk {
namespace {

TEST(ObjectLevels, EachKindHasItsLevels) {
    EXPECT_EQ(BuildingLevelNames(true, true), (std::vector<std::string>{"full", "medium", "simple"}));
    EXPECT_EQ(BuildingLevelNames(true, false), (std::vector<std::string>{"full", "medium"}));
    // A building going up or opened has no switch.
    EXPECT_TRUE(BuildingLevelNames(false, true).empty());
    EXPECT_EQ(ViaductLevelNames(), (std::vector<std::string>{"near", "far"}));
    EXPECT_EQ(NumberedLevelNames(6).size(), 6U);
    EXPECT_TRUE(NumberedLevelNames(1).empty());
}

TEST(ObjectLevels, TheKeyGoesFromTheGamesThroughEveryLevelAndRound) {
    int held = kLevelAsInGame;
    std::vector<int> seen;
    for (int press = 0; press < 4; ++press) {
        held = NextLevel(held, 3);
        seen.push_back(held);
    }
    EXPECT_EQ(seen, (std::vector<int>{0, 1, 2, kLevelAsInGame}));
    EXPECT_EQ(NextLevel(kLevelAsInGame, 0), kLevelAsInGame);
}

TEST(ObjectLevels, AsInTheGameTakesTheGamesDistances) {
    for (const float meters : {0.0F, 99.0F, 105.0F, 111.0F, 399.0F, 420.0F, 441.0F, 5000.0F}) {
        for (const std::optional<int> before : {std::optional<int>{}, std::optional{0}, std::optional{2}}) {
            const std::optional<BuildingLevel> had =
                before ? std::optional{static_cast<BuildingLevel>(*before)} : std::nullopt;
            EXPECT_EQ(BuildingLevelAtDistance(meters, before, true),
                      static_cast<int>(LevelAt(meters, had, true)))
                << meters;
            EXPECT_NE(BuildingLevelAtDistance(meters, before, false), 2) << meters;
        }
    }
    EXPECT_EQ(ViaductLevelAtDistance(50.0F, std::nullopt), 0);
    EXPECT_EQ(ViaductLevelAtDistance(1000.0F, std::nullopt), 1);
    // Going out it keeps the model a little longer than coming back.
    EXPECT_EQ(ViaductLevelAtDistance(420.0F, 0), 0);
    EXPECT_EQ(ViaductLevelAtDistance(420.0F, 1), 1);
    EXPECT_EQ(RobotLevelAtHeight(1000.0F), 0);
    EXPECT_EQ(RobotLevelAtHeight(300.0F), 1);
    EXPECT_EQ(RobotLevelAtHeight(1.0F), 5);
}

// A held level is the one the engine picks at any distance.
TEST(ObjectLevels, AHeldLevelHoldsAtEveryDistance) {
    ModelData model;
    for (int level = 1; level <= 5; ++level) {
        model.lods.push_back({.error = 0.01F * static_cast<float>(level), .parts = {{0, level < 4 ? 3U : 0U}}});
    }
    for (int held = 0; held <= 5; ++held) {
        ModelData copy = model;
        HoldLevel(copy, held);
        for (const float allowed : {0.0F, 0.001F, 1.0F, 1e6F}) {
            EXPECT_EQ(MeshLevelAt(copy, allowed), held) << allowed;
        }
    }
    EXPECT_TRUE(HasTrianglesAt(model, 0));
    EXPECT_TRUE(HasTrianglesAt(model, 3));
    EXPECT_FALSE(HasTrianglesAt(model, 4));
}

// A part or garment offers only the levels its file has.
TEST(ObjectLevels, APartOffersTheLevelsOfItsFile) {
    const std::filesystem::path robots{MECHAPUNK_ROBOT_DIR};
    const RobotCatalogue catalogue = *ReadRobotCatalogue(robots / "catalogue.json");
    const auto hand = MakeLooseItem(catalogue, robots, "Body_LeftHand_Standard");
    const auto coat = MakeLooseItem(catalogue, robots, "Detective trench coat");
    ASSERT_TRUE(hand.has_value() && coat.has_value());
    // A hand has no level 5 (research.md R5).
    EXPECT_EQ(hand->pieces.front().model.lods.size(), 4U);
    EXPECT_EQ(coat->pieces.front().model.lods.size(), 5U);
}

}  // namespace
}  // namespace mechapunk
