// The land between the streets (task X, step X3): a lot's rect standing
// 11 m from its street on the frontage's side, the four facings of a block's
// four sides, the land map refusing a rect in a street and in an intersection
// square, two lots found one after the other near one node not overlapping, a
// corner region claimed by one street refusing the crossing street's lot, and
// FindFrontage returning nothing for a lot wider than any edge and the same
// answer twice.

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <set>

#include "mechapunk/sim/Land.hpp"

namespace sim = mechapunk::sim;

namespace {

// The node id of grid position (row, col): id = row * 3 + col, so node 0 is
// the north-west corner and node 8 the south-east.
sim::NodeId nodeAt(std::uint32_t row, std::uint32_t col) {
    return sim::NodeId{row * 3 + col};
}

// A hand-made 3x3 street grid, 150 m apart: nodes at (col * 150, row * 150)
// and an edge between every pair of neighbours, each 150 m long. The land
// tests build their lots on this fixed lattice (task X, step X3).
sim::City MakeGrid() {
    sim::City city;
    for (std::uint32_t row = 0; row < 3; ++row) {
        for (std::uint32_t col = 0; col < 3; ++col) {
            city.nodes.push_back(
                {.id = nodeAt(row, col),
                 .x = static_cast<std::int32_t>(col * 150),
                 .z = static_cast<std::int32_t>(row * 150)});
        }
    }
    for (std::uint32_t row = 0; row < 3; ++row) {
        for (std::uint32_t col = 0; col < 2; ++col) {
            city.edges.push_back({.from = nodeAt(row, col),
                                  .to = nodeAt(row, col + 1),
                                  .lengthMeters = 150});
        }
    }
    for (std::uint32_t col = 0; col < 3; ++col) {
        for (std::uint32_t row = 0; row < 2; ++row) {
            city.edges.push_back({.from = nodeAt(row, col),
                                  .to = nodeAt(row + 1, col),
                                  .lengthMeters = 150});
        }
    }
    return city;
}

// LandRect has no operator==, so gtest compares it field by field.
void ExpectRect(const sim::LandRect& got, const sim::LandRect& want) {
    EXPECT_TRUE(got.x0 == want.x0 && got.z0 == want.z0 && got.x1 == want.x1 &&
                got.z1 == want.z1)
        << "got (" << got.x0 << ", " << got.z0 << ", " << got.x1 << ", "
        << got.z1 << "), want (" << want.x0 << ", " << want.z0 << ", "
        << want.x1 << ", " << want.z1 << ")";
}

}  // namespace

TEST(Land, LotRectStandsElevenMetresFromItsStreetOnTheRight) {
    const sim::City city = MakeGrid();

    // Edge 0 -> 1 runs east along z = 0. Right of east is +z, so side +1
    // puts the lot south of the street, starting 11 m from the centre line
    // (kStreetHalfMeters) and running back over [11, 11 + depth).
    const sim::Frontage right{.from = nodeAt(0, 0), .to = nodeAt(0, 1),
                              .side = 1, .offset = 0};
    ExpectRect(sim::LotRect(city, right, 20, 30),
               sim::LandRect{.x0 = 0, .z0 = 11, .x1 = 20, .z1 = 41});

    // side -1 is the left of east, -z: the lot stands 11 m north of it.
    const sim::Frontage left{.from = nodeAt(0, 0), .to = nodeAt(0, 1),
                             .side = -1, .offset = 0};
    ExpectRect(sim::LotRect(city, left, 20, 30),
               sim::LandRect{.x0 = 0, .z0 = -41, .x1 = 20, .z1 = -11});

    // Edge 0 -> 3 runs south along x = 0. Right of south is -x (west), so
    // side +1 puts the lot 11 m west of the centre line.
    const sim::Frontage southRight{.from = nodeAt(0, 0), .to = nodeAt(1, 0),
                                   .side = 1, .offset = 0};
    ExpectRect(sim::LotRect(city, southRight, 20, 30),
               sim::LandRect{.x0 = -41, .z0 = 0, .x1 = -11, .z1 = 20});
}

TEST(Land, FacingOfGivesAllFourValuesOnTheFourSidesOfABlock) {
    const sim::City city = MakeGrid();
    // The block bounded by nodes 0, 1, 4 and 3. A building stands outside
    // each of its four streets and faces the street, so the four sides face
    // the four ways (decision 6).
    const sim::Frontage north{.from = nodeAt(0, 0), .to = nodeAt(0, 1),
                              .side = -1, .offset = 0};
    const sim::Frontage east{.from = nodeAt(0, 1), .to = nodeAt(1, 1),
                             .side = -1, .offset = 0};
    const sim::Frontage south{.from = nodeAt(1, 0), .to = nodeAt(1, 1),
                              .side = 1, .offset = 0};
    const sim::Frontage west{.from = nodeAt(0, 0), .to = nodeAt(1, 0),
                             .side = 1, .offset = 0};
    EXPECT_EQ(sim::FacingOf(city, north), 0);  // front toward +z
    EXPECT_EQ(sim::FacingOf(city, east), 3);   // front toward -x
    EXPECT_EQ(sim::FacingOf(city, south), 2);  // front toward -z
    EXPECT_EQ(sim::FacingOf(city, west), 1);   // front toward +x

    const std::set<std::uint8_t> allFour{sim::FacingOf(city, north),
                                         sim::FacingOf(city, east),
                                         sim::FacingOf(city, south),
                                         sim::FacingOf(city, west)};
    EXPECT_EQ(allFour.size(), 4U);
}

TEST(Land, LandMapRefusesARectInAStreetAndInAnIntersectionSquare) {
    const sim::City city = MakeGrid();
    const sim::LandMap land(city);

    // A rect inside the street along edge 0 -> 1 (z = 0, 11 m either side).
    EXPECT_FALSE(land.Fits(
        sim::LandRect{.x0 = 40, .z0 = -5, .x1 = 60, .z1 = 5}));

    // A rect inside the intersection square at node 1 (150, 0), where the
    // streets crossing it are covered too.
    EXPECT_FALSE(land.Fits(
        sim::LandRect{.x0 = 145, .z0 = -5, .x1 = 155, .z1 = 5}));

    // Free land inside the block stands: the map is not refusing everything.
    EXPECT_TRUE(land.Fits(
        sim::LandRect{.x0 = 50, .z0 = 50, .x1 = 70, .z1 = 70}));
}

TEST(Land, TwoLotsFoundOneAfterTheOtherNearOneNodeDoNotOverlap) {
    const sim::City city = MakeGrid();
    sim::LandMap land(city);
    const sim::NodeId nearNode = nodeAt(1, 1);  // node 4, the middle.

    const auto first = sim::FindFrontage(city, land, nearNode, 20, 30, 1);
    ASSERT_TRUE(first.has_value());
    const sim::LandRect firstRect = sim::LotRect(city, *first, 20, 30);
    land.Take(firstRect);

    const auto second = sim::FindFrontage(city, land, nearNode, 20, 30, 1);
    ASSERT_TRUE(second.has_value());
    EXPECT_NE(*second, *first);
    const sim::LandRect secondRect = sim::LotRect(city, *second, 20, 30);
    EXPECT_FALSE(sim::Overlaps(firstRect, secondRect));
}

TEST(Land, ACornerRegionClaimedByOneStreetRefusesTheCrossingStreet) {
    const sim::City city = MakeGrid();

    // The corner region south-east of node 4 (150, 150), just past the
    // crossing streets. The horizontal street's lot (edge 4 -> 5, side +1,
    // offset 11) claims it: x [161, 181), z [161, 191).
    const sim::Frontage horizontal{.from = nodeAt(1, 1), .to = nodeAt(1, 2),
                                   .side = 1, .offset = 11};
    const sim::LandRect claimed = sim::LotRect(city, horizontal, 20, 30);
    ExpectRect(claimed,
               sim::LandRect{.x0 = 161, .z0 = 161, .x1 = 181, .z1 = 191});

    // The crossing street's lot (edge 4 -> 7, side -1, offset 11) would stand
    // in the same corner: x [161, 191), z [161, 181).
    const sim::Frontage crossing{.from = nodeAt(1, 1), .to = nodeAt(2, 1),
                                 .side = -1, .offset = 11};
    const sim::LandRect crossingRect = sim::LotRect(city, crossing, 20, 30);
    ExpectRect(crossingRect,
               sim::LandRect{.x0 = 161, .z0 = 161, .x1 = 191, .z1 = 181});

    // On free land the crossing lot fits...
    const sim::LandMap free(city);
    EXPECT_TRUE(free.Fits(crossingRect));

    // ...but once the horizontal street's lot has claimed the corner, the
    // crossing street's lot is refused there.
    sim::LandMap land(city);
    land.Take(claimed);
    EXPECT_FALSE(land.Fits(crossingRect));
}

TEST(Land, FindFrontageReturnsNothingForAWideLotAndTheSameAnswerTwice) {
    const sim::City city = MakeGrid();
    const sim::LandMap land(city);
    const sim::NodeId nearNode = nodeAt(1, 1);  // node 4.

    // No edge of the 150 m grid is 200 m long, so a 200 m wide lot fits
    // nowhere, however far the search reaches.
    EXPECT_FALSE(
        sim::FindFrontage(city, land, nearNode, 200, 30, 2).has_value());

    // The search is deterministic: the same land gives the same frontage.
    const auto first = sim::FindFrontage(city, land, nearNode, 20, 30, 1);
    const auto second = sim::FindFrontage(city, land, nearNode, 20, 30, 1);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(second, first);
}