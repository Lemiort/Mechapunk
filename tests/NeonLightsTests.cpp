// Which light shines for which neon sign as buildings come and go
// (NeonLights.hpp).

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

#include "NeonLights.hpp"

using mechapunk::LightSign;
using mechapunk::NeonLight;
using mechapunk::RetireLights;
using mechapunk::sim::EntityId;

// A later building's sign takes the light of a removed one, and the scene adds
// a light only when none is free.
// REQ-040
TEST(NeonLights, ANewSignTakesARemovedBuildingsLight) {
    constexpr EntityId kFirst{1};
    constexpr EntityId kSecond{2};
    constexpr EntityId kLater{3};
    std::vector<NeonLight> lights;
    // Street lamps and the like stand before the signs' lights.
    std::size_t scene = 5;
    const auto raise = [&](EntityId building, float x) {
        const bool added = LightSign(lights, {.lightIndex = scene, .building = building, .position = {x, 0.0F, 0.0F}});
        scene += added ? 1 : 0;
        return added;
    };
    EXPECT_TRUE(raise(kFirst, 1.0F));
    EXPECT_TRUE(raise(kFirst, 2.0F));
    EXPECT_TRUE(raise(kSecond, 3.0F));
    EXPECT_EQ(scene, 8U);

    RetireLights(lights, kFirst);
    EXPECT_TRUE(lights.at(0).retired);
    EXPECT_TRUE(lights.at(1).retired);
    EXPECT_FALSE(lights.at(2).retired);

    EXPECT_FALSE(raise(kLater, 4.0F));
    ASSERT_EQ(lights.size(), 3U);
    EXPECT_EQ(lights.at(0).lightIndex, 5U);
    EXPECT_EQ(lights.at(0).building, kLater);
    EXPECT_FLOAT_EQ(lights.at(0).position.x, 4.0F);
    EXPECT_FALSE(lights.at(0).retired);
    EXPECT_FALSE(raise(kLater, 5.0F));
    EXPECT_EQ(lights.at(1).lightIndex, 6U);
    // None is free now.
    EXPECT_TRUE(raise(kLater, 6.0F));
    EXPECT_EQ(lights.back().lightIndex, 8U);
    EXPECT_EQ(lights.at(2).building, kSecond);
}
