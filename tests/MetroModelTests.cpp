// The metro car's models (task T1): the OBJ files scripts/export_forma.py
// writes to assets/models/metro/ from assets/forma/metro_*.forma. They are read
// as plain vertices: every car model stays within the car's sizes, the body
// leaves the four door openings free, and a door leaf is 0.65 x 1.95 m.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

const std::filesystem::path kModelDirectory{MECHAPUNK_MODEL_DIR};

struct Vertex {
    float x{};
    float y{};
    float z{};
};

// The `v` lines of a metro model's OBJ.
std::vector<Vertex> VerticesOf(std::string_view name) {
    std::ifstream in(kModelDirectory / "metro" / (std::string{name} + ".obj"));
    std::vector<Vertex> vertices;
    std::string line;
    while (std::getline(in, line)) {
        if (line.starts_with("v ")) {
            std::istringstream fields(line.substr(2));
            Vertex vertex;
            fields >> vertex.x >> vertex.y >> vertex.z;
            vertices.push_back(vertex);
        }
    }
    return vertices;
}

// The models in the car's own axes: y up from the rail, x across, z along
// the car with the cab toward +z (task T, "Design").
constexpr std::array<std::string_view, 9> kCarModels{
    "metro_body",           "metro_mask",          "metro_glass",
    "metro_underframe",     "metro_interior",      "metro_poles",
    "metro_lights_accent",  "metro_headlights_accent", "metro_taillights_accent"};

// Within x +-1.45, y 0 to 3.3, z +-6.55, a millimetre's rounding allowed.
constexpr float kHalfWidth = 1.45F;
constexpr float kHeight = 3.3F;
constexpr float kHalfLength = 6.55F;
constexpr float kRounding = 0.001F;

}  // namespace

TEST(MetroModel, EveryCarModelStaysWithinTheCar) {
    for (const std::string_view name : kCarModels) {
        const std::vector<Vertex> vertices = VerticesOf(name);
        ASSERT_FALSE(vertices.empty()) << name << ": run python scripts/export_forma.py";
        for (const Vertex& vertex : vertices) {
            EXPECT_LE(std::abs(vertex.x), kHalfWidth + kRounding) << name;
            EXPECT_GE(vertex.y, -kRounding) << name;
            EXPECT_LE(vertex.y, kHeight + kRounding) << name;
            EXPECT_LE(std::abs(vertex.z), kHalfLength + kRounding) << name;
        }
    }
}

TEST(MetroModel, TheBodyLeavesTheDoorOpeningsFree) {
    // The openings: 1.3 m wide, from the floor (0.45 m) to 2.40 m, their
    // middles at z = +-3.4 on both sides (sim::kDoorAlongMm). A vertex on an
    // opening's edge is the frame; one inside it, 1 cm from every edge, would
    // be shell standing in a doorway.
    constexpr float kMargin = 0.01F;
    const std::vector<Vertex> vertices = VerticesOf("metro_body");
    ASSERT_FALSE(vertices.empty());
    for (const Vertex& vertex : vertices) {
        for (const float middle : {3.4F, -3.4F}) {
            const bool inside = std::abs(vertex.x) > 1.2F &&
                                vertex.y > 0.45F + kMargin && vertex.y < 2.40F - kMargin &&
                                std::abs(vertex.z - middle) < 0.65F - kMargin;
            EXPECT_FALSE(inside) << vertex.x << " " << vertex.y << " " << vertex.z;
        }
    }
}

TEST(MetroModel, ADoorLeafIsSixtyFiveByOneNinetyFive) {
    const std::vector<Vertex> vertices = VerticesOf("metro_door");
    ASSERT_FALSE(vertices.empty());
    const auto [minY, maxY] = std::ranges::minmax(vertices, {}, &Vertex::y);
    const auto [minZ, maxZ] = std::ranges::minmax(vertices, {}, &Vertex::z);
    EXPECT_NEAR(maxZ.z - minZ.z, 0.65F, 0.02F);
    EXPECT_NEAR(maxY.y - minY.y, 1.95F, 0.02F);
    // Leaf-local: its foot on the floor, its middle on z = 0.
    EXPECT_NEAR(minY.y, 0.0F, 0.02F);
    EXPECT_NEAR(minZ.z + maxZ.z, 0.0F, 0.02F);
}
