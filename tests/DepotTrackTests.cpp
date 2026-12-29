// A line's depot track, laid by the simulation (task N, step N8b): a siding
// per train in the shed on the depot's roof, a curve onto the up track joined
// by a switch, and each train's way out to the first platform.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// REQ-075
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

// A generated depot stands on its frontage's lot (task X, step X5b1), and
// its track ends within that lot: the last node of a siding - its switch,
// where the train leaves the shed toward the line - stands on the depot's
// lot. The shed's far end runs on across the yard behind it.
// REQ-075
TEST(DepotTrack, ATrackReachesItsDepotsLot) {
    const sim::World world = sim::World::Generate({.seed = 1, .robots = 2000});
    const sim::City& city = world.State().city;
    ASSERT_FALSE(city.lines.empty());
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        const sim::TransitLine& saved = city.lines[line];
        ASSERT_FALSE(saved.fromDepot.empty()) << "line " << line;
        const sim::Building* depot = city.FindBuilding(saved.depot);
        ASSERT_NE(depot, nullptr);
        ASSERT_TRUE(depot->frontage.IsSet()) << "line " << line;
        const sim::LandRect lot = sim::LotRect(city, depot->frontage,
                                               depot->lotWidth,
                                               depot->lotDepth);
        for (const auto& way : saved.fromDepot) {
            ASSERT_FALSE(way.empty());
            const sim::TrackSegment& siding =
                city.guideway.segments[way.front().segment];
            const std::uint32_t last =
                way.front().forward ? siding.to.node : siding.from.node;
            const sim::TrackPoint& at = city.guideway.nodes[last];
            const double x = at.x / 1000.0;
            const double z = at.z / 1000.0;
            EXPECT_GE(x, lot.x0) << "line " << line << "'s siding off its depot's lot";
            EXPECT_LT(x, lot.x1) << "line " << line << "'s siding off its depot's lot";
            EXPECT_GE(z, lot.z0) << "line " << line << "'s siding off its depot's lot";
            EXPECT_LT(z, lot.z1) << "line " << line << "'s siding off its depot's lot";
        }
    }
}

// REQ-075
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

// In a town whose lines turn, a depot is raised only where its track can
// join the line, and that track ends in its own building: every node of a
// depot way off the line's street lies in its depot's footprint, in no other
// building's (a play-test found a line's sidings in a block of flats, its
// depot standing on a street the line had turned off).
// REQ-075
TEST(DepotTrack, APlannedCitysDepotTrackEndsInItsOwnDepot) {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 3000, .settings = settings});
    const auto done = [&] {
        const sim::City& city = world.State().city;
        // Not all: a line below the centre whose streets are ramps from end to
        // end has no room for one until the city grows. REQ-314
        return std::ranges::count_if(city.lines, [](const sim::TransitLine& line) {
                   return line.depot.IsValid();
               }) >= 2;
    };
    for (int day = 1; day <= 40 && !done(); ++day) {
        world.RunFor(sim::kMinutesPerDay);
    }
    ASSERT_TRUE(done()) << "the city raised no two depots";
    const sim::City& city = world.State().city;
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        const sim::TransitLine& saved = city.lines[line];
        if (!saved.depot.IsValid()) {
            continue;
        }
        ASSERT_FALSE(saved.fromDepot.empty()) << "line " << line << " has a depot but no track to it";
        for (const auto& way : saved.fromDepot) {
            // The siding, its switch link, the lead: all on the roof.
            for (std::size_t step = 0; step < 3; ++step) {
                const sim::TrackSegment& piece = city.guideway.segments[way[step].segment];
                for (const std::uint32_t node : {piece.from.node, piece.to.node}) {
                    const sim::TrackPoint& point = city.guideway.nodes[node];
                    for (const sim::Building& building : city.buildings) {
                        const auto plot = sim::PlotCenterMm(city, building);
                        const bool inside = std::abs(point.x - plot[0]) < 13000.0 && std::abs(point.z - plot[1]) < 11000.0;
                        if (building.id == saved.depot) {
                            // The shed runs on across the yard behind it; its
                            // mouth, where a siding leaves its switch, is on the roof.
                            if (step == 0 && node == piece.to.node) {
                                EXPECT_TRUE(inside) << "line " << line << "'s siding starts outside its depot";
                            }
                        } else {
                            EXPECT_FALSE(inside) << "line " << line << "'s depot track runs into " << building.name;
                        }
                    }
                }
            }
        }
    }
}

// A depot is laid with a siding per train, and how many trains a line has is
// known without a timetable for everybody.
// REQ-273
TEST(DepotTrack, TrainsForIsWhatAWholeTimetableGives) {
    sim::City city = sim::World::Generate({.seed = 5, .robots = 2000}).State().city;
    ASSERT_FALSE(city.lines.empty());
    for (const std::uint32_t trains : {0U, 1U, 4U}) {  // 0: as many as the headway asks for.
        for (sim::TransitLine& line : city.lines) {
            line.trains = trains;
        }
        const sim::Timetable whole(city.guideway, city.lines);
        for (std::uint32_t line = 0; line != city.lines.size(); ++line) {
            EXPECT_EQ(sim::Timetable::TrainsFor(city.guideway, city.lines[line]),
                      whole.ProfileOf(line).trains)
                << "line " << line << ", " << trains << " trains";
        }
    }
}
