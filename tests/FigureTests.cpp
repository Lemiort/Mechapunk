// The robot figure shows its body (task L, step L14): worn legs limp, a lost
// hand is not drawn, a damaged part wears a dent, and what the hands hold is in
// them. And the model store's keys (task AH4): the parts' and the metro's
// meshes ask the boot's models by ModelPath, which these tests pin.
#include <gtest/gtest.h>

#include <cstddef>

#include <glm/ext/vector_float3.hpp>

#include "BootAssets.hpp"
#include "InfraLook.hpp"
#include "Props.hpp"

namespace {
using mechapunk::FigureBody;
// Not `Pose`: the engine has a global type of that name (Animation.hpp).
using FigurePose = mechapunk::Pose;

constexpr glm::vec3 kAccent{0.5F, 0.5F, 0.5F};

std::size_t Parts(const FigureBody& body, FigurePose pose = FigurePose::Walking) {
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

// REQ-066
TEST(Figure, DamagedPartsWearADent) {
    const std::size_t whole = Parts({});
    EXPECT_EQ(Parts({.dents = 0b00001}), whole + 1);
    EXPECT_EQ(Parts({.dents = 0b11111}), whole + 5);
    // A seated figure shows the dents of its head and its torso.
    EXPECT_EQ(Parts({.dents = 0b00011}, FigurePose::Sitting), Parts({}, FigurePose::Sitting) + 2);
}

// REQ-066
TEST(Figure, ALimpHalvesOneLegsSwing) {
    const auto left = [](const FigureBody& body) {
        for (const mechapunk::PropPart& part : mechapunk::RobotFigure(FigurePose::Walking, 1.0F, kAccent, body)) {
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
    EXPECT_EQ(mechapunk::RobotFigure(FigurePose::Walking, 1.0F, kAccent, mechapunk::Carried::ShoppingBag).size(),
              Parts({.shopping = true}));
    EXPECT_EQ(mechapunk::RobotFigure(FigurePose::Walking, 1.0F, kAccent, mechapunk::Carried::Parcel).size(),
              Parts({.parcel = true}));
}

// The boot enqueues the city's models by ModelPath and the consumers ask the
// store by it (task AH4); these pin the key's shape and the lookup, without a
// GL context to build a mesh in.
TEST(ModelStore, KeysNameTheFileRelativeToTheWorkingDirectory) {
    EXPECT_EQ(mechapunk::ModelPath("deco", "sunburst"), "models/deco/sunburst.obj");
    EXPECT_EQ(mechapunk::ModelPath("robot", mechapunk::PartMeshName(mechapunk::PartMesh::RobotHead)),
              "models/robot/robot_head.obj");
    EXPECT_EQ(mechapunk::ModelPath("metro", mechapunk::InfraPieceName(mechapunk::InfraPiece::Rail)),
              "models/metro/metro_rail.obj");
}

TEST(ModelStore, TheStoreAnswersByTheKeyTheConsumerAsks) {
    mechapunk::BootAssets assets;
    // Nothing prepared, and a store that lacks the path, both answer nothing.
    EXPECT_EQ(mechapunk::PreparedModel(nullptr, "models/cube.obj"), nullptr);
    EXPECT_EQ(mechapunk::PreparedModel(&assets, "models/cube.obj"), nullptr);
    // The boot stores by ModelPath and the load asks by it, so a part's key
    // is the same from both sides.
    assets.models[mechapunk::ModelPath("robot", "robot_torso")] = ModelData{};
    const ModelData* found =
        mechapunk::PreparedModel(&assets,
                                 mechapunk::ModelPath("robot", mechapunk::PartMeshName(
                                                                 mechapunk::PartMesh::RobotTorso)));
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found, &assets.models.at("models/robot/robot_torso.obj"));
}
