// REQ-155
// REQ-282
// What moves is left out of a picture only when neither it nor its shadow can
// be seen (ShadowReach.hpp).

#include <gtest/gtest.h>

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>

#include "ShadowReach.hpp"

namespace mechapunk {
namespace {

// Looks along -z from two units over the ground, 60 degrees wide.
glm::mat4 View() {
    return glm::perspective(glm::radians(60.0F), 1.0F, 0.1F, 100.0F) *
           glm::lookAt(glm::vec3{0.0F, 2.0F, 0.0F}, glm::vec3{0.0F, 2.0F, -1.0F}, glm::vec3{0.0F, 1.0F, 0.0F});
}

Bounds BoxAt(glm::vec3 middle) {
    return {.min = middle - glm::vec3{0.5F}, .max = middle + glm::vec3{0.5F}};
}

TEST(ShadowReach, KeepsWhatIsInView) {
    const ShadowReach reach(View(), {0.0F, -1.0F, 0.0F});
    EXPECT_TRUE(reach.Needs(BoxAt({0.0F, 2.0F, -10.0F})));
    EXPECT_FALSE(reach.Needs(BoxAt({0.0F, 2.0F, 10.0F})));
    EXPECT_FALSE(reach.Needs(BoxAt({40.0F, 2.0F, -10.0F})));
}

TEST(ShadowReach, KeepsWhatThrowsItsShadowIntoView) {
    // Right of the view, and the low sun shines from there or from the left.
    const Bounds box = BoxAt({15.0F, 6.0F, -10.0F});
    const glm::vec3 left = glm::normalize(glm::vec3{-1.0F, -0.3F, 0.0F});
    EXPECT_TRUE(ShadowReach(View(), left).Needs(box));
    EXPECT_FALSE(ShadowReach(View(), {-left.x, left.y, 0.0F}).Needs(box));
    // Its shadow ends on the ground, short of a view farther off.
    EXPECT_FALSE(ShadowReach(View(), left).Needs(BoxAt({60.0F, 6.0F, -10.0F})));
}

TEST(ShadowReach, KeepsAShadowThatCrossesTheViewAndEndsPastIt) {
    const glm::vec3 way = glm::normalize(glm::vec3{-1.0F, -0.05F, 0.0F});
    EXPECT_TRUE(ShadowReach(View(), way).Needs(BoxAt({30.0F, 4.0F, -10.0F})));
}

TEST(ShadowReach, KeepsEverythingUnderLightThatNeverComesDown) {
    EXPECT_TRUE(ShadowReach(View(), {1.0F, 0.0F, 0.0F}).Needs(BoxAt({40.0F, 2.0F, 10.0F})));
}

}  // namespace
}  // namespace mechapunk
