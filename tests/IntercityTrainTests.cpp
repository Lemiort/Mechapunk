// REQ-307: the intercity train's length, cabs, doors and lamps.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "IntercityTrain.hpp"
#include "ModelBounds.hpp"

using namespace mechapunk;

namespace {

constexpr glm::vec3 kAhead{0.0F, 0.0F, 1.0F};

std::vector<ObjectDraw> Pieces(const TrainChoice& choice, IntercityPiece piece) {
    std::vector<ObjectDraw> found = IntercityDraws(glm::vec3(0.0F), kAhead, choice);
    std::erase_if(found, [&](const ObjectDraw& draw) { return !draw.mesh.ends_with(std::string{"/"} + IntercityPieceName(piece)); });
    return found;
}

}  // namespace

TEST(IntercityTrain, IsAsLongAsThePlatformsWereMadeFor) {
    const DrawBounds bounds = BoundsOf(IntercityDraws(glm::vec3(0.0F), kAhead, {}), BoundsOfModel);
    // specs/008-civic-centre/contracts/centre-geometry.md: 78 m, at platforms of 80.
    EXPECT_FLOAT_EQ(kIntercityTrainMeters, 78.0F);
    EXPECT_NEAR(bounds.maximum.z - bounds.minimum.z, kIntercityTrainMeters, 0.15F);
    EXPECT_LE(std::max(bounds.maximum.x, -bounds.minimum.x), kIntercityHalfWidthMeters + 0.02F);
    EXPECT_GT(bounds.minimum.y, 0.0F);
}

TEST(IntercityTrain, CarsFollowEachOtherWithoutAGap) {
    float front = kIntercityTrainMeters * 0.5F;
    for (const IntercityCar& car : kIntercityCars) {
        const float half = (car.cab ? kIntercityNoseMeters : kIntercityMiddleMeters) * 0.5F;
        EXPECT_NEAR(car.along + half, front, 1e-3F);
        front -= 2.0F * half;
    }
    EXPECT_NEAR(front, -kIntercityTrainMeters * 0.5F, 1e-3F);
}

TEST(IntercityTrain, HasACabAtBothEnds) {
    const std::vector<ObjectDraw> noses = Pieces({}, IntercityPiece::Nose);
    ASSERT_EQ(noses.size(), 2U);
    EXPECT_GT(noses.front().transform.position.z, 0.0F);
    EXPECT_NEAR(noses.front().transform.rotationDegrees.y, 0.0F, 1e-3F);
    EXPECT_LT(noses.back().transform.position.z, 0.0F);
    EXPECT_NEAR(std::abs(noses.back().transform.rotationDegrees.y), 180.0F, 1e-3F);
}

TEST(IntercityTrain, LampsAreWhiteAheadAndRedBehind) {
    EXPECT_TRUE(Pieces({}, IntercityPiece::Lamps).empty());
    for (const CarLamps front : {CarLamps::Head, CarLamps::Tail}) {
        const std::vector<ObjectDraw> lamps = Pieces({.lamps = front}, IntercityPiece::Lamps);
        ASSERT_EQ(lamps.size(), 2U);
        const bool ahead = front == CarLamps::Head;
        EXPECT_EQ(lamps.front().color.y > 0.5F, ahead);
        EXPECT_EQ(lamps.back().color.y > 0.5F, !ahead);
        const TrainLamps lights = IntercityLampsOf(glm::vec3(0.0F), kAhead, {.lamps = front});
        ASSERT_EQ(lights.beams.size(), 1U);
        EXPECT_EQ(lights.beams.front().headlamp.z > 0.0F, ahead);
        EXPECT_GT(std::abs(lights.beams.front().beamTarget.z), std::abs(lights.beams.front().headlamp.z));
    }
}

TEST(IntercityTrain, DoorsOpenOnTheSideAskedFor) {
    const std::vector<ObjectDraw> closed = Pieces({}, IntercityPiece::Door);
    ASSERT_EQ(IntercityDoors().size(), 8U);
    ASSERT_EQ(closed.size(), 2U * IntercityDoors().size());
    for (const int side : {0, 1}) {
        const std::vector<ObjectDraw> open = Pieces({.doors = 1.0F, .side = side}, IntercityPiece::Door);
        ASSERT_EQ(open.size(), closed.size());
        for (std::size_t door = 0; door < open.size(); ++door) {
            // Facing +z the right is toward -x.
            const glm::vec3 before = closed[door].transform.position;
            const glm::vec3 after = open[door].transform.position;
            const bool opens = (before.x < 0.0F) == (side == 0);
            EXPECT_NEAR(std::abs(after.z - before.z), opens ? kIntercityDoorMeters : 0.0F, 1e-3F);
            EXPECT_EQ(std::abs(after.x) > std::abs(before.x), opens);
            EXPECT_NEAR(before.y, kIntercityFloorMeters, 1e-4F);
        }
    }
}

TEST(IntercityTrain, EveryDoorStandsInAnOpeningOfItsCar) {
    std::size_t next = 0;
    for (const IntercityCar& car : kIntercityCars) {
        const std::vector<glm::vec3> shell = PointsOfModel(
            std::string{"models/intercity/"} + IntercityPieceName(car.cab ? IntercityPiece::Nose : IntercityPiece::Middle));
        for (int door = 0; door < 2; ++door) {
            const float along = IntercityDoors().at(next++) - car.along;
            const float own = car.turned ? -along : along;  // In the model's axes.
            for (const float side : {-1.0F, 1.0F}) {
                // The opening's four corners are cut in the wall, and no wall stands in it.
                std::size_t corners = 0;
                for (const float edge : {own - (kIntercityDoorMeters * 0.5F), own + (kIntercityDoorMeters * 0.5F)}) {
                    for (const float height : {kIntercityFloorMeters, kIntercityFloorMeters + 2.0F}) {
                        corners += std::ranges::any_of(shell, [&](const glm::vec3& at) {
                            return at.x * side > 1.3F && std::abs(at.z - edge) < 0.01F && std::abs(at.y - height) < 0.01F;
                        }) ? 1U : 0U;
                    }
                }
                EXPECT_EQ(corners, 4U) << "door at " << along + car.along;
                EXPECT_TRUE(std::ranges::none_of(shell, [&](const glm::vec3& at) {
                    return at.x * side > 1.3F && std::abs(at.z - own) < 0.5F && at.y > 1.2F && at.y < 3.1F;
                })) << "door at " << along + car.along;
            }
        }
    }
    EXPECT_EQ(next, IntercityDoors().size());
}

// REQ-344: the box of every car holds all that is drawn of it, and little more.
TEST(IntercityTrain, AClickMeetsTheWholeCar) {
    const IntercityPoses train = PosesOnStraight(glm::vec3(0.0F), kAhead);
    for (std::size_t car = 0; car < train.size(); ++car) {
        IntercityPoses alone = train;
        for (std::size_t other = 0; other < alone.size(); ++other) {
            alone.at(other).hidden = other != car;
        }
        const DrawBounds bounds = BoundsOf(IntercityDraws(alone, {}), BoundsOfModel);
        const CarBox box = IntercityCarBox(car);
        const float middle = train.at(car).position.z;
        EXPECT_NEAR(bounds.minimum.x, box.low.x, 0.1F) << car;
        EXPECT_NEAR(bounds.maximum.x, box.high.x, 0.1F) << car;
        EXPECT_NEAR(bounds.maximum.y, box.high.y, 0.1F) << car;
        EXPECT_NEAR(bounds.minimum.z - middle, box.low.z, 0.7F) << car;
        EXPECT_NEAR(bounds.maximum.z - middle, box.high.z, 0.7F) << car;
    }
}
