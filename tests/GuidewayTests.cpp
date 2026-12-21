#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"

namespace sim = mechapunk::sim;

namespace {

// A guideway of the given points joined by straight segments, for the graph
// questions NextMoves and FindPath answer. A join is the from node, its side
// (0 is A, 1 is B), the to node and its side.
void AddStraight(sim::Guideway& guideway,
                 const std::vector<std::array<std::int32_t, 2>>& points,
                 const std::vector<std::array<std::uint32_t, 4>>& joins) {
    for (const auto& point : points) {
        guideway.nodes.push_back({point[0], 0, point[1]});
    }
    for (const auto& join : joins) {
        const sim::TrackEnd from{
            join[0], join[1] == 0U ? sim::NodeSide::A : sim::NodeSide::B};
        const sim::TrackEnd to{
            join[2], join[3] == 0U ? sim::NodeSide::A : sim::NodeSide::B};
        guideway.segments.push_back(sim::Straight(guideway, from, to));
    }
}

// PoseAt reports the tangent of the 64th of the curve the pose falls in, so at
// a curve's end it is 0.7 degrees off the street's true tangent; that is what
// the view draws between its samples.
constexpr double kSampleTangentTolerance = 0.02;

}  // namespace

// A straight segment's saved length is the distance between its ends, and
// its handles lie on the line between them.
// REQ-068
TEST(Guideway, StraightSegmentLengthIsItsDistance) {
    sim::Guideway guideway;
    guideway.nodes = {{0, 0, 0}, {100000, 20000, 0}};
    const sim::TrackSegment segment =
        sim::Straight(guideway, {0U, sim::NodeSide::A}, {1U, sim::NodeSide::A});
    // sqrt(100 m^2 + 20 m^2) = 101980.39 mm, rounded to the millimetre.
    EXPECT_EQ(segment.lengthMm, 101980U);
    EXPECT_EQ(segment.control1, (sim::TrackPoint{33333, 6667, 0}));
    EXPECT_EQ(segment.control2, (sim::TrackPoint{66667, 13333, 0}));
    EXPECT_EQ(segment.metersPerMinute, 500U);
}

// A 15 m quarter arc is as long as the true quarter circle within 0.1%, and
// at both tangent points it runs along the street it comes from and the one
// it leaves on.
// REQ-068
TEST(Guideway, QuarterArcIsRoundAndLeavesAlongItsStreets) {
    sim::Guideway guideway;
    // East along x, turning south along z, on the street centre line's radius.
    guideway.nodes = {{0, 0, 0}, {15000, 0, 15000}};
    const sim::TrackSegment segment =
        sim::QuarterArc(guideway, {0U, sim::NodeSide::A},
                        {1U, sim::NodeSide::B}, 15000, {+1, 0}, {0, +1});
    const double trueArc = 15000.0 * 3.141592653589793 / 2.0;  // 23561.94 mm
    EXPECT_NEAR(static_cast<double>(segment.lengthMm), trueArc,
                trueArc * 0.001);
    EXPECT_EQ(segment.metersPerMinute, sim::kCurveMetersPerMinute);

    guideway.segments = {segment};
    const sim::TrackPose start = sim::PoseAt(guideway, {0U, true}, 0.0);
    EXPECT_NEAR(start.x, 0.0, 1e-6);
    EXPECT_NEAR(start.z, 0.0, 1e-6);
    EXPECT_NEAR(start.dx, 1.0, kSampleTangentTolerance);
    EXPECT_NEAR(start.dz, 0.0, kSampleTangentTolerance);
    const sim::TrackPose end = sim::PoseAt(
        guideway, {0U, true}, static_cast<double>(segment.lengthMm));
    EXPECT_NEAR(end.x, 15.0, 1e-3);  // TrackPose is in meters.
    EXPECT_NEAR(end.z, 15.0, 1e-3);
    EXPECT_NEAR(end.dx, 0.0, kSampleTangentTolerance);
    EXPECT_NEAR(end.dz, 1.0, kSampleTangentTolerance);
    // Reversed, the ends swap and the tangent flips.
    const sim::TrackPose back = sim::PoseAt(guideway, {0U, false}, 0.0);
    EXPECT_NEAR(back.x, 15.0, 1e-3);
    EXPECT_NEAR(back.dz, -1.0, kSampleTangentTolerance);
}

// Two segments on one side of a node are a switch: arriving through the other
// side, a train may leave by either of them and never back the way it came.
// REQ-068
TEST(Guideway, SwitchOffersBothBranchesNotTheWayBack) {
    sim::Guideway guideway;
    const std::vector<std::array<std::int32_t, 2>> points = {
        {0, 0}, {100000, 0}, {200000, 0}, {100000, 100000}};
    // seg0: node0/A -> node1/A; seg1: node1/B -> node2/A; seg2: node1/B ->
    // node3/A, the switch at node1.
    const std::vector<std::array<std::uint32_t, 4>> joins = {
        {0U, 0U, 1U, 0U}, {1U, 1U, 2U, 0U}, {1U, 1U, 3U, 0U}};
    AddStraight(guideway, points, joins);
    const std::vector<sim::TrackMove> moves =
        sim::NextMoves(guideway, {0U, true});
    EXPECT_EQ(moves, (std::vector<sim::TrackMove>{{1U, true}, {2U, true}}));
    // The way back leaves through the arrival side, so it is never offered.
    EXPECT_EQ(std::find(moves.begin(), moves.end(), sim::TrackMove{0U, false}),
              moves.end());
    // A train that reverses takes the same segment backwards.
    EXPECT_EQ(sim::Reversed(sim::TrackMove{0U, true}),
              (sim::TrackMove{0U, false}));
    // Empty where the track ends: node2 carries one segment, on side A.
    EXPECT_TRUE(sim::NextMoves(guideway, {1U, true}).empty());
}

// Round a square loop with a shortcut across it, FindPath takes the short
// way, never reverses, and gives up when no path exists.
TEST(Guideway, FindPathTakesTheShortWayRoundALoop) {
    sim::Guideway guideway;
    // The loop's corners, then a stub joined at one node only.
    const std::vector<std::array<std::int32_t, 2>> points = {
        {0, 0},      {100000, 0}, {100000, 100000},
        {0, 100000}, {300000, 0}, {400000, 0}};
    // seg0/seg1/seg2/seg3 run the loop, entering each node on one side and
    // leaving it on the other; seg4 is the shortcut at the switch (141 m),
    // seg5 the stub.
    const std::vector<std::array<std::uint32_t, 4>> joins = {
        {0U, 0U, 1U, 0U}, {1U, 1U, 2U, 0U}, {2U, 1U, 3U, 0U},
        {3U, 1U, 0U, 1U}, {1U, 1U, 3U, 1U}, {4U, 1U, 5U, 0U}};
    AddStraight(guideway, points, joins);
    // From the end of seg3: the short way to seg2 is seg0, seg1, seg2
    // (300 m of moves); through the shortcut it is 341 m and would enter seg2
    // at its far end.
    const std::optional<std::vector<sim::TrackMove>> path =
        sim::FindPath(guideway, {3U, true}, 2U);
    ASSERT_TRUE(path.has_value());
    EXPECT_EQ(*path, (std::vector<sim::TrackMove>{
                         {0U, true}, {1U, true}, {2U, true}}));
    // A move already on the target segment answers at once.
    const std::optional<std::vector<sim::TrackMove>> same =
        sim::FindPath(guideway, {1U, true}, 1U);
    ASSERT_TRUE(same.has_value());
    EXPECT_EQ(*same, (std::vector<sim::TrackMove>{{1U, true}}));
    // Nothing without reversing: the stub's segment lies in another part of
    // the graph, so no chain of moves reaches it.
    EXPECT_FALSE(sim::FindPath(guideway, {1U, true}, 5U).has_value());
}
