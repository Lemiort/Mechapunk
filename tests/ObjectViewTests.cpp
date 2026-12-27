// REQ-260: the viewer's command line, camera distances and placeholders.

#include <string_view>
#include <vector>

#include <glm/common.hpp>
#include <gtest/gtest.h>

#include "OrbitCamera.hpp"
#include "PlaceholderItems.hpp"
#include "ViewerOptions.hpp"

using namespace mechapunk;

namespace {

std::optional<ViewerOptions> Parse(const std::vector<std::string_view>& arguments) {
    return ParseViewerOptions(arguments);
}

}  // namespace

TEST(ObjectView, ReadsItsCommandLine) {
    ASSERT_TRUE(Parse({}).has_value());
    EXPECT_TRUE(Parse({})->object.empty());
    EXPECT_EQ(Parse({"--object", "hospital bed"})->object, "hospital bed");
    EXPECT_EQ(Parse({"--pictures", "out"})->pictures, "out");
    EXPECT_FALSE(Parse({"--object"}).has_value());
    EXPECT_FALSE(Parse({"--what", "x"}).has_value());
    EXPECT_FALSE(Parse({"bed"}).has_value());
}

TEST(ObjectView, FramesAnEarAndASkyscraper) {
    constexpr float kUnitsPerMeter = 0.05F;
    OrbitCamera camera({0.0F, 0.0F, 0.0F}, 5.0F, 0.5F * kUnitsPerMeter);
    camera.Focus({}, OrbitCamera::DistanceToSee(0.05F * kUnitsPerMeter));
    EXPECT_FLOAT_EQ(camera.Distance(), 0.5F * kUnitsPerMeter);  // As close as it comes.
    camera.Focus({}, OrbitCamera::DistanceToSee(60.0F * kUnitsPerMeter));
    EXPECT_GT(camera.Distance(), 100.0F * kUnitsPerMeter);
    EXPECT_LT(camera.Distance(), OrbitCamera::kMaxDistance);
}

TEST(ObjectView, EveryItemWithoutAModelHasABoxOnTheGround) {
    for (std::size_t index = 0; index < static_cast<std::size_t>(sim::ItemKind::BodyPart); ++index) {
        const auto kind = static_cast<sim::ItemKind>(index);
        const glm::vec3 size = PlaceholderSize(kind);
        EXPECT_GT(glm::min(size.x, glm::min(size.y, size.z)), 0.0F) << index;
        const std::vector<ObjectDraw> draws = PlaceholderDraws(kind);
        ASSERT_EQ(draws.size(), 1U) << index;
        const DrawBounds bounds = BoundsOf(draws, {});
        EXPECT_FLOAT_EQ(bounds.minimum.y, 0.0F);
        EXPECT_FLOAT_EQ(bounds.minimum.x + bounds.maximum.x, 0.0F);
        EXPECT_FLOAT_EQ(bounds.minimum.z + bounds.maximum.z, 0.0F);
    }
    EXPECT_TRUE(PlaceholderDraws(sim::ItemKind::BodyPart).empty());
}
