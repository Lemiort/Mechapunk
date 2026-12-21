// A growing town lays track along its streets (task N, step N7b): a line
// extended round a corner at either end, and a new line opened, each give a
// guideway and a cycle that a save loads and the timetable runs.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

// A 6 by 6 street grid of 40 m blocks with stations at the given corners and
// its grid track laid: rows at level 0, columns at level 1.
sim::City GridCity(const std::vector<std::array<std::int32_t, 2>>& places) {
    constexpr std::int32_t kSize = 6;
    sim::City city;
    for (std::int32_t z = 0; z < kSize; ++z) {
        for (std::int32_t x = 0; x < kSize; ++x) {
            city.nodes.push_back({sim::NodeId{static_cast<std::uint32_t>(city.nodes.size())}, x * 40, z * 40});
        }
    }
    const auto id = [](std::int32_t x, std::int32_t z) {
        return sim::NodeId{static_cast<std::uint32_t>((z * kSize) + x)};
    };
    for (std::int32_t z = 0; z < kSize; ++z) {
        for (std::int32_t x = 0; x + 1 < kSize; ++x) {
            city.edges.push_back({id(x, z), id(x + 1, z), 40});
        }
    }
    for (std::int32_t x = 0; x < kSize; ++x) {
        for (std::int32_t z = 0; z + 1 < kSize; ++z) {
            city.edges.push_back({id(x, z), id(x, z + 1), 40});
        }
    }
    for (const auto& place : places) {
        city.stations.push_back({.node = id(place[0] / 40, place[1] / 40), .name = "S"});
    }
    sim::LaidNetwork laid = sim::LayGridTracks(city);
    city.guideway = std::move(laid.guideway);
    city.lines = std::move(laid.lines);
    return city;
}

bool HasStation(const sim::City& city, sim::NodeId node) {
    return std::ranges::any_of(city.stations, [&](const sim::Station& station) { return station.node == node; });
}

std::uint32_t Turns(const sim::City& city, const std::vector<sim::NodeId>& path) {
    std::uint32_t turns = 0;
    for (std::size_t index = 1; index + 1 < path.size(); ++index) {
        const sim::CityNode& a = city.nodes[path[index - 1].value];
        const sim::CityNode& b = city.nodes[path[index].value];
        const sim::CityNode& c = city.nodes[path[index + 1].value];
        turns += (b.x - a.x) * (c.z - b.z) != (b.z - a.z) * (c.x - b.x) ? 1 : 0;
    }
    return turns;
}

// The first street node, by id, a path from `from` (away from `before`) to
// it turns at least once to reach, at a node with no station.
std::optional<std::vector<sim::NodeId>> TurningPath(const sim::City& city, sim::NodeId from,
                                                    sim::NodeId before) {
    for (const sim::CityNode& node : city.nodes) {
        if (HasStation(city, node.id)) {
            continue;
        }
        const auto path = sim::PlanTrackPath(city, from, before, node.id);
        if (path.size() >= 3 && Turns(city, path) >= 1) {
            return path;
        }
    }
    return std::nullopt;
}

// The guideway passes the checks a load runs (step N3) and its timetable
// carries a rider between two of the line's stations, both ways.
void ExpectRuns(const sim::City& city, std::uint32_t line, std::uint32_t from, std::uint32_t to) {
    const auto valid = sim::ValidateGuideway(city);
    ASSERT_TRUE(valid.has_value()) << valid.error();
    const sim::Metro metro(city);
    ASSERT_LT(line, metro.Lines().size());
    EXPECT_GT(metro.Lines()[line].trains, 0U);
    const auto ride = metro.Ride(line, from, to, 12.0 * 60.0);
    ASSERT_TRUE(ride.has_value()) << "no ride from " << from << " to " << to;
    EXPECT_GT(ride->arrives, ride->departs);
    const auto back = metro.Ride(line, to, from, 12.0 * 60.0);
    ASSERT_TRUE(back.has_value());
}

bool HasCurves(const sim::Guideway& guideway) {
    return std::ranges::any_of(guideway.segments, [](const sim::TrackSegment& segment) {
        return segment.metersPerMinute == sim::kCurveMetersPerMinute;
    });
}

}  // namespace

// REQ-072
TEST(TrackExtension, ALineExtendedRoundACornerAtItsEndRuns) {
    sim::City city = GridCity({{40, 80}, {80, 80}, {80, 40}, {80, 160}});
    ASSERT_FALSE(city.lines.empty());
    const sim::TransitLine& line = city.lines.front();
    const std::uint32_t last = line.stations.back();
    const std::uint32_t before = line.stations[line.stations.size() - 2];
    const auto path = TurningPath(city, city.stations[last].node, city.stations[before].node);
    ASSERT_TRUE(path.has_value());
    city.stations.push_back({.node = path->back(), .name = "New"});
    const auto station = static_cast<std::uint32_t>(city.stations.size() - 1);
    sim::ExtendLine(city, 0, true, *path, station);
    EXPECT_EQ(city.lines.front().stations.back(), station);
    EXPECT_TRUE(HasCurves(city.guideway)) << "a laid curve runs at the curve speed";
    // East-west track on level 0, north-south on level 1, climbing on the curves.
    for (const sim::TrackSegment& segment : city.guideway.segments) {
        const sim::TrackPoint& a = city.guideway.nodes[segment.from.node];
        const sim::TrackPoint& b = city.guideway.nodes[segment.to.node];
        if (segment.metersPerMinute == sim::kCurveMetersPerMinute) {
            EXPECT_NE(a.y, b.y) << "a curve turns from one level to the other";
        } else if (std::abs(b.x - a.x) > std::abs(b.z - a.z) * 4) {
            EXPECT_EQ(a.y, sim::kLevelDeckMm[0]);
            EXPECT_EQ(b.y, sim::kLevelDeckMm[0]);
        } else if (std::abs(b.z - a.z) > std::abs(b.x - a.x) * 4) {
            EXPECT_EQ(a.y, sim::kLevelDeckMm[1]);
            EXPECT_EQ(b.y, sim::kLevelDeckMm[1]);
        }
    }
    ExpectRuns(city, 0, city.lines.front().stations.front(), station);
}

TEST(TrackExtension, ALineExtendedAtItsStartRuns) {
    sim::City city = GridCity({{40, 80}, {80, 80}, {80, 40}, {80, 160}});
    const sim::TransitLine& line = city.lines.front();
    const std::uint32_t first = line.stations.front();
    const std::uint32_t second = line.stations[1];
    const auto path = TurningPath(city, city.stations[first].node, city.stations[second].node);
    ASSERT_TRUE(path.has_value());
    city.stations.push_back({.node = path->back(), .name = "New"});
    const auto station = static_cast<std::uint32_t>(city.stations.size() - 1);
    sim::ExtendLine(city, 0, false, *path, station);
    EXPECT_EQ(city.lines.front().stations.front(), station);
    EXPECT_EQ(city.lines.front().stops.front().atMm, 0U);
    ExpectRuns(city, 0, station, city.lines.front().stations.back());
}

TEST(TrackExtension, ANewLineOpensBetweenTwoStations) {
    sim::City city = GridCity({{40, 80}, {80, 80}, {80, 40}, {80, 160}});
    // Two new stations on the other level, a turn apart.
    const std::uint8_t level = city.lines.front().level == 0 ? 1 : 0;
    std::optional<std::vector<sim::NodeId>> path;
    for (const sim::CityNode& node : city.nodes) {
        if (HasStation(city, node.id)) {
            continue;
        }
        path = TurningPath(city, node.id, sim::NodeId{UINT32_MAX});
        if (path) {
            break;
        }
    }
    ASSERT_TRUE(path.has_value());
    city.stations.push_back({.node = path->front(), .name = "A"});
    city.stations.push_back({.node = path->back(), .name = "B"});
    const auto a = static_cast<std::uint32_t>(city.stations.size() - 2);
    const auto b = static_cast<std::uint32_t>(city.stations.size() - 1);
    const std::uint32_t line = sim::OpenLine(city, *path, a, b);
    ExpectRuns(city, line, a, b);
}

TEST(TrackExtension, ErasingSegmentsRenumbersTheRest) {
    sim::City city = GridCity({{40, 80}, {80, 80}, {80, 40}, {80, 160}});
    // A stub is in no cycle: erase the first one.
    std::vector<bool> inCycle(city.guideway.segments.size(), false);
    for (const sim::TransitLine& line : city.lines) {
        for (const sim::TrackMove& move : line.cycle) {
            inCycle[move.segment] = true;
        }
    }
    const auto stub = static_cast<std::uint32_t>(std::ranges::find(inCycle, false) - inCycle.begin());
    ASSERT_LT(stub, inCycle.size());
    const std::size_t segments = city.guideway.segments.size();
    const std::size_t nodes = city.guideway.nodes.size();
    sim::EraseSegments(city.guideway, city.lines, {stub});
    EXPECT_EQ(city.guideway.segments.size(), segments - 1);
    EXPECT_EQ(city.guideway.nodes.size(), nodes - 1) << "the stub's bumper node goes with it";
    const auto valid = sim::ValidateGuideway(city);
    EXPECT_TRUE(valid.has_value()) << valid.error();
}

// A new line shares a block of another line's track (task N, step N7d): it
// turns onto the row line's street, runs on its track for a block, and turns
// off again. The row line's segment is split at both junctions, both lines
// validate and run, and the timetable keeps their trains apart on the shared
// block.
// REQ-073
TEST(TrackExtension, ANewLineSharesABlockOfAnotherLinesTrack) {
    sim::City city = GridCity({{40, 80}, {160, 80}});
    const std::size_t segmentsBefore = city.guideway.segments.size();
    const auto at = [](std::int32_t x, std::int32_t z) {
        return sim::NodeId{static_cast<std::uint32_t>((z / 40 * 6) + (x / 40))};
    };
    const std::vector<sim::NodeId> path{at(80, 0), at(80, 40), at(80, 80), at(120, 80), at(120, 120),
                                        at(120, 160)};
    const auto shared = sim::SharedBlocks(city, path, std::nullopt);
    ASSERT_EQ(shared, (std::vector<bool>{false, false, true, false, false}));
    ASSERT_TRUE(sim::ShareablePath(city, path, shared));
    city.stations.push_back({.node = path.front(), .name = "A"});
    city.stations.push_back({.node = path.back(), .name = "B"});
    const auto a = static_cast<std::uint32_t>(city.stations.size() - 2);
    const auto b = static_cast<std::uint32_t>(city.stations.size() - 1);
    const std::uint32_t line = sim::OpenLine(city, path, a, b);
    // The two lines run over common segments.
    std::set<std::uint32_t> rowSegments;
    for (const sim::TrackMove& move : city.lines[0].cycle) {
        rowSegments.insert(move.segment);
    }
    const auto common = std::ranges::count_if(city.lines[line].cycle, [&](const sim::TrackMove& move) {
        return rowSegments.contains(move.segment);
    });
    EXPECT_EQ(common, 2) << "one shared block each way";
    EXPECT_GT(city.guideway.segments.size(), segmentsBefore);
    ExpectRuns(city, line, a, b);
    ExpectRuns(city, 0, city.lines[0].stations.front(), city.lines[0].stations.back());
    // No two trains on one block at once.
    const sim::Timetable table(city.guideway, city.lines);
    std::vector<std::vector<std::pair<double, double>>> held;
    for (std::uint32_t each = 0; each < table.LineCount(); ++each) {
        for (std::uint32_t run = 0; run < table.RunsOf(each).size(); ++run) {
            for (const auto& span : table.Occupied(each, run)) {
                if (span.block >= held.size()) {
                    held.resize(span.block + 1);
                }
                for (const auto& [enters, leaves] : held[span.block]) {
                    EXPECT_FALSE(span.enters < leaves - 1e-6 && enters < span.leaves - 1e-6)
                        << "block " << span.block;
                }
                held[span.block].push_back({span.enters, span.leaves});
            }
        }
    }
}
