// The robot figure shows its body (task L, step L14): worn legs limp, a lost
// hand is not drawn, a damaged part wears a dent, and what the hands hold is in
// them.
#include <gtest/gtest.h>

#include <cstddef>

#include <glm/ext/vector_float3.hpp>

#include "Props.hpp"

namespace {
using mechapunk::FigureBody;
using mechapunk::Pose;

constexpr glm::vec3 kAccent{0.5F, 0.5F, 0.5F};

std::size_t Parts(const FigureBody& body, Pose pose = Pose::Walking) {
    return mechapunk::RobotFigure(pose, 1.0F, kAccent, body).size();
}
}  // namespace

TEST(Figure, ALostHandIsNotDrawn) {
    const std::size_t whole = Parts({});
    EXPECT_EQ(Parts({.leftHand = false}), whole - 1);
    EXPECT_EQ(Parts({.leftHand = false, .rightHand = false}), whole - 2);
}

TEST(Figure, HeldItemsAreInTheHands) {
    const std::size_t empty = Parts({});
    EXPECT_GT(Parts({.shopping = true}), empty);
    EXPECT_GT(Parts({.parcel = true}), empty);
    EXPECT_EQ(Parts({.baton = true}), empty + 1);
    EXPECT_EQ(Parts({.tool = true}), empty + 1);
}

TEST(Figure, DamagedPartsWearADent) {
    const std::size_t whole = Parts({});
    EXPECT_EQ(Parts({.dents = 0b00001}), whole + 1);
    EXPECT_EQ(Parts({.dents = 0b11111}), whole + 5);
    // A seated figure shows the dents of its head and its torso.
    EXPECT_EQ(Parts({.dents = 0b00011}, Pose::Sitting), Parts({}, Pose::Sitting) + 2);
}

TEST(Figure, ALimpHalvesOneLegsSwing) {
    const auto left = [](const FigureBody& body) {
        for (const mechapunk::PropPart& part : mechapunk::RobotFigure(Pose::Walking, 1.0F, kAccent, body)) {
            if (part.pivot.x < -0.1F && part.pivot.x > -0.12F && part.size.x > 0.16F) {
                return part.angleX;
            }
        }
        return 0.0F;
    };
    EXPECT_NE(left({}), 0.0F);
    EXPECT_FLOAT_EQ(left({.limp = true}), left({}) * 0.5F);
}

TEST(Figure, TheOldCarriedOverloadStillDrawsBagAndParcel) {
    EXPECT_EQ(mechapunk::RobotFigure(Pose::Walking, 1.0F, kAccent, mechapunk::Carried::ShoppingBag).size(),
              Parts({.shopping = true}));
    EXPECT_EQ(mechapunk::RobotFigure(Pose::Walking, 1.0F, kAccent, mechapunk::Carried::Parcel).size(),
              Parts({.parcel = true}));
}
