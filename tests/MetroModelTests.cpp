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

#include "RouteWalks.hpp"
#include "TrainLook.hpp"

namespace {

const std::filesystem::path kModelDirectory{MECHAPUNK_MODEL_DIR};

struct ObjVertex {
    float x{};
    float y{};
    float z{};
};

// The `v` lines of a metro model's OBJ.
std::vector<ObjVertex> VerticesOf(std::string_view name) {
    std::ifstream in(kModelDirectory / "metro" / (std::string{name} + ".obj"));
    std::vector<ObjVertex> vertices;
    std::string line;
    while (std::getline(in, line)) {
        if (line.starts_with("v ")) {
            std::istringstream fields(line.substr(2));
            ObjVertex vertex;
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
        const std::vector<ObjVertex> vertices = VerticesOf(name);
        ASSERT_FALSE(vertices.empty()) << name << ": run python scripts/export_forma.py";
        for (const ObjVertex& vertex : vertices) {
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
    const std::vector<ObjVertex> vertices = VerticesOf("metro_body");
    ASSERT_FALSE(vertices.empty());
    for (const ObjVertex& vertex : vertices) {
        for (const float middle : {3.4F, -3.4F}) {
            const bool inside = std::abs(vertex.x) > 1.2F &&
                                vertex.y > 0.45F + kMargin && vertex.y < 2.40F - kMargin &&
                                std::abs(vertex.z - middle) < 0.65F - kMargin;
            EXPECT_FALSE(inside) << vertex.x << " " << vertex.y << " " << vertex.z;
        }
    }
}

TEST(MetroModel, ADoorLeafIsSixtyFiveByOneNinetyFive) {
    const std::vector<ObjVertex> vertices = VerticesOf("metro_door");
    ASSERT_FALSE(vertices.empty());
    const auto [minY, maxY] = std::ranges::minmax(vertices, {}, &ObjVertex::y);
    const auto [minZ, maxZ] = std::ranges::minmax(vertices, {}, &ObjVertex::z);
    EXPECT_NEAR(maxZ.z - minZ.z, 0.65F, 0.02F);
    EXPECT_NEAR(maxY.y - minY.y, 1.95F, 0.02F);
    // Leaf-local: its foot on the floor, its middle on z = 0.
    EXPECT_NEAR(minY.y, 0.0F, 0.02F);
    EXPECT_NEAR(minZ.z + maxZ.z, 0.0F, 0.02F);
}

// Task T, step T3: on a posed car - level, or climbing a ramp, its cab
// ahead or turned back - each pair of door leaves stands round a door the
// riders use (`DoorAt`, RouteWalks.hpp), closed, and slides apart open.
TEST(MetroModel, DoorLeavesStandAtTheRidersDoors) {
    constexpr float kUnit = mechapunk::CityView::kUnitsPerMeter;
    for (const glm::vec3 forward : {glm::vec3{0.0F, 0.0F, 1.0F},
                                    glm::normalize(glm::vec3{1.0F, 0.1F, 1.0F})}) {
        const mechapunk::CarPose car{.position = {10.0F, 2.0F, -4.0F}, .forward = forward};
        for (const bool turned : {false, true}) {
            for (const float slide : {0.0F, mechapunk::kDoorSlideMeters}) {
                std::vector<glm::vec3> leaves;
                for (const mechapunk::TrainDraw& draw : mechapunk::CarDraws(
                         car.position, car.forward, turned, slide, slide,
                         mechapunk::CarLamps::None, 16, 24, kUnit)) {
                    if (draw.piece == mechapunk::TrainPiece::Door) {
                        leaves.push_back(draw.transform.position);
                    }
                }
                ASSERT_EQ(leaves.size(), 8U);
                for (std::uint32_t door = 0; door < 4; ++door) {
                    const float along = glm::dot(
                        mechapunk::route_detail::DoorAt(car, door).first - car.position, forward) / kUnit;
                    // The two leaves nearest the door: their middle is the door's.
                    std::vector<float> near;
                    for (const glm::vec3& leaf : leaves) {
                        const float at = glm::dot(leaf - car.position, forward) / kUnit;
                        const float across = glm::dot(leaf - car.position,
                                                      mechapunk::RightOf(forward)) / kUnit;
                        const bool sameSide = (door < 2) == (across < 0.0F);
                        if (sameSide && std::abs(at - along) < 1.4F) {
                            near.push_back(at);
                        }
                    }
                    ASSERT_EQ(near.size(), 2U) << door;
                    EXPECT_NEAR((near[0] + near[1]) * 0.5F, along, 0.1F) << door;
                    EXPECT_NEAR(std::abs(near[0] - near[1]),
                                mechapunk::kDoorLeafMeters + (2.0F * slide), 0.01F) << door;
                }
            }
        }
    }
}

// Task T, step T4: a rider on a seat faces the aisle, its back to the wall
// its seat hangs on; a standing place gives no seated facing.
TEST(MetroModel, SeatedRidersFaceTheAisle) {
    const mechapunk::CarPose car{.position = {3.0F, 1.0F, 2.0F},
                                 .forward = glm::normalize(glm::vec3{1.0F, 0.0F, 2.0F})};
    for (std::uint32_t place = 0; place < mechapunk::route_detail::kDrawnSeats +
                                              mechapunk::route_detail::kDrawnStanding;
         ++place) {
        const auto facing = mechapunk::route_detail::SeatedFacing(place, car);
        if (place >= mechapunk::route_detail::kDrawnSeats) {
            EXPECT_FALSE(facing.has_value()) << place;
            continue;
        }
        ASSERT_TRUE(facing.has_value()) << place;
        const glm::vec3 seat = mechapunk::route_detail::PlaceAboardAt(place, car);
        const glm::vec3 toMiddle = car.position - seat;
        EXPECT_GT(glm::dot(*facing, toMiddle), 0.0F) << place;
        EXPECT_NEAR(glm::dot(*facing, car.forward), 0.0F, 1e-4F) << place;
    }
}

// The driver sits in the cab - the last 1.7 m of the car - on the seat the
// interior model has there, its top at a sitting figure's hip (0.45 m over
// the car's floor, 0.45 m over the rail).
TEST(MetroModel, TheDriverSitsInTheCab) {
    EXPECT_GT(mechapunk::kCabSeatMeters, 4.8F);
    EXPECT_LT(mechapunk::kCabSeatMeters, mechapunk::kCarEndMeters);
    float top = 0.0F;
    for (const ObjVertex& vertex : VerticesOf("metro_interior")) {
        if (std::abs(vertex.x) < 0.3F && std::abs(vertex.z - mechapunk::kCabSeatMeters) < 0.3F &&
            vertex.y < 1.0F) {
            top = std::max(top, vertex.y);
        }
    }
    EXPECT_NEAR(top - 0.45F, 0.45F, 0.05F);
}
