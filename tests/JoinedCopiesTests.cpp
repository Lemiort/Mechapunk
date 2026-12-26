// REQ-155
// A car's seats and closed doors joined into one model stand exactly where the
// single ones do (JoinedCopies.hpp, TrainLook.hpp).

#include <gtest/gtest.h>

#include <array>
#include <numeric>
#include <vector>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/vector_relational.hpp>

#include "JoinedCopies.hpp"
#include "RouteWalks.hpp"
#include "TrainLook.hpp"

namespace mechapunk {
namespace {

// Two triangles, with one of them as a simpler level.
ModelData Model() {
    ModelData model;
    for (const glm::vec3 at : {glm::vec3{0.1F, 0.0F, 0.2F}, glm::vec3{0.4F, 0.0F, 0.2F}, glm::vec3{0.1F, 0.5F, 0.3F},
                               glm::vec3{0.4F, 0.5F, 0.6F}}) {
        ModelVertex vertex;
        vertex.position = {at.x, at.y, at.z};
        vertex.normal = {1.0F, 0.0F, 0.0F};
        model.vertices.push_back(vertex);
    }
    model.indices = {0, 1, 2, 2, 1, 3, 0, 1, 3};
    model.parts.push_back({.material = {}, .firstIndex = 0, .indexCount = 6});
    model.lods.push_back({.error = 0.25F, .parts = {{.firstIndex = 6, .indexCount = 3}}});
    return model;
}

TEST(JoinedCopies, KeepsEveryLevelOfEveryCopy) {
    const std::array places{Socket{.offset = {1.0F, 2.0F, 3.0F}}, Socket{.offset = {-1.0F, 0.0F, 0.0F}, .facesBack = true}};
    const ModelData joined = JoinedCopies(Model(), places);
    ASSERT_EQ(joined.vertices.size(), 8U);
    EXPECT_EQ(joined.indices, (std::vector<std::uint32_t>{0, 1, 2, 2, 1, 3, 4, 5, 6, 6, 5, 7, 0, 1, 3, 4, 5, 7}));
    ASSERT_EQ(joined.parts.size(), 1U);
    EXPECT_EQ(joined.parts[0].indexCount, 12U);
    ASSERT_EQ(joined.lods.size(), 1U);
    EXPECT_FLOAT_EQ(joined.lods[0].error, 0.25F);
    ASSERT_EQ(joined.lods[0].parts.size(), 1U);
    EXPECT_EQ(joined.lods[0].parts[0].firstIndex, 12U);
    EXPECT_EQ(joined.lods[0].parts[0].indexCount, 6U);
    // The second faces back: turned half round, not mirrored.
    EXPECT_FLOAT_EQ(joined.vertices[4].position[0], -1.1F);
    EXPECT_FLOAT_EQ(joined.vertices[4].position[2], -0.2F);
    EXPECT_FLOAT_EQ(joined.vertices[4].normal[0], -1.0F);
}

glm::vec3 Placed(const Transform& transform, glm::vec3 point) {
    const glm::vec3 turn = glm::radians(transform.rotationDegrees);
    glm::mat4 matrix = glm::translate(glm::mat4{1.0F}, transform.position);
    matrix = glm::rotate(matrix, turn.y, {0.0F, 1.0F, 0.0F});
    matrix = glm::rotate(matrix, turn.x, {1.0F, 0.0F, 0.0F});
    return glm::vec3(matrix * glm::vec4(point * transform.scale, 1.0F));
}

TEST(JoinedCopies, StandWhereACarsSeatsAndClosedDoorsStand) {
    constexpr float kUnit = 0.05F;
    const glm::vec3 position{3.0F, 0.4F, -2.0F};
    const glm::vec3 forward = glm::normalize(glm::vec3{0.6F, 0.05F, -0.8F});
    const PropFrame frame{.origin = position, .forward = forward};
    const Transform car{.position = position,
                        .rotationDegrees = {frame.TiltDegrees(), frame.YawDegrees(), 0.0F},
                        .scale = glm::vec3(kUnit)};
    const ModelData model = Model();
    for (const TrainPiece piece : {TrainPiece::Seat, TrainPiece::Door}) {
        const ModelData joined = JoinedCopies(model, CarPlaces(piece, route_detail::kDrawnSeats, route_detail::kDrawnStanding));
        std::size_t copy = 0;
        for (const TrainDraw& draw : CarDraws(position, forward, true, 0.0F, 0.0F, CarLamps::Head,
                                              route_detail::kDrawnSeats, route_detail::kDrawnStanding, kUnit)) {
            if (draw.piece != piece) {
                continue;
            }
            for (std::size_t vertex = 0; vertex < model.vertices.size(); ++vertex) {
                const auto& one = model.vertices[vertex].position;
                const auto& all = joined.vertices.at((copy * model.vertices.size()) + vertex).position;
                EXPECT_LT(glm::distance(Placed(draw.transform, {one[0], one[1], one[2]}), Placed(car, {all[0], all[1], all[2]})),
                          0.01F * kUnit);
            }
            ++copy;
        }
        EXPECT_EQ(copy * model.vertices.size(), joined.vertices.size());
        EXPECT_GT(copy, 0U);
    }
}

TEST(JoinedCopies, EverythingOfACarIsInItsBounds) {
    // The models reach 7 m from where they are drawn at most (MetroModelTests).
    for (const glm::vec3 forward : {glm::vec3{0.0F, 0.0F, 1.0F}, glm::normalize(glm::vec3{0.7F, 0.1F, 0.7F})}) {
        const Bounds box = CarBounds({0.0F, 0.0F, 0.0F}, 1.0F);
        const PropFrame car{.forward = forward};
        for (const float along : {-7.0F, 7.0F}) {
            for (const float across : {-1.7F, 1.7F}) {
                for (const float up : {0.0F, 4.0F}) {
                    const glm::vec3 corner = car.At({across, up, along}, 1.0F);
                    EXPECT_TRUE(glm::all(glm::greaterThanEqual(corner, box.min)) && glm::all(glm::lessThanEqual(corner, box.max)));
                }
            }
        }
    }
}

}  // namespace
}  // namespace mechapunk
