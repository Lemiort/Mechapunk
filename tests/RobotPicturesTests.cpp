// REQ-283: which parts of robots seen up close get full-size pictures.
#include <gtest/gtest.h>

#include <array>
#include <vector>

#include <glm/ext/matrix_clip_space.hpp>

#include "RobotPictures.hpp"

namespace mechapunk {
namespace {

using Order = std::vector<std::size_t>;

TEST(RobotPictures, OnlyTallRobotsWantFullSize) {
    RobotPictureChoice choice({1, 1, 1}, 100);
    choice.Choose(std::array{299.0F, 0.0F, 301.0F});
    EXPECT_EQ(choice.Order(), Order{2});
    EXPECT_FALSE(choice.Has(0));
    EXPECT_TRUE(choice.Has(2));
}

TEST(RobotPictures, APartNearTheLimitDoesNotGoBackAndForth) {
    RobotPictureChoice choice({1}, 100);
    choice.Choose(std::array{301.0F});
    for (const float height : {299.0F, 301.0F, 260.0F}) {
        choice.Choose(std::array{height});
        EXPECT_TRUE(choice.Has(0)) << height;
    }
    choice.Choose(std::array{249.0F});
    EXPECT_FALSE(choice.Has(0));
    choice.Choose(std::array{299.0F});
    EXPECT_FALSE(choice.Has(0));
}

TEST(RobotPictures, TheBudgetGoesToTheNearestRobotsFirst) {
    RobotPictureChoice choice({60, 60, 30, 20}, 100);
    choice.Choose(std::array{400.0F, 900.0F, 500.0F, 350.0F});
    // Part 0 no longer fits after 1 and 2; nor does part 3.
    EXPECT_EQ(choice.Order(), (Order{1, 2}));
}

TEST(RobotPictures, AChosenPartGivesWayOnlyToAClearlyTallerOne) {
    RobotPictureChoice choice({60, 60}, 100);
    choice.Choose(std::array{500.0F, 400.0F});
    choice.Choose(std::array{500.0F, 550.0F});
    EXPECT_EQ(choice.Order(), Order{0});
    choice.Choose(std::array{500.0F, 650.0F});
    EXPECT_EQ(choice.Order(), Order{1});
}

TEST(RobotPictures, APartIsAsTallAsItsTallestWearerInView) {
    // Looking down -Z from the origin.
    const glm::mat4 view = glm::perspective(1.0F, 1.0F, 0.1F, 1000.0F);
    const RobotView from{
        .pixelsPerUnit = 1000.0F, .sphereRadius = 0.5F, .boundsHeight = 1.0F};
    const std::array<RobotPiece, 1> first{{{0, 0}}};
    const std::array<RobotPiece, 2> both{{{0, 1}, {1, 0}}};
    std::array<float, 3> heights{};
    TallestWearers(std::vector<RobotToDraw>{
                       {.id = 1, .look = both, .place = {0.0F, 0.0F, -3.0F}},
                       {.id = 2, .look = first, .place = {0.0F, 0.0F, -2.5F}},
                       // Nearer still, but behind the camera.
                       {.id = 3, .look = both, .place = {0.0F, 0.0F, 1.5F}},
                       // Too far to matter.
                       {.id = 4, .look = both, .place = {0.0F, 0.0F, -90.0F}}},
                   from, view, heights);
    EXPECT_FLOAT_EQ(heights[0], 500.0F);
    EXPECT_FLOAT_EQ(heights[1], 400.0F);
    EXPECT_EQ(heights[2], 0.0F);
}

}  // namespace
}  // namespace mechapunk
