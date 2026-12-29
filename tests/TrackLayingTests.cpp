#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace sim = mechapunk::sim;

namespace {

// A street grid of 4 by 4 intersections 40 m apart, stations at the given
// corners. Enough for lines of two stations each, which is all a grid needs.
sim::City MakeGridCity(const std::vector<std::array<std::int32_t, 2>>& places) {
    sim::City city;
    for (std::int32_t z = 0; z < 4; ++z) {
        for (std::int32_t x = 0; x < 4; ++x) {
            city.nodes.push_back(
                {sim::NodeId{static_cast<std::uint32_t>(city.nodes.size())}, x * 40,
                 z * 40});
        }
    }
    const auto at = [&](std::int32_t x, std::int32_t z) -> const sim::CityNode& {
        return city.nodes[static_cast<std::size_t>(z / 40) * 4U +
                          static_cast<std::size_t>(x / 40)];
    };
    for (std::int32_t z = 0; z < 4; ++z) {
        for (std::int32_t x = 0; x + 1 < 4; ++x) {
            city.edges.push_back({at(x, z).id, at(x + 1, z).id, 40});
        }
    }
    for (std::int32_t x = 0; x < 4; ++x) {
        for (std::int32_t z = 0; z + 1 < 4; ++z) {
            city.edges.push_back({at(x, z).id, at(x, z + 1).id, 40});
        }
    }
    for (const auto& place : places) {
        city.stations.push_back({at(place[0], place[1]).id, "S"});
    }
    return city;
}

// The line's direction of travel as a unit step in x and z: a laid grid line
// runs along its street from its first station to its last, east or south.
std::array<std::int32_t, 2> AlongOf(const sim::City& city,
                                    const sim::TransitLine& line) {
    const sim::CityNode& first =
        city.nodes.at(city.stations.at(line.stations.front()).node.value);
    const sim::CityNode& last =
        city.nodes.at(city.stations.at(line.stations.back()).node.value);
    const std::int32_t dx = last.x - first.x;
    const std::int32_t dz = last.z - first.z;
    const std::int32_t span = std::max(std::abs(dx), std::abs(dz));
    return {dx / span, dz / span};
}

// What a laid grid line must be. Its cycle runs into move after move; where
// it turns, it stands at a node that has no platform and leaves by the side it
// came in. Each station of the line has a platform on each of its tracks,
// centred on the station and outside that track, and both tails reach 40 m
// past an end station.
void ExpectLaidLine(const sim::City& city, const sim::LaidNetwork& laid,
                    std::size_t index, const std::string& label) {
    const sim::TransitLine& line = laid.lines.at(index);
    const sim::Guideway& guideway = laid.guideway;
    ASSERT_FALSE(line.cycle.empty());

    const auto endsAt = [&](const sim::TrackMove& move) -> sim::TrackEnd {
        const sim::TrackSegment& segment = guideway.segments[move.segment];
        return move.forward ? segment.to : segment.from;
    };
    const auto startsAt = [&](const sim::TrackMove& move) -> sim::TrackEnd {
        const sim::TrackSegment& segment = guideway.segments[move.segment];
        return move.forward ? segment.from : segment.to;
    };
    const auto lengthOf = [&](const sim::TrackMove& move) {
        return static_cast<double>(guideway.segments[move.segment].lengthMm);
    };

    // The cycle ends where it began.
    EXPECT_EQ(endsAt(line.cycle.back()).node, startsAt(line.cycle.front()).node)
        << label;
    // Every move continues into the next, or the line reverses there: the
    // next move leaves this move's node through the side it arrived by, and a
    // stop with no platform stands at the end of this move.
    for (std::size_t move = 0; move < line.cycle.size(); ++move) {
        const std::uint32_t next =
            static_cast<std::uint32_t>((move + 1) % line.cycle.size());
        const std::vector<sim::TrackMove> onward =
            sim::NextMoves(guideway, line.cycle[move]);
        const bool continues =
            std::ranges::find(onward, line.cycle[next]) != onward.end();
        const bool meetsAtNode = endsAt(line.cycle[move]) == startsAt(line.cycle[next]);
        const bool reversalStood = std::ranges::any_of(
            line.stops, [&](const sim::LineStop& stop) {
                return stop.move == move && stop.platform == sim::kNoPlatform &&
                       stop.atMm == guideway.segments[line.cycle[move].segment].lengthMm;
            });
        EXPECT_TRUE(continues || (meetsAtNode && reversalStood))
            << label << " cycle move " << move;
    }

    // Stops: a platform per station per track, and two reversal stops.
    const std::array<std::int32_t, 2> along = AlongOf(city, line);
    const std::array<std::int32_t, 2> right = {-along[1], along[0]};
    std::map<std::uint32_t, std::size_t> platformStations;
    std::vector<sim::LineStop> reversals;
    for (const sim::LineStop& stop : line.stops) {
        if (stop.platform == sim::kNoPlatform) {
            reversals.push_back(stop);
            continue;
        }
        const sim::Platform& platform = guideway.platforms[stop.platform];
        ++platformStations[platform.station];
        // (The stop's `atMm` is measured along the cycle's move the train
        // arrives on; the first stop of a line arrives at the start of its
        // first move, so it need not equal the platform's centre on its own
        // segment, and the pose check below settles where the two stand.)
        const sim::TrackPose pose = sim::PoseAt(
            guideway, line.cycle[stop.move], static_cast<double>(stop.atMm));
        const sim::CityNode& node =
            city.nodes.at(city.stations.at(platform.station).node.value);
        const double dxMm = pose.x * 1000.0 - static_cast<double>(node.x) * 1000.0;
        const double dzMm = pose.z * 1000.0 - static_cast<double>(node.z) * 1000.0;
        const double alongMm = dxMm * along[0] + dzMm * along[1];
        const double acrossMm = dxMm * right[0] + dzMm * right[1];
        // Centred on the station, on one of the line's two tracks, on its deck.
        EXPECT_NEAR(alongMm, 0.0, 1.0) << label;
        EXPECT_NEAR(std::abs(acrossMm), static_cast<double>(sim::kTrackOffsetMm),
                    1.0) << label;
        EXPECT_NEAR(pose.y * 1000.0,
                    static_cast<double>(sim::DeckAt(city, node, along[0] != 0)), 1.0)
            << label;
        // Its side points away from the street: the right of the train's
        // direction of travel here is cross(tangent, up).
        const double away = (-pose.dz) * dxMm + pose.dx * dzMm;
        EXPECT_GT(away * static_cast<double>(platform.side), 0.0) << label;
    }
    for (const std::uint32_t station : line.stations) {
        EXPECT_EQ(platformStations[station], 2U) << label << " station";
    }
    EXPECT_EQ(reversals.size(), 2U) << label;

    // The tails: the turn from the last station's platform on the up track to
    // its platform on the down track is its 40 m tail, the crossover and the
    // 20 m back: 80 m, plus the crossover's diagonal across the 3.6 m between
    // the tracks.
    const std::uint32_t lastStation = line.stations.back();
    std::vector<std::uint32_t> lastStationMoves;
    for (const sim::LineStop& stop : line.stops) {
        if (stop.platform == sim::kNoPlatform) {
            continue;
        }
        if (guideway.platforms[stop.platform].station == lastStation) {
            lastStationMoves.push_back(stop.move);
        }
    }
    ASSERT_EQ(lastStationMoves.size(), 2U) << label;
    double turnMm = 0.0;
    for (std::uint32_t move = lastStationMoves[0] + 1U;
         move <= lastStationMoves[1]; ++move) {
        turnMm += lengthOf(line.cycle[move]);
    }
    EXPECT_NEAR(turnMm / 1000.0, 80.0, 0.5) << label;

    // And the two reversal stops stand 40 m past an end station, on the track
    // they arrived by.
    const sim::CityNode& firstNode =
        city.nodes.at(city.stations.at(line.stations.front()).node.value);
    const sim::CityNode& lastNode =
        city.nodes.at(city.stations.at(line.stations.back()).node.value);
    const double lineMm = (std::abs(static_cast<double>(lastNode.x - firstNode.x) * along[0]) +
                           std::abs(static_cast<double>(lastNode.z - firstNode.z) * along[1])) *
                          1000.0;
    for (std::size_t which = 0; which < reversals.size(); ++which) {
        const sim::TrackPose pose = sim::PoseAt(
            guideway, line.cycle[reversals[which].move],
            static_cast<double>(reversals[which].atMm));
        const double dxMm = pose.x * 1000.0 - static_cast<double>(firstNode.x) * 1000.0;
        const double dzMm = pose.z * 1000.0 - static_cast<double>(firstNode.z) * 1000.0;
        EXPECT_NEAR(dxMm * along[0] + dzMm * along[1],
                    which == 0U ? lineMm + 40000.0 : -40000.0, 1.0)
            << label << " reversal " << which;
        EXPECT_NEAR(dxMm * right[0] + dzMm * right[1],
                    which == 0U ? static_cast<double>(sim::kTrackOffsetMm)
                                : -static_cast<double>(sim::kTrackOffsetMm),
                    1.0)
            << label << " reversal " << which;
    }
}

}  // namespace

// Laying a generated city's grid lines gives the same lines, in the same order
// and on the same levels, as deriving them with Metro.
// REQ-069
TEST(TrackLaying, GridLinesMatchTheDerivedMetroLines) {
    sim::CityParams params;
    params.residents = 2000;
    sim::Pcg32 random = sim::Pcg32::FromSeed(3);
    sim::EntityIdAllocator ids;
    const sim::City city = sim::GenerateCity(params, random, ids);
    const sim::LaidNetwork laid = sim::LayGridTracks(city);
    const std::vector<sim::GridLine> grid = sim::DeriveGridLines(city);

    ASSERT_FALSE(grid.empty());
    ASSERT_EQ(laid.lines.size(), grid.size());
    for (std::size_t index = 0; index < laid.lines.size(); ++index) {
        EXPECT_EQ(laid.lines[index].stations, grid[index].stations) << index;
        EXPECT_EQ(static_cast<unsigned>(laid.lines[index].level),
                  static_cast<unsigned>(grid[index].level))
            << index;
        ExpectLaidLine(city, laid, index, "line " + std::to_string(index));
    }
}

// A hand-built grid: two row lines and three column lines, each with its own
// nodes - no two guideway nodes stand at one point - each with its platforms
// outside its tracks and its turn 40 m past an end station.
// REQ-069
TEST(TrackLaying, HandBuiltGridLaysEveryLineItsOwnTrack) {
    const sim::City city =
        MakeGridCity({{0, 0}, {40, 0}, {0, 40}, {40, 40}, {80, 0}, {80, 40}});
    const sim::LaidNetwork laid = sim::LayGridTracks(city);
    const std::vector<sim::GridLine> grid = sim::DeriveGridLines(city);

    ASSERT_EQ(laid.lines.size(), 5U);
    EXPECT_EQ(laid.lines.size(), grid.size());
    for (std::size_t index = 0; index < laid.lines.size(); ++index) {
        EXPECT_EQ(laid.lines[index].stations, grid[index].stations) << index;
        ExpectLaidLine(city, laid, index, "line " + std::to_string(index));
    }
    // Each tail runs 30 m further than its crossover and ends there: the
    // row through x = 0, 40 and 80 ends 70 m past each end station, on its
    // own track's side.
    const auto hasNode = [&](std::int32_t x, std::int32_t y,
                             std::int32_t z) {
        return std::ranges::find(laid.guideway.nodes,
                                 sim::TrackPoint{x, y, z}) !=
               laid.guideway.nodes.end();
    };
    EXPECT_TRUE(hasNode(150000, 8000, 1800));   // up stub, east of x = 80
    EXPECT_TRUE(hasNode(150000, 8000, -1800));  // down stub, same end
    EXPECT_TRUE(hasNode(-70000, 8000, -1800));  // down stub, west of x = 0
    EXPECT_TRUE(hasNode(-70000, 8000, 1800));   // up stub, same end

    // Its two tracks never share a node, and neither do two lines.
    std::vector<sim::TrackPoint> points = laid.guideway.nodes;
    std::ranges::sort(points, [](const sim::TrackPoint& first,
                                const sim::TrackPoint& second) {
        return std::tie(first.x, first.y, first.z) <
               std::tie(second.x, second.y, second.z);
    });
    points.erase(std::ranges::unique(points).begin(), points.end());
    EXPECT_EQ(points.size(), laid.guideway.nodes.size());
}

// Stations no two of which share a row or a column make no line, so no track
// is laid at all.
// REQ-069
TEST(TrackLaying, StationsThatMakeNoLineLayNoTrack) {
    const sim::City city = MakeGridCity({{0, 0}, {40, 40}});
    const sim::LaidNetwork laid = sim::LayGridTracks(city);

    EXPECT_TRUE(laid.lines.empty());
    EXPECT_TRUE(laid.guideway.nodes.empty());
    EXPECT_TRUE(laid.guideway.segments.empty());
    EXPECT_TRUE(laid.guideway.platforms.empty());
    EXPECT_TRUE(sim::LayGridTracks(sim::City{}).lines.empty());
}

// A car is posed along its train's cycle (task N, step N6a): within a move it
// is where PoseAt puts it, past a move's end it goes on into the next move, and
// where the cycle reverses it goes on straight past the node instead, into the
// tail beyond the crossover, as a turning train's front car does.
TEST(TrackLaying, CarsArePosedAlongTheCycle) {
    const sim::City city = MakeGridCity({{0, 0}, {40, 0}});
    const sim::LaidNetwork laid = sim::LayGridTracks(city);
    ASSERT_EQ(laid.lines.size(), 1U);
    const auto& cycle = laid.lines[0].cycle;
    const auto& guideway = laid.guideway;
    const auto length = [&](std::uint32_t move) {
        return static_cast<double>(guideway.segments[cycle[move].segment].lengthMm);
    };
    const auto near = [](const sim::TrackPose& a, const sim::TrackPose& b) {
        return std::abs(a.x - b.x) < 1e-6 && std::abs(a.y - b.y) < 1e-6 && std::abs(a.z - b.z) < 1e-6;
    };
    ASSERT_GT(length(0), 3000.0);
    EXPECT_TRUE(near(sim::PoseOnCycle(guideway, cycle, 0, 1000.0, 2000.0),
                     sim::PoseAt(guideway, cycle[0], 3000.0)));
    // Into the next move where the track runs on.
    EXPECT_TRUE(near(sim::PoseOnCycle(guideway, cycle, 0, length(0) - 500.0, 1500.0),
                     sim::PoseAt(guideway, cycle[1], 1000.0)));
    // Straight on past a reversal stop's node.
    const auto reversal = std::ranges::find_if(laid.lines[0].stops, [](const sim::LineStop& stop) {
        return stop.platform == sim::kNoPlatform;
    });
    ASSERT_NE(reversal, laid.lines[0].stops.end());
    const std::uint32_t move = reversal->move;
    const sim::TrackPose end = sim::PoseAt(guideway, cycle[move], length(move));
    const sim::TrackPose beyond = sim::PoseOnCycle(guideway, cycle, move, length(move), 5000.0);
    EXPECT_NEAR(beyond.x, end.x + (end.dx * 5.0), 1e-6);
    EXPECT_NEAR(beyond.z, end.z + (end.dz * 5.0), 1e-6);
    EXPECT_NEAR(std::hypot(beyond.x - end.x, beyond.z - end.z), 5.0, 1e-6);
    // Behind a train that has turned and left by the crossover: in the same
    // tail, not off along the crossover's line, and facing the node.
    const std::uint32_t after = (move + 1) % static_cast<std::uint32_t>(cycle.size());
    const sim::TrackPose behind = sim::PoseOnCycle(guideway, cycle, after, 0.0, -5000.0);
    EXPECT_NEAR(behind.x, end.x + (end.dx * 5.0), 1e-6);
    EXPECT_NEAR(behind.z, end.z + (end.dz * 5.0), 1e-6);
    EXPECT_NEAR(behind.dx, -end.dx, 1e-9);
    EXPECT_NEAR(behind.dz, -end.dz, 1e-9);
}
