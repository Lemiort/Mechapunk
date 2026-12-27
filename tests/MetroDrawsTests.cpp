// REQ-261: the metro's pieces, shared by the city view and the viewer.

#include <algorithm>

#include <gtest/gtest.h>

#include "MetroDraws.hpp"

using namespace mechapunk;

namespace {

constexpr float kUnit = 0.05F;  // World units per meter.

LineFrame Frame() {
    return {.origin = {0.0F, 8.0F * kUnit, 0.0F}, .along = {1.0F, 0.0F, 0.0F}, .across = {0.0F, 0.0F, 1.0F}};
}

std::size_t CountOf(const MetroPieces& pieces, InfraPiece piece) {
    return static_cast<std::size_t>(
        std::ranges::count_if(pieces.infra, [piece](const InfraItem& item) { return item.piece == piece; }));
}

}  // namespace

TEST(MetroDraws, ADepotHasASidingForEachTrainAskedFor) {
    for (std::uint32_t trains = 1; trains <= 5; ++trains) {
        EXPECT_EQ(CountOf(EdgeDepotPieces(Frame(), trains), InfraPiece::BufferStop), trains);
        EXPECT_EQ(CountOf(DepotSample(true, trains), InfraPiece::BufferStop), trains);
    }
}

TEST(MetroDraws, ALaidRoofDepotKeepsOnlyItsDeckAndShed) {
    const DepotPlace depot{.sidings = {0.0F, -4.2F}};
    EXPECT_EQ(CountOf(RoofDepotPieces(Frame(), depot, 200.0F, true), InfraPiece::Rail), 0U);
    EXPECT_GT(CountOf(RoofDepotPieces(Frame(), depot, 200.0F, false), InfraPiece::Rail), 0U);
    EXPECT_FALSE(RoofDepotPieces(Frame(), depot, 200.0F, true).boxes.empty());
}

TEST(MetroDraws, APlatformHasTwoStairsAndTwoSigns) {
    const PlatformFrame frame{.middle = {0.0F, 9.0F * kUnit, 0.0F}, .along = {1.0F, 0.0F, 0.0F},
                              .out = {0.0F, 0.0F, 1.0F}};
    const MetroPieces pieces = StationPieces(frame);
    EXPECT_EQ(CountOf(pieces, InfraPiece::SignPost), 2U);
    EXPECT_EQ(pieces.beams.size(), 8U);  // A stringer and a handrail at each side of two stairs.
    EXPECT_LT(StairsBeside(frame, -1.0F).bottom.x, -StairsBeside(frame, -1.0F).bottom.y);
    EXPECT_GT(StairsBeside(frame, 1.0F).bottom.x, 0.0F);
}

// REQ-210
// REQ-211
TEST(MetroDraws, TheRoofIsOnePaneOfGlassInACurb) {
    const MetroPieces roof = StationRoofPieces(
        {.middle = {0.0F, 9.0F * kUnit, 0.0F}, .along = {1.0F, 0.0F, 0.0F}, .out = {0.0F, 0.0F, 1.0F}});
    ASSERT_EQ(roof.boxes.size(), 5U);
    const std::vector<ObjectDraw> draws = MetroObjectDraws(roof);
    EXPECT_EQ(std::ranges::count_if(draws, &ObjectDraw::glass), 1);
    // In meters: the pane is 24.3 m long.
    EXPECT_NEAR(draws.front().transform.scale.x, 24.3F, 1e-3F);
    // The pane lies 3.55 to 3.6 m over the platform, over its whole width,
    // and lets the riders under it show.
    const MetroBox& pane = roof.boxes.front();
    EXPECT_NEAR(pane.minimum.y, (9.0F + 3.55F) * kUnit, 1e-4F);
    EXPECT_NEAR(pane.maximum.y, (9.0F + 3.6F) * kUnit, 1e-4F);
    EXPECT_NEAR(pane.maximum.z - pane.minimum.z, 3.14F * kUnit, 1e-4F);
    EXPECT_GT(pane.opacity, 0.0F);
    EXPECT_LT(pane.opacity, 1.0F);
}

TEST(MetroDraws, ATrainOfTwoIsTwoCars) {
    const std::vector<ObjectDraw> one = TrainObjectDraws({.cars = 1});
    const std::vector<ObjectDraw> two = TrainObjectDraws({.cars = 2});
    ASSERT_EQ(two.size(), 2 * one.size());
    // The bodies' middles are 13.6 m apart.
    float low = 0.0F;
    float high = 0.0F;
    for (const ObjectDraw& draw : two) {
        if (draw.mesh == "models/metro/metro_body") {
            low = std::min(low, draw.transform.position.x);
            high = std::max(high, draw.transform.position.x);
        }
    }
    EXPECT_NEAR(high - low, 13.6F, 1e-3F);
}

TEST(MetroDraws, OpenDoorsStandFurtherOut) {
    const auto reach = [](float doors) {
        float out = 0.0F;
        for (const ObjectDraw& draw : TrainObjectDraws({.cars = 1, .doors = doors})) {
            if (draw.mesh == "models/metro/metro_door") {
                out = std::max(out, std::abs(draw.transform.position.z));
            }
        }
        return out;
    };
    EXPECT_GT(reach(1.0F), reach(0.0F));
}

TEST(MetroDraws, ATrainsLampsStandWithItsCars) {
    EXPECT_TRUE(TrainLampsOf({}).saloons.empty());
    const TrainLamps lamps = TrainLampsOf({.lamps = CarLamps::Head});
    EXPECT_EQ(lamps.saloons.size(), 2U);
    ASSERT_EQ(lamps.beams.size(), 1U);
    EXPECT_GT(lamps.beams.front().beamTarget.x, lamps.beams.front().headlamp.x);
}
