// REQ-307: the central station's hall on its lot, and a train at its platform.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include <glm/geometric.hpp>

#include <gtest/gtest.h>

#include "IntercityTrain.hpp"
#include "ModelBounds.hpp"
#include "StationHall.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Intercity.hpp"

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

// REQ-310: the way of a newcomer from its seat to the street.
TEST(StationHall, NewcomersWalkFromTheirSeatsToTheStreet) {
    const float edge = kStationTracks.back() - kIntercityHalfWidthMeters;
    for (const std::uint32_t platform : {0U, 1U}) {
        const float side = platform == 0 ? 1.0F : -1.0F;
        const IntercityPoses cars = PosesOnStraight({side * kStationTracks.back(), kStationTrackMeters, kStationTrainZ}, {0.0F, 0.0F, -1.0F});
        for (std::uint32_t car = 0; car < sim::kIntercitySeats.size(); ++car) {
            for (std::uint32_t place = 0; place < sim::kIntercitySeats.at(car); ++place) {
                const std::uint32_t door = sim::IntercityDoorOf(car, place);
                const std::vector<glm::vec3> way = AlightWay(platform, car, place, door);
                const std::vector<glm::vec3> on = HallWay(platform, place);
                EXPECT_LT(glm::distance(way.front(), SeatOf(cars.at(car), car, place).position), 0.001F);
                EXPECT_LT(glm::distance(way.back(), on.front()), 0.001F);
                float length = 0.0F;
                for (std::size_t point = 1; point < way.size(); ++point) {
                    length += glm::distance(way[point - 1], way[point]);
                    // Through the car's wall at a door only.
                    const bool wasIn = way[point - 1].x * side > edge;
                    const bool isIn = way[point].x * side > edge && way[point].z > kStationPlatformFrom;
                    if (wasIn && !isIn && way[point - 1].z > kStationPlatformFrom) {
                        const float along = kStationTrainZ - way[point].z;
                        EXPECT_TRUE(std::ranges::any_of(IntercityDoors(), [&](float at) { return std::abs(at - along) < 0.01F; }))
                            << "car " << car << " place " << place;
                        EXPECT_FLOAT_EQ(way[point].z, way[point - 1].z);
                    }
                }
                // It takes the time the simulation gives it, at a walk.
                const auto timed = static_cast<float>(sim::AlightMeters(car, place));
                EXPECT_NEAR(length / timed, 1.0F, 0.15F) << "car " << car << " place " << place;
                // Out by one of the five doorways, onto the pavement before the lot.
                EXPECT_LT(std::abs(std::abs(on[1].x) - 8.0F), 2.6F - 0.5F);
                EXPECT_FLOAT_EQ(on[1].x, on[2].x);
                EXPECT_LT(on.back().z, static_cast<float>(-sim::kStationDepthMeters) * 0.5F);
            }
        }
    }
}

TEST(StationHall, NewcomersSitOnTheModelsSeats) {
    for (std::uint32_t car = 0; car < sim::kIntercitySeats.size(); ++car) {
        const bool cab = kIntercityCars.at(car).cab;
        const std::vector<glm::vec3> model = PointsOfModel(cab ? "models/intercity/intercity_nose_seats" : "models/intercity/intercity_middle_seats");
        const IntercityPose pose{};
        for (std::uint32_t place = 0; place < sim::kIntercitySeats.at(car); ++place) {
            const IntercitySeat seat = SeatOf(pose, car, place);
            const float turned = kIntercityCars.at(car).turned ? -1.0F : 1.0F;
            const glm::vec3 local{seat.position.x * turned, 0.0F, seat.position.z * turned};
            // A corner of the cushion, a little to its side and before it.
            EXPECT_TRUE(std::ranges::any_of(model, [&](const glm::vec3& at) {
                return std::abs(at.x - local.x - 0.23F) < 0.01F && std::abs(at.z - local.z - 0.23F) < 0.01F;
            })) << "car " << car << " place " << place;
        }
    }
}
