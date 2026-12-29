// REQ-277
#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <vector>

#include "RobotAssets.hpp"
#include "RobotCrowds.hpp"

namespace mechapunk {
namespace {

// A view in which a robot `metres` from its sphere is 1000 / metres pixels
// high.
const RobotView kView{.pixelsPerUnit = 1000.0F, .boundsHeight = 1.0F};

TEST(RobotCrowds, LevelErrorsGiveTheSwitchingHeights) {
    // NEE takes a level once its error is allowed: at a lodPixelError of 1,
    // when the robot's height in pixels falls to height / error.
    const std::array<float, 5> heights{590.0F, 265.0F, 118.0F, 63.0F, 26.0F};
    for (std::size_t level = 1; level < kRobotLevelCount; ++level) {
        EXPECT_FLOAT_EQ(kRobotHeight / RobotLevelError(level),
                        heights[level - 1]);
    }
}

TEST(RobotCrowds, SmallPartsGoFirstAndOnlyTheChestStays) {
    EXPECT_EQ(RobotPartTierOf("Body_Torso_Heavy"), RobotPartTier::Chest);
    for (const char* name : {"Body_Face0", "Body_Legs_Light", "Street hoodie",
                             "Detective trousers", "Monk cowl"}) {
        EXPECT_EQ(RobotPartTierOf(name), RobotPartTier::Body) << name;
    }
    for (const char* name :
         {"Body_LeftHand_Standard", "Body_RightHand_Feminine", "Neon visor"}) {
        EXPECT_EQ(RobotPartTierOf(name), RobotPartTier::Extremity) << name;
    }
    for (const char* name : {"Body_Ears1", "Body_Jaw3", "Diva brooch",
                             "Detective tie", "Utility belt"}) {
        EXPECT_EQ(RobotPartTierOf(name), RobotPartTier::Small) << name;
    }

    EXPECT_TRUE(RobotPartDrawn(RobotPartTier::Small, 40.0F));
    EXPECT_FALSE(RobotPartDrawn(RobotPartTier::Small, 39.0F));
    EXPECT_TRUE(RobotPartDrawn(RobotPartTier::Extremity, 20.0F));
    EXPECT_FALSE(RobotPartDrawn(RobotPartTier::Extremity, 19.0F));
    EXPECT_TRUE(RobotPartDrawn(RobotPartTier::Body, 5.0F));
    EXPECT_FALSE(RobotPartDrawn(RobotPartTier::Body, 4.9F));
    EXPECT_TRUE(RobotPartDrawn(RobotPartTier::Chest, 0.1F));
}

TEST(RobotCrowds, HeightOnScreenFollowsTheWorldScale) {
    RobotView view = kView;
    view.scale = 0.05F;
    // 50 units away, a twentieth of a unit high.
    EXPECT_FLOAT_EQ(RobotHeightPixels(view, {50.0F, 0.0F, 0.0F}), 1.0F);
}

TEST(RobotCrowds, FillsEachCrowdInTheOrderOfRobotIds) {
    const std::array<RobotPartShape, 2> parts{
        {{RobotPartTier::Chest, 2}, {RobotPartTier::Small, 1}}};
    RobotCrowdLists lists(parts);
    ASSERT_EQ(lists.Size(), 3U);
    const std::array<RobotPiece, 2> look{{{0, 1}, {1, 0}}};
    // Robot 7 is 10 pixels high, robot 3 is 100.
    const std::vector<RobotToDraw> robots{
        {.id = 7, .look = look, .place = {0.0F, 0.0F, 100.0F}},
        {.id = 3, .look = look, .place = {10.0F, 0.0F, 0.0F}, .clip = 2,
         .clipSeconds = 0.5F}};

    lists.Fill(robots, kView);

    EXPECT_TRUE(lists.List(0).empty());
    ASSERT_EQ(lists.List(1).size(), 2U);
    EXPECT_EQ(lists.List(1)[0].position.x, 10.0F);
    EXPECT_EQ(lists.List(1)[0].clip, 2U);
    EXPECT_EQ(lists.List(1)[0].startSeconds, 0.5F);
    EXPECT_EQ(lists.List(1)[0].rotation[3], 32767);
    EXPECT_EQ(lists.List(1)[1].position.z, 100.0F);
    // The far robot has lost its small part.
    ASSERT_EQ(lists.List(2).size(), 1U);
    EXPECT_EQ(lists.List(2)[0].position.x, 10.0F);

    lists.Fill({}, kView);
    EXPECT_TRUE(lists.List(1).empty());

    const std::array<RobotPiece, 1> noSuchFit{{{1, 1}}};
    EXPECT_THROW(lists.Fill(std::vector<RobotToDraw>{{.look = noSuchFit}},
                            kView),
                 std::out_of_range);
}

// REQ-282
TEST(RobotCrowds, LeavesOutWhoIsNotNeededButKeepsTheOrderOfTheDots) {
    const std::array<RobotPartShape, 2> parts{{{RobotPartTier::Chest, 2}, {RobotPartTier::Body, 1}}};
    RobotCrowdLists lists(parts);
    const std::array<RobotPiece, 2> first{{{0, 0}, {1, 0}}};
    const std::array<RobotPiece, 2> second{{{0, 1}, {1, 0}}};
    const std::vector<RobotToDraw> robots{
        {.id = 1, .look = first, .place = {10.0F, 0.0F, 0.0F}, .needed = false},
        {.id = 2, .look = first, .place = {20.0F, 0.0F, 0.0F}},
        {.id = 3, .look = second, .place = {30.0F, 0.0F, 0.0F}, .needed = false}};
    lists.Fill(robots, kView);
    // A dot is chosen by its number in the chests' crowd, so all stay there.
    ASSERT_EQ(lists.List(0).size(), 2U);
    EXPECT_FLOAT_EQ(lists.List(0)[1].position.x, 20.0F);
    // Nobody in the crowd is needed.
    EXPECT_TRUE(lists.List(1).empty());
    ASSERT_EQ(lists.List(2).size(), 1U);
    EXPECT_FLOAT_EQ(lists.List(2)[0].position.x, 20.0F);
}

// REQ-316
TEST(RobotCrowds, SmallRobotsShareAFitOfAllButTheirChests) {
    const std::array<RobotPartShape, 3> parts{
        {{RobotPartTier::Chest, 2}, {RobotPartTier::Body, 3}, {RobotPartTier::Extremity, 3, 1}}};
    RobotCrowdLists lists(parts);
    const std::array<RobotPiece, 3> look{{{0, 1}, {1, 2}, {2, 2}}};
    // 24 pixels high and 26.
    const std::vector<RobotToDraw> robots{{.id = 1, .look = look, .place = {1000.0F / 24.0F, 0.0F, 0.0F}},
                                          {.id = 2, .look = look, .place = {1000.0F / 26.0F, 0.0F, 0.0F}}};
    lists.Fill(robots, kView);
    EXPECT_TRUE(lists.List(0).empty());
    EXPECT_EQ(lists.List(1).size(), 2U);
    ASSERT_EQ(lists.List(2).size(), 1U);
    EXPECT_FLOAT_EQ(lists.List(2)[0].position.x, 1000.0F / 24.0F);
    EXPECT_TRUE(lists.List(3).empty());
    ASSERT_EQ(lists.List(4).size(), 1U);
    EXPECT_FLOAT_EQ(lists.List(4)[0].position.x, 1000.0F / 26.0F);

    // The part with a shared fit of its own.
    EXPECT_TRUE(lists.List(5).empty());
    EXPECT_EQ(lists.List(6).size(), 1U);
    EXPECT_EQ(lists.List(7).size(), 1U);

    // A fit there is none of is refused at every size.
    const std::array<RobotPiece, 1> noSuchFit{{{1, 3}}};
    EXPECT_THROW(lists.Fill(std::vector<RobotToDraw>{{.look = noSuchFit, .place = {900.0F, 0.0F, 0.0F}}}, kView),
                 std::out_of_range);
}

}  // namespace
}  // namespace mechapunk
