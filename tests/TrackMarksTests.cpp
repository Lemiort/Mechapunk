// Which street blocks carry track, worked out once for many questions: the
// same answers as working each out afresh.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

void ExpectSameBlocks(const sim::City& city) {
    const sim::TrackMarks marks(city);
    const std::vector<bool> all = marks.Blocks();
    EXPECT_EQ(all, sim::BlocksWithTrack(city));
    EXPECT_GT(std::ranges::count(all, true), 0);
    for (std::uint32_t line = 0; line != city.lines.size(); ++line) {
        for (const bool atEnd : {true, false}) {
            const std::vector<std::uint32_t> tail = sim::TailSegments(city, line, atEnd);
            ASSERT_FALSE(tail.empty());
            const std::vector<bool> without = marks.Blocks(tail);
            EXPECT_EQ(without, sim::BlocksWithTrack(city, tail)) << "line " << line;
        }
    }
    // One piece of track at a time, every other ignored.
    for (std::uint32_t only = 0; only < city.guideway.segments.size(); only += 7) {
        std::vector<std::uint32_t> others;
        for (std::uint32_t segment = 0; segment != city.guideway.segments.size(); ++segment) {
            if (segment != only) {
                others.push_back(segment);
            }
        }
        EXPECT_EQ(marks.Blocks(others), sim::BlocksWithTrack(city, others)) << "segment " << only;
    }
}

// REQ-273
TEST(TrackMarks, AnswerAsWorkingThemOutAfreshDoes) {
    for (const std::uint64_t seed : {3U, 5U}) {
        SCOPED_TRACE(seed);
        ExpectSameBlocks(sim::World::Generate({.seed = seed, .robots = 2000}).State().city);
    }
}

// Track the town laid itself as it grew.
// REQ-273
TEST(TrackMarks, AnswerForATownThatLaidItsOwn) {
    sim::SimSettings settings;
    settings.city.plannedMetro = 1;
    sim::World world = sim::World::Generate({.seed = 1, .robots = 3000, .settings = settings});
    const std::size_t atFirst = world.State().city.guideway.segments.size();
    world.RunFor(10 * sim::kMinutesPerDay);
    ASSERT_GT(world.State().city.guideway.segments.size(), atFirst);
    ExpectSameBlocks(world.State().city);
}

// A curve runs along both blocks of the corner it rounds, and only those.
// REQ-273
TEST(TrackMarks, ACurveRunsAlongBothBlocksItJoins) {
    // 3 - 4 - 5    Streets of 100 m; the curve comes from 0 toward 1 and
    // |   |   |    turns there toward 4.
    // 0 - 1 - 2
    sim::City city;
    for (std::int32_t node = 0; node != 6; ++node) {
        city.nodes.push_back({sim::NodeId{static_cast<std::uint32_t>(node)}, (node % 3) * 100,
                              (node / 3) * 100});
    }
    const auto street = [&city](std::uint32_t from, std::uint32_t to) {
        city.edges.push_back({sim::NodeId{from}, sim::NodeId{to}, 100});
    };
    street(0, 1);
    street(1, 2);
    street(3, 4);
    street(4, 5);
    street(0, 3);
    street(1, 4);
    street(2, 5);
    const std::int32_t radius = sim::kCurveRadiusMm;
    city.guideway.nodes = {{.x = 100000 - radius, .y = 0, .z = 0}, {.x = 100000, .y = 0, .z = radius}};
    city.guideway.segments.push_back(
        sim::TrackSegment{.from = sim::TrackEnd{.node = 0, .side = sim::NodeSide::A},
                          .to = sim::TrackEnd{.node = 1, .side = sim::NodeSide::B},
                          .control1 = {.x = 100000 - (radius / 2), .y = 0, .z = 0},
                          .control2 = {.x = 100000, .y = 0, .z = radius / 2},
                          .lengthMm = 23562U,
                          .metersPerMinute = sim::kCurveMetersPerMinute});
    const std::vector<bool> expected{true, false, false, false, false, true, false};
    EXPECT_EQ(sim::TrackMarks(city).Blocks(), expected);
    EXPECT_EQ(sim::BlocksWithTrack(city), expected);
}

// REQ-273
TEST(TrackMarks, ATailFitsByTheSameBlocks) {
    const sim::City city = sim::World::Generate({.seed = 3, .robots = 2000}).State().city;
    const std::vector<bool> carries = sim::TrackMarks(city).Blocks();
    std::uint32_t fit = 0;
    std::uint32_t blocked = 0;
    for (const sim::CityEdge& street : city.edges) {
        const bool fits = sim::TailFits(city, street.to, street.from, carries);
        EXPECT_EQ(fits, sim::TailFits(city, street.to, street.from));
        (fits ? fit : blocked) += 1;
    }
    EXPECT_GT(fit, 0U);
    EXPECT_GT(blocked, 0U);
}

}  // namespace
