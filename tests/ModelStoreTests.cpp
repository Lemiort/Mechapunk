// The model store's keys (task AH4): the metro's meshes ask the boot's models by
// ModelPath, which these tests pin.
#include <gtest/gtest.h>

#include "BootAssets.hpp"
#include "InfraLook.hpp"

// The boot enqueues the city's models by ModelPath and the consumers ask the
// store by it (task AH4); these pin the key's shape and the lookup, without a
// GL context to build a mesh in.
TEST(ModelStore, KeysNameTheFileRelativeToTheWorkingDirectory) {
    EXPECT_EQ(mechapunk::ModelPath("deco", "sunburst"), "models/deco/sunburst.obj");
    EXPECT_EQ(mechapunk::ModelPath("metro", mechapunk::InfraPieceName(mechapunk::InfraPiece::Rail)),
              "models/metro/metro_rail.obj");
}

TEST(ModelStore, TheStoreAnswersByTheKeyTheConsumerAsks) {
    mechapunk::BootAssets assets;
    // Nothing prepared, and a store that lacks the path, both answer nothing.
    EXPECT_EQ(mechapunk::PreparedModel(nullptr, "models/cube.obj"), nullptr);
    EXPECT_EQ(mechapunk::PreparedModel(&assets, "models/cube.obj"), nullptr);
    // The boot stores by ModelPath and the load asks by it, so a piece's key
    // is the same from both sides.
    assets.models[mechapunk::ModelPath("metro", "metro_rail")] = ModelData{};
    const ModelData* found = mechapunk::PreparedModel(
        &assets, mechapunk::ModelPath("metro", mechapunk::InfraPieceName(mechapunk::InfraPiece::Rail)));
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found, &assets.models.at("models/metro/metro_rail.obj"));
}
