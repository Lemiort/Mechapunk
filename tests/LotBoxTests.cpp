// Where a click meets a building (LotBox.hpp): on its own lot, whichever way it
// faces.

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <set>

#include "LotBox.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// A ray straight down meets a building just inside every corner of its lot, and
// misses it just outside.
// REQ-124
TEST(LotBox, AClickMeetsABuildingOnItsWholeLotAndNowhereElse) {
    constexpr float kUnit = 0.1F;
    constexpr float kHeight = 3.0F;
    std::set<std::uint8_t> facings;
    std::set<std::uint32_t> widths;
    for (const std::uint64_t seed : {11U, 12U, 13U}) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = 800});
        const sim::City& city = world.State().city;
        for (const sim::Building& building : city.buildings) {
            const std::uint8_t facing = sim::FacingOf(city, building.frontage);
            facings.insert(facing);
            widths.insert(building.lotWidth);
            const mechapunk::WorldBox box = mechapunk::LotBox(
                mechapunk::LotCenterOnGround(city, building, kUnit), static_cast<float>(building.lotWidth) * 0.5F * kUnit,
                static_cast<float>(building.lotDepth) * 0.5F * kUnit, facing, kHeight);
            const sim::LandRect lot = sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
            const auto meets = [&](float x, float z) {
                return mechapunk::EntryOf({.origin = {x * kUnit, 10.0F, z * kUnit}, .direction = {0.0F, -1.0F, 0.0F}}, box);
            };
            for (const float in : {0.25F, -0.25F}) {
                const auto x0 = static_cast<float>(lot.x0) + in;
                const auto x1 = static_cast<float>(lot.x1) - in;
                const auto z0 = static_cast<float>(lot.z0) + in;
                const auto z1 = static_cast<float>(lot.z1) - in;
                const float x = (x0 + x1) * 0.5F;
                const float z = (z0 + z1) * 0.5F;
                const std::array points{std::array{x0, z}, std::array{x1, z}, std::array{x, z0}, std::array{x, z1}};
                for (const auto& point : points) {
                    const auto distance = meets(point[0], point[1]);
                    EXPECT_EQ(distance.has_value(), in > 0.0F) << building.name << " facing " << int{facing};
                    if (distance) {
                        EXPECT_NEAR(*distance, 10.0F - kHeight, 0.001F);
                    }
                }
            }
        }
    }
    EXPECT_EQ(facings.size(), 4U);
    EXPECT_GT(widths.size(), 2U);
}
