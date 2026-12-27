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

#include "Props.hpp"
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

// The models in the car's own axes: y up from the track's deck (the rails'
// top 0.2 m over it), x across, z along the car with the cab toward +z
// (task T, "Design"); the body stands 0.7 m up on its bogies since.
constexpr std::array<std::string_view, 9> kCarModels{
    "metro_body",           "metro_mask",          "metro_glass",
    "metro_underframe",     "metro_interior",      "metro_poles",
    "metro_lights_accent",  "metro_headlights_accent", "metro_taillights_accent"};

// Within x +-1.45, y 0 to 4.0, z +-6.55, a millimetre's rounding allowed.
constexpr float kHalfWidth = 1.45F;
constexpr float kHeight = 4.0F;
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
    // The openings: 1.3 m wide, from the floor (1.15 m) to 3.10 m, their
    // middles at z = +-3.4 on both sides (sim::kDoorAlongMm). A vertex on an
    // opening's edge is the frame; one inside it, 1 cm from every edge, would
    // be shell standing in a doorway.
    constexpr float kMargin = 0.01F;
    const std::vector<ObjVertex> vertices = VerticesOf("metro_body");
    ASSERT_FALSE(vertices.empty());
    for (const ObjVertex& vertex : vertices) {
        for (const float middle : {3.4F, -3.4F}) {
            const bool inside = std::abs(vertex.x) > 1.2F &&
                                vertex.y > 1.15F + kMargin && vertex.y < 3.10F - kMargin &&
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

// Both ends of a train are cabs: the car behind is the same model turned half
// round, so the lamps of either end stand past the train and shine outward, the
// head lamps at the driving end and the tail lamps at the other.
// REQ-158
TEST(MetroModel, EachEndOfATrainIsACabWithItsOwnLamps) {
    using mechapunk::CarLamps;
    constexpr float kUnit = mechapunk::CityView::kUnitsPerMeter;
    const glm::vec3 forward{0.0F, 0.0F, 1.0F};
    for (const CarLamps front : {CarLamps::Head, CarLamps::Tail}) {
        for (const bool ahead : {true, false}) {
            const float outward = ahead ? 1.0F : -1.0F;
            const glm::vec3 middle{0.0F, 0.0F, outward * 6.8F * kUnit};
            const CarLamps lamps = mechapunk::LampsOfCar(front, ahead);
            EXPECT_EQ(lamps == CarLamps::Head, (front == CarLamps::Head) == ahead);
            float body = 1000.0F;
            float lit = -1000.0F;
            for (const mechapunk::TrainDraw& draw :
                 mechapunk::CarDraws(middle, forward, !ahead, 0.0F, 0.0F, lamps, 0, 0, kUnit)) {
                const float yaw = std::abs(std::remainder(draw.transform.rotationDegrees.y, 360.0F));
                if (draw.piece == mechapunk::TrainPiece::Body) {
                    body = yaw;
                }
                EXPECT_NE(draw.piece, lamps == CarLamps::Head ? mechapunk::TrainPiece::TailLights
                                                              : mechapunk::TrainPiece::Headlights);
                if (draw.piece == mechapunk::TrainPiece::Headlights || draw.piece == mechapunk::TrainPiece::TailLights) {
                    lit = yaw;
                }
            }
            EXPECT_NEAR(body, ahead ? 0.0F : 180.0F, 0.01F);
            EXPECT_FLOAT_EQ(lit, body);
            const mechapunk::CarLights lights = mechapunk::CarLightsOf(middle, forward, !ahead, kUnit);
            EXPECT_GT((lights.headlamp.z - middle.z) * outward, 6.0F * kUnit);
            EXPECT_GT((lights.beamTarget.z - lights.headlamp.z) * outward, 5.0F * kUnit);
        }
    }
    EXPECT_EQ(mechapunk::LampsOfCar(CarLamps::None, false), CarLamps::None);
}

// After task T: the leaves are plug doors. Closed they stand in the body's
// opening; half open they have pushed out clear of the car's skin (1.443 m
// at its widest, the mask's band) without sliding yet past kPlugShare; and
// the gangway half keeps within the gap to the next car (6.8 m).
TEST(MetroModel, DoorsPushOutBeforeTheySlide) {
    constexpr float kUnit = mechapunk::CityView::kUnitsPerMeter;
    const glm::vec3 forward{0.0F, 0.0F, 1.0F};
    const auto acrossOfLeaves = [&](float slide) {
        std::vector<float> across;
        for (const mechapunk::TrainDraw& draw : mechapunk::CarDraws(
                 {0.0F, 0.0F, 0.0F}, forward, false, slide, slide, mechapunk::CarLamps::None, 0, 0, kUnit)) {
            if (draw.piece == mechapunk::TrainPiece::Door) {
                across.push_back(std::abs(draw.transform.position.x) / kUnit);
            }
        }
        return across;
    };
    for (const float across : acrossOfLeaves(0.0F)) {
        EXPECT_NEAR(across, mechapunk::kDoorPlaneMeters, 1e-4F);
    }
    for (const float across : acrossOfLeaves(mechapunk::kDoorSlideMeters * mechapunk::kPlugShare)) {
        EXPECT_GT(across - 0.02F, 1.443F);  // The leaf's inner face, 2 cm in.
    }
    for (const ObjVertex& vertex : VerticesOf("metro_gangway")) {
        EXPECT_LE(std::abs(vertex.z), 6.8F + kRounding);
        EXPECT_GE(std::abs(vertex.z), 6.4F);
        EXPECT_LE(std::abs(vertex.x), kHalfWidth + kRounding);
    }
}

// Task T, step T3: on a posed car - level, or climbing a ramp, its cab
// ahead or turned back - each pair of door leaves stands round a door the
// riders use (`DoorAt`, RouteWalks.hpp), closed, and slides apart open.
// REQ-156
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
// REQ-159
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
// the car's floor, 1.15 m over the deck).
// REQ-159
TEST(MetroModel, TheDriverSitsInTheCab) {
    EXPECT_GT(mechapunk::kCabSeatMeters, 4.8F);
    EXPECT_LT(mechapunk::kCabSeatMeters, mechapunk::kCarEndMeters);
    float top = 0.0F;
    for (const ObjVertex& vertex : VerticesOf("metro_interior")) {
        if (std::abs(vertex.x) < 0.3F && std::abs(vertex.z - mechapunk::kCabSeatMeters) < 0.3F &&
            vertex.y < 1.7F) {
            top = std::max(top, vertex.y);
        }
    }
    EXPECT_NEAR(top - 1.15F, 0.45F, 0.05F);
}

// The running gear (after task T): a wheelset's wheels are 0.84 m across, their
// treads on the rails (0.7 m either side of the track's middle); posed at its
// axle, the wheel's foot stands on the rails' top.
TEST(MetroModel, WheelsStandOnTheRails) {
    const std::vector<ObjVertex> vertices = VerticesOf("metro_wheelset");
    ASSERT_FALSE(vertices.empty()) << "run python scripts/export_forma.py";
    float tread = 0.0F;
    for (const ObjVertex& vertex : vertices) {
        // The wheel's outer face (0.785 m out); the flange is on the inner.
        if (std::abs(vertex.x) > 0.75F && std::abs(vertex.x) < 0.8F) {
            tread = std::max(tread, std::hypot(vertex.y, vertex.z));
        }
    }
    EXPECT_NEAR(tread, mechapunk::kWheelRadiusMeters, 0.01F);
    EXPECT_NEAR(mechapunk::kAxleMeters - mechapunk::kWheelRadiusMeters, mechapunk::kRailTopMeters, 1e-4F);
    // The car's bogies keep to it, and leave the wheelsets room: no part of
    // the underframe within a wheel's tread, round each axle.
    for (const ObjVertex& vertex : VerticesOf("metro_underframe")) {
        for (const float axle : mechapunk::kAxleAlongMeters) {
            const bool inWheel = std::abs(std::abs(vertex.x) - 0.72F) < 0.06F &&
                                 std::hypot(vertex.y - mechapunk::kAxleMeters, vertex.z - axle) <
                                     mechapunk::kWheelRadiusMeters - 0.01F;
            EXPECT_FALSE(inWheel) << vertex.x << " " << vertex.y << " " << vertex.z;
        }
    }
}

// On a posed car the four wheelsets stand at the axles, and rolling turns
// them: a quarter of a wheel's round for a quarter of its rim.
TEST(MetroModel, WheelsTurnAsTheCarRolls) {
    constexpr float kUnit = mechapunk::CityView::kUnitsPerMeter;
    const glm::vec3 forward{0.0F, 0.0F, 1.0F};
    const auto wheels = [&](float rolled) {
        std::vector<Transform> found;
        for (const mechapunk::TrainDraw& draw : mechapunk::CarDraws(
                 {0.0F, 0.0F, 0.0F}, forward, false, 0.0F, 0.0F, mechapunk::CarLamps::None, 16, 24,
                 kUnit, rolled)) {
            if (draw.piece == mechapunk::TrainPiece::Wheels) {
                found.push_back(draw.transform);
            }
        }
        return found;
    };
    const std::vector<Transform> still = wheels(0.0F);
    ASSERT_EQ(still.size(), 4U);
    for (std::size_t index = 0; index < still.size(); ++index) {
        EXPECT_NEAR(still[index].position.y / kUnit, mechapunk::kAxleMeters, 1e-3F);
        EXPECT_NEAR(still[index].position.z / kUnit, mechapunk::kAxleAlongMeters.at(index), 1e-3F);
    }
    const float quarter = mechapunk::kWheelRadiusMeters * 3.14159265F * 0.5F;
    const std::vector<Transform> rolled = wheels(quarter);
    ASSERT_EQ(rolled.size(), 4U);
    EXPECT_NEAR(rolled[0].rotationDegrees.x - still[0].rotationDegrees.x, 90.0F, 0.1F);
}

// The head lamp's beam leaves the cab's nose and falls on the rails ahead of
// it, the way the cab faces; the saloon's lamp hangs inside the car.
TEST(MetroModel, TheHeadlampsLightTheRailsAhead) {
    constexpr float kUnit = mechapunk::CityView::kUnitsPerMeter;
    const glm::vec3 forward = glm::normalize(glm::vec3{1.0F, 0.0F, 1.0F});
    const glm::vec3 middle{2.0F, 1.0F, 3.0F};
    for (const bool turned : {false, true}) {
        const mechapunk::CarLights lights = mechapunk::CarLightsOf(middle, forward, turned, kUnit);
        const float faces = turned ? -1.0F : 1.0F;
        const float nose = glm::dot(lights.headlamp - middle, forward) / kUnit * faces;
        const float beam = glm::dot(lights.beamTarget - middle, forward) / kUnit * faces;
        EXPECT_GT(nose, mechapunk::kCarEndMeters);
        EXPECT_GT(beam, nose + 10.0F);
        EXPECT_NEAR((lights.beamTarget.y - middle.y) / kUnit, mechapunk::kRailTopMeters, 1e-3F);
        EXPECT_LT(lights.beamTarget.y, lights.headlamp.y);
        EXPECT_NEAR(glm::distance(lights.saloon, middle) / kUnit, mechapunk::kSaloonLampMeters, 1e-3F);
        EXPECT_LT(mechapunk::kSaloonLampMeters, kHeight);
    }
}
