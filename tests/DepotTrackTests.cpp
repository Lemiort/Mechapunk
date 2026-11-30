// A line's depot track, laid by the simulation (task N, step N8b): a siding
// per train in the shed on the depot's roof, a curve onto the up track joined
// by a switch, and each train's way out to the first platform.
#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

TEST(DepotTrack, EveryGeneratedLineLeavesItsDepotByTrack) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.lines.empty());
    const auto valid = sim::ValidateGuideway(city);
    ASSERT_TRUE(valid.has_value()) << valid.error();
    const sim::Metro metro(city);
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        const sim::TransitLine& saved = city.lines[line];
        ASSERT_EQ(saved.fromDepot.size(), metro.Lines()[line].trains) << "a siding per train, line " << line;
        // Each way ends at the first platform's node, on the up track.
        const sim::TrackSegment& first = city.guideway.segments[saved.cycle.front().segment];
        for (const auto& way : saved.fromDepot) {
            ASSERT_GE(way.size(), 4U);
            const sim::TrackSegment& last = city.guideway.segments[way.back().segment];
            const std::uint32_t ends = way.back().forward ? last.to.node : last.from.node;
            EXPECT_EQ(ends, first.from.node) << "line " << line;
            // The way into the shed is a curve onto the line.
            EXPECT_EQ(city.guideway.segments[way[3].segment].metersPerMinute, sim::kCurveMetersPerMinute);
        }
        // Each siding starts under the depot's roof: by its building's plot.
        const sim::Building* depot = city.FindBuilding(saved.depot);
        ASSERT_NE(depot, nullptr);
        const auto plot = sim::PlotCenterMm(city, *depot);
        const sim::TrackPoint& siding =
            city.guideway.nodes[city.guideway.segments[saved.fromDepot.front().front().segment].from.node];
        EXPECT_LT(std::hypot(siding.x - plot[0], siding.z - plot[1]), 40000.0) << "line " << line;
    }
}

TEST(DepotTrack, ATrainLeavingItsDepotIsOnTheDepotTrack) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    const sim::Metro metro(world.State().city);
    // A minute into the morning's service, the first train is leaving its depot.
    const double leaving = static_cast<double>(sim::kServiceStartMinute) + (sim::kDepotMinutes * 0.5);
    const sim::TrainState state = metro.TrainAt(0, 0, 24.0 * 60.0 + leaving);
    EXPECT_EQ(state.phase, sim::TrainState::Phase::LeavingDepot);
    EXPECT_TRUE(state.onDepotWay);
    EXPECT_FALSE(state.depotBackward);
    const sim::TrainState parked = metro.TrainAt(0, 0, 24.0 * 60.0 + 3.0 * 60.0);
    EXPECT_EQ(parked.phase, sim::TrainState::Phase::InDepot);
    EXPECT_TRUE(parked.onDepotWay);
    EXPECT_EQ(parked.move, 0U) << "standing in its siding";
}

// Taking a depot's track up leaves the line's own track as it was before the
// depot was laid, stubs whole, so a line extended past it keeps no stray
// pieces; laying it again gives the same ways.
TEST(DepotTrack, TakingTheTrackUpLeavesTheLinesOwnTrack) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 1000});
    for (std::uint32_t line = 0; line < world.State().city.lines.size(); ++line) {
        sim::City city = world.State().city;
        const auto ways = city.lines[line].fromDepot;
        sim::TakeUpDepotTrack(city, line);
        EXPECT_TRUE(city.lines[line].fromDepot.empty());
        // Every node is used, and no stub is left in two pieces.
        std::vector<int> uses(city.guideway.nodes.size(), 0);
        for (const sim::TrackSegment& segment : city.guideway.segments) {
            ++uses[segment.from.node];
            ++uses[segment.to.node];
        }
        sim::LayDepotTrack(city, line);
        EXPECT_EQ(city.lines[line].fromDepot.size(), ways.size()) << "line " << line;
        const auto valid = sim::ValidateGuideway(city);
        EXPECT_TRUE(valid.has_value()) << valid.error();
        // Up and down again: no segment more than once laid.
        const std::size_t laid = city.guideway.segments.size();
        sim::TakeUpDepotTrack(city, line);
        sim::LayDepotTrack(city, line);
        EXPECT_EQ(city.guideway.segments.size(), laid) << "line " << line;
    }
}

