// REQ-277
#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>
#include <system_error>
#include <vector>

#include "RobotAssets.hpp"

namespace mechapunk {
namespace {

namespace fs = std::filesystem;

constexpr std::size_t kJoints = 2;

// A tiny part as the file lays it out: four vertices, two fits, and levels
// 0, 1 and 3; the values differ per vertex and fit so a mix-up shows.
struct TinyPart {
    std::string magic{"MPRT"};
    std::uint32_t version{kRobotPartFileVersion};
    std::uint32_t levels[6][2]{{0, 6}, {6, 3}, {0, 0}, {9, 3}, {0, 0}, {0, 0}};
    std::vector<std::uint32_t> indices{0, 1, 2, 2, 1, 3, 0, 1, 3, 0, 2, 3};
    std::uint16_t lastJoint{1};
    float lastWeight{0.25F};

    [[nodiscard]] std::string Bytes() const {
        std::string bytes = magic;
        const auto put = [&bytes](const auto value) {
            bytes.append(reinterpret_cast<const char*>(&value), sizeof(value));
        };
        put(version);
        put(std::uint32_t{4});
        put(static_cast<std::uint32_t>(indices.size()));
        put(std::uint32_t{2});
        put(std::uint32_t{6});
        for (const auto& level : levels) {
            put(level[0]);
            put(level[1]);
        }
        for (int vertex = 0; vertex < 4; ++vertex) {
            put(0.1F * static_cast<float>(vertex));
            put(0.5F);
            put(std::uint16_t{0});
            put(std::uint16_t{1});
            put(std::uint16_t{0});
            put(vertex == 3 ? lastJoint : std::uint16_t{0});
            put(0.5F);
            put(0.25F);
            put(0.0F);
            put(vertex == 3 ? lastWeight : 0.25F);
        }
        for (const std::uint32_t index : indices) {
            put(index);
        }
        for (int fit = 0; fit < 2; ++fit) {
            for (int vertex = 0; vertex < 4; ++vertex) {
                const float base = static_cast<float>(10 * fit + vertex);
                for (const float value : {base, 1.0F, 2.0F, 0.0F, 1.0F, 0.0F,
                                          1.0F, 0.0F, 0.0F, -1.0F}) {
                    put(value);
                }
            }
        }
        return bytes;
    }
};

class RobotAssetsTest : public ::testing::Test {
protected:
    void SetUp() override {
        root_ = fs::temp_directory_path() /
                ("mechapunk-robot-assets-" +
                 std::to_string(std::random_device{}()));
        std::error_code ec;
        fs::remove_all(root_, ec);
        fs::create_directories(root_, ec);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(root_, ec);
    }

    [[nodiscard]] fs::path Write(const std::string& name,
                                 const std::string& bytes) const {
        const fs::path path = root_ / name;
        std::ofstream(path, std::ios::binary) << bytes;
        return path;
    }

    // The reason the reader gives for refusing `bytes`, empty if it reads.
    [[nodiscard]] std::string Refusal(const std::string& bytes) const {
        const auto part =
            ReadRobotPartFile(Write("part.mpart", bytes), kJoints);
        return part ? std::string{} : part.error();
    }

    fs::path root_;
};

TEST_F(RobotAssetsTest, ReadsFitsLevelsJointsAndWeights) {
    const auto part =
        ReadRobotPartFile(Write("part.mpart", TinyPart{}.Bytes()), kJoints);
    ASSERT_TRUE(part.has_value()) << part.error();

    ASSERT_EQ(part->fits.size(), 2U);
    EXPECT_EQ(part->fits[0].positions[3].x, 3.0F);
    EXPECT_EQ(part->fits[1].positions[3].x, 13.0F);
    EXPECT_EQ(part->fits[1].normals[0].y, 1.0F);
    EXPECT_EQ(part->fits[1].tangents[0].w, -1.0F);
    ASSERT_EQ(part->levels.size(), kRobotLevelCount);
    EXPECT_EQ(part->levels[1].firstIndex, 6U);
    EXPECT_EQ(part->levels[1].indexCount, 3U);
    EXPECT_EQ(part->levels[2].indexCount, 0U);
    EXPECT_EQ(part->indices, TinyPart{}.indices);
    ASSERT_EQ(part->skin.size(), 4U);
    EXPECT_EQ(part->skin[3].joints[1], 1U);
    EXPECT_EQ(part->skin[3].joints[3], 1U);
    EXPECT_EQ(part->skin[3].weights[0], 0.5F);
    EXPECT_EQ(part->uvs[2].y, 0.5F);
}

TEST_F(RobotAssetsTest, RefusesAWrongFile) {
    TinyPart magic;
    magic.magic = "NOPE";
    EXPECT_NE(Refusal(magic.Bytes()).find("not a robot part"),
              std::string::npos);
    TinyPart version;
    version.version = kRobotPartFileVersion + 1;
    EXPECT_NE(Refusal(version.Bytes()).find("version"), std::string::npos);
}

TEST_F(RobotAssetsTest, RefusesACutOffFile) {
    const std::string bytes = TinyPart{}.Bytes();
    EXPECT_NE(Refusal(bytes.substr(0, bytes.size() - 4)).find("cut off"),
              std::string::npos);
    EXPECT_NE(Refusal(bytes.substr(0, 10)).find("cut off"), std::string::npos);
}

TEST_F(RobotAssetsTest, RefusesAnIndexJointOrWeightOutOfRange) {
    TinyPart index;
    index.indices.back() = 4;
    EXPECT_NE(Refusal(index.Bytes()).find("index 4 is out of range"),
              std::string::npos);
    TinyPart joint;
    joint.lastJoint = kJoints;
    EXPECT_NE(Refusal(joint.Bytes()).find("uses joint 2"), std::string::npos);
    TinyPart weight;
    weight.lastWeight = 0.5F;
    EXPECT_NE(Refusal(weight.Bytes()).find("weights add up"),
              std::string::npos);
}

TEST_F(RobotAssetsTest, RefusesLevelsThatDoNotFillTheIndices) {
    TinyPart gap;
    gap.levels[1][0] = 9;
    EXPECT_NE(Refusal(gap.Bytes()).find("level 1 starts"), std::string::npos);
    TinyPart short_;
    short_.levels[3][1] = 0;
    EXPECT_NE(Refusal(short_.Bytes()).find("levels covering"),
              std::string::npos);
}

TEST_F(RobotAssetsTest, BuildsOneModelPerFitWithJointsMatchedByName) {
    const auto part =
        ReadRobotPartFile(Write("part.mpart", TinyPart{}.Bytes()), kJoints);
    ASSERT_TRUE(part.has_value()) << part.error();
    // The hip has two joints; the first is the one to bind to.
    Skeleton skeleton;
    skeleton.nodes = {{.name = "root"}, {.name = "hip"}, {.name = "head"}};
    skeleton.joints = {{.node = 1}, {.node = 2}, {.node = 1}};
    const std::vector<std::string> names{"head", "hip"};

    const auto models = BuildRobotFitModels(*part, names, skeleton);
    ASSERT_TRUE(models.has_value()) << models.error();

    ASSERT_EQ(models->size(), 2U);
    for (const ModelData& model : *models) {
        ASSERT_EQ(model.skin.size(), model.vertices.size());
        EXPECT_EQ(model.skin[0].joints[0], 1U);
        EXPECT_EQ(model.skin[0].joints[1], 0U);
        ASSERT_EQ(model.lods.size(), kRobotLevelCount - 1);
        EXPECT_EQ(model.lods[0].parts[0].firstIndex, 6U);
        // A missing level draws nothing and leaves level 0's end alone.
        EXPECT_EQ(model.lods[1].parts[0].firstIndex, model.indices.size());
        EXPECT_EQ(model.lods[1].parts[0].indexCount, 0U);
        for (std::size_t level = 1; level < kRobotLevelCount; ++level) {
            EXPECT_EQ(model.lods[level - 1].error, RobotLevelError(level));
        }
    }
    EXPECT_EQ((*models)[1].vertices[2].position[0], 12.0F);

    const auto lacking = BuildRobotFitModels(
        *part, std::vector<std::string>{"head", "tail"}, skeleton);
    ASSERT_FALSE(lacking.has_value());
    EXPECT_NE(lacking.error().find("'tail'"), std::string::npos);
}

TEST_F(RobotAssetsTest, ReadsTheCatalogueAndToleratesWhatItDoesNotUse) {
    const auto catalogue = ReadRobotCatalogue(Write("catalogue.json",
        R"({"version":1,"joints":["hip","head"],"outfits":[],)"
        R"("parts":[{"name":"Body_Legs","file":"Body_Legs.mpart",)"
        R"("fits":["male","female"],"pictures":{}}]})"));
    ASSERT_TRUE(catalogue.has_value()) << catalogue.error();
    EXPECT_EQ(catalogue->joints.size(), 2U);
    ASSERT_EQ(catalogue->parts.size(), 1U);
    EXPECT_EQ(catalogue->parts[0].file, "Body_Legs.mpart");
    EXPECT_EQ(catalogue->parts[0].fits.size(), 2U);

    const auto newer = ReadRobotCatalogue(
        Write("newer.json", R"({"version":2,"joints":[],"parts":[]})"));
    ASSERT_FALSE(newer.has_value());
    EXPECT_NE(newer.error().find("version 2"), std::string::npos);
    EXPECT_FALSE(ReadRobotCatalogue(Write("short.json", R"({"version":1})"))
                     .has_value());
}

}  // namespace
}  // namespace mechapunk
