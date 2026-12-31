// REQ-331: the box round the selected room.
#include <gtest/gtest.h>

#include <algorithm>

#include "RoomBox.hpp"

using namespace mechapunk;

TEST(RoomBox, TwelveEdgesRunRoundTheRoom) {
    const glm::vec3 low{1.0F, 0.0F, -4.0F};
    const glm::vec3 high{6.0F, 2.8F, 3.0F};
    const auto edges = BoxEdges(low, high, 0.1F);
    for (int axis = 0; axis < 3; ++axis) {
        // Four edges run the whole way along each axis, one at each corner.
        const auto along = std::ranges::count_if(edges, [&](const BoxEdge& edge) {
            return std::abs(edge.maximum[axis] - edge.minimum[axis] - (high[axis] - low[axis] + 0.1F)) < 0.001F;
        });
        EXPECT_EQ(along, 4) << axis;
    }
    for (const BoxEdge& edge : edges) {
        int thin = 0;
        for (int axis = 0; axis < 3; ++axis) {
            const float size = edge.maximum[axis] - edge.minimum[axis];
            const float middle = (edge.maximum[axis] + edge.minimum[axis]) * 0.5F;
            if (std::abs(size - 0.1F) < 0.001F) {
                ++thin;
                EXPECT_TRUE(std::abs(middle - low[axis]) < 0.001F || std::abs(middle - high[axis]) < 0.001F);
            }
        }
        EXPECT_EQ(thin, 2);
    }
}

TEST(RoomBox, EdgesGrowWithTheDistance) {
    EXPECT_FLOAT_EQ(BoxEdgeThickness(1.0F), 0.04F);
    EXPECT_GT(BoxEdgeThickness(100.0F), BoxEdgeThickness(30.0F));
    EXPECT_FLOAT_EQ(BoxEdgeThickness(100000.0F), 0.6F);
}
