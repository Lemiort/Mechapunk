// REQ-307: the central station's hall on its lot, and a train at its platform.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>

#include <gtest/gtest.h>

#include "IntercityTrain.hpp"
#include "ModelBounds.hpp"
#include "StationHall.hpp"
#include "mechapunk/sim/Centre.hpp"

using namespace mechapunk;

TEST(StationHall, EveryPieceHasItsModel) {
    for (std::size_t piece = 0; piece < kStationPieces; ++piece) {
        const std::string name = StationPieceName(static_cast<StationPiece>(piece));
        EXPECT_TRUE(std::filesystem::exists(std::filesystem::path{MECHAPUNK_ASSET_DIR} / "models/centre" / (name + ".obj"))) << name;
    }
}

TEST(StationHall, StandsOnItsLot) {
    const DrawBounds bounds = BoundsOf(StationHallDraws(false), BoundsOfModel);
    // Ornament may stand out over the lot's edge by a meter, as on City Hall.
    constexpr float kOut = 1.0F;
    constexpr float kHalfWidth = static_cast<float>(sim::kStationWidthMeters) * 0.5F;
    constexpr float kHalfDepth = static_cast<float>(sim::kStationDepthMeters) * 0.5F;
    EXPECT_LE(std::max(bounds.maximum.x, -bounds.minimum.x), kHalfWidth + kOut);
    EXPECT_LE(std::max(bounds.maximum.z, -bounds.minimum.z), kHalfDepth + kOut);
    EXPECT_GE(bounds.minimum.y, -0.01F);
}

TEST(StationHall, WithoutItsVaultOneSeesThePlatforms) {
    const auto has = [](bool open, StationPiece piece) {
        return std::ranges::any_of(StationHallDraws(open), [&](const ObjectDraw& draw) {
            return draw.mesh.ends_with(std::string{"/"} + StationPieceName(piece));
        });
    };
    EXPECT_TRUE(has(false, StationPiece::Glass));
    EXPECT_FALSE(has(true, StationPiece::Glass));
    EXPECT_FALSE(has(true, StationPiece::Roof));
    EXPECT_TRUE(has(true, StationPiece::Platforms));
}

TEST(StationHall, ATrainStandsAtItsPlatformWithoutTouchingIt) {
    const float half = kIntercityTrainMeters * 0.5F;
    EXPECT_GE(kStationTrainZ - half, kStationPlatformFrom);
    EXPECT_LE(kStationTrainZ + half, kStationPlatformTo);
    // One steps from the car's floor onto the platform.
    EXPECT_NEAR(kStationTrackMeters + kIntercityFloorMeters, kStationPlatformMeters, 0.1F);
    // The platforms' edges, read from the model: the points at their top.
    float islandEdge = 0.0F;
    float outerEdge = 100.0F;
    const DrawBounds platforms = BoundsOfModel("models/centre/station_platforms");
    EXPECT_NEAR(platforms.maximum.y, kStationPlatformMeters, 0.01F);
    EXPECT_NEAR(platforms.minimum.z, kStationPlatformFrom, 0.01F);
    EXPECT_NEAR(platforms.maximum.z, kStationPlatformTo, 0.01F);
    for (const glm::vec3& at : PointsOfModel("models/centre/station_platforms")) {
        if (at.y > platforms.maximum.y - 0.01F) {
            const float out = std::abs(at.x);
            (out < kStationTracks.back() ? islandEdge : outerEdge) =
                out < kStationTracks.back() ? std::max(islandEdge, out) : std::min(outerEdge, out);
        }
    }
    for (const float track : kStationTracks) {
        EXPECT_GT(std::abs(track) - kIntercityHalfWidthMeters, islandEdge);
        EXPECT_LT(std::abs(track) + kIntercityHalfWidthMeters, outerEdge);
        // Between the platform and the car's floor no more than a step's gap.
        EXPECT_LT(std::abs(track) - kIntercityHalfWidthMeters - islandEdge, 0.2F);
    }
}
