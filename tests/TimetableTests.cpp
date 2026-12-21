#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::World City() { return sim::World::Generate({.seed = 3, .robots = 2000}); }

// Where a grid line's station of index `index` stands in its cycle's stops:
// the stations along the up track, a reversal in the far tail, the stations
// again in reverse along the down track, a reversal in the near one.
std::size_t StopOf(std::size_t count, bool down, std::size_t index) {
    return down ? count + 1U + (count - 1U - index) : index;
}

// A hand-built Y: a single-track trunk A-B-C, a branch to P on past C, a branch
// to Q off C, and crossovers as the turnarounds, so a line's cycle runs out over
// its track and back over the mirror, and the two lines share the trunk.
//
//     A --- B --- C --- P === p   out: 0,1,2; crossover 3; back: 4,5,6
//     A === a --- b --- C         crossover 7 closes the loop
//     C --- Q === q --- C         line 1's branch: 8,9,10
//
// Line 0's cycle is 0,1,2,3,4,5,6,7 and line 1's 0,1,8,9,10,5,6,7, so they share
// the trunk's out segments 0 and 1 and its back ones 5,6 and 7, and C joins
// six segments, which makes it a switch whose block reaches 30 m back along
// each of them. Segments are 100 m and the crossovers 20 m, at 500 m a minute:
// a round trip runs 640 m and stands at four platforms, 1.28 + 5 x 0.5 = 3.78
// minutes, so one train a line - and the line placed second runs into the one
// placed first over the whole trunk, every lap.
struct Y {
    sim::Guideway way;
    std::vector<sim::TransitLine> lines;
};

void AddNode(sim::Guideway& way, std::int32_t x, std::int32_t z) {
    way.nodes.push_back(sim::TrackPoint{.x = x, .y = 0, .z = z});
}

// A rail from node `from` to node `to`, `lengthMm` long, straight at 500 m a
// minute.
void AddTrack(sim::Guideway& way, std::uint32_t from, std::uint32_t to,
             std::uint32_t lengthMm) {
    way.segments.push_back(sim::TrackSegment{.from = sim::TrackEnd{.node = from,
                                                                  .side = sim::NodeSide::A},
                                             .to = sim::TrackEnd{.node = to,
                                                                .side = sim::NodeSide::B},
                                             .control1 = way.nodes[from],
                                             .control2 = way.nodes[to],
                                             .lengthMm = lengthMm,
                                             .metersPerMinute = 500U});
}

// One line: its stations, its cycle, and its stops as which station's platform
// stands on which move of that cycle and how far along it.
void AddLine(sim::Guideway& way, std::vector<sim::TransitLine>& lines,
             std::vector<std::uint32_t> stations,
             std::vector<std::uint32_t> segments,
             const std::vector<std::array<std::uint32_t, 3>>& stops) {
    sim::TransitLine line;
    line.stations = std::move(stations);
    line.level = 0U;
    for (const auto segment : segments) {
        line.cycle.push_back(sim::TrackMove{.segment = segment, .forward = true});
    }
    for (const auto& stop : stops) {
        line.stops.push_back(sim::LineStop{.move = stop[0],
                                           .atMm = stop[1],
                                           .platform = static_cast<std::uint32_t>(
                                               way.platforms.size())});
        way.platforms.push_back(sim::Platform{.station = line.stations[stop[2]],
                                              .segment = line.cycle[stop[0]].segment,
                                              .centerMm = stop[1],
                                              .side = 1});
    }
    lines.push_back(std::move(line));
}

// The Y's eleven rails, in the order the cycles above name them.
Y BuildY() {
    Y y;
    // A, B, C, P along the trunk, p past the crossover at P, then the mirror
    // back at b, a, and Q and q off C.
    for (const auto& at : {std::pair{0, 0}, std::pair{100, 0}, std::pair{200, 0},
                            std::pair{300, 0}, std::pair{200, 100}, std::pair{100, 100},
                            std::pair{0, 100}, std::pair{200, -100},
                            std::pair{300, -100}}) {
        AddNode(y.way, at.first, at.second);
    }
    AddTrack(y.way, 0, 1, 100000);  // 0: A -> B
    AddTrack(y.way, 1, 2, 100000);  // 1: B -> C
    AddTrack(y.way, 2, 3, 100000);  // 2: C -> P
    AddTrack(y.way, 3, 4, 20000);   // 3: the crossover at P: P -> p
    AddTrack(y.way, 4, 2, 100000);  // 4: p -> C, past C's platform again
    AddTrack(y.way, 2, 5, 100000);  // 5: C -> b
    AddTrack(y.way, 5, 6, 100000);  // 6: b -> a
    AddTrack(y.way, 6, 0, 20000);   // 7: a -> A, the crossover that closes it
    AddTrack(y.way, 2, 7, 100000);  // 8: C -> Q
    AddTrack(y.way, 7, 8, 100000);  // 9: Q -> q
    AddTrack(y.way, 8, 2, 100000);  // 10: q -> C, past C's platform again
    // Line 0: A, B, C out to P and back past C; line 1: A, B, C out to Q and
    // back past C. Every stop is a platform stop, so none is a reversal stop.
    AddLine(y.way, y.lines, {0U, 1U, 2U, 3U}, {0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U},
            {{0U, 0U, 0U}, {1U, 0U, 1U}, {2U, 0U, 2U}, {3U, 0U, 3U}, {4U, 100000U, 2U}});
    // The stop's first number is the index into the cycle, not the segment's.
    AddLine(y.way, y.lines, {0U, 1U, 2U, 7U}, {0U, 1U, 8U, 9U, 10U, 5U, 6U, 7U},
            {{0U, 0U, 0U}, {1U, 0U, 1U}, {2U, 0U, 2U}, {3U, 0U, 3U},
             {4U, 100000U, 2U}});
    return y;
}

// REQ-070
TEST(Timetable, SharedTrackHoldsOneTrainPerBlock) {
    const auto y = BuildY();
    const sim::Timetable timetable(y.way, y.lines);
    ASSERT_EQ(timetable.LineCount(), 2U);
    ASSERT_FALSE(timetable.RunsOf(0).empty());
    ASSERT_FALSE(timetable.RunsOf(1).empty());

    // The Y's own numbers: 640 m at 500 m a minute and 2.5 minutes standing at
    // its five stops - C twice, on the way out and on the way back - so one
    // train a line, every 3.78 minutes.
    EXPECT_NEAR(timetable.ProfileOf(0).roundTripMinutes, 3.78, 1e-9);
    EXPECT_EQ(timetable.ProfileOf(0).trains, 1U);

    // Every block of the day, of both lines together, holds at most one train
    // at a time: no two runs' spans of a block overlap.
    struct Held {
        std::uint32_t block{};
        std::uint32_t line{};
        double enters{}, leaves{};
    };
    std::vector<Held> all;
    for (std::uint32_t line = 0; line != timetable.LineCount(); ++line) {
        for (std::size_t run = 0; run != timetable.RunsOf(line).size(); ++run) {
            for (const auto& span :
                 timetable.Occupied(line, static_cast<std::uint32_t>(run))) {
                all.push_back({span.block, line, span.enters, span.leaves});
            }
        }
    }
    ASSERT_FALSE(all.empty());
    std::ranges::sort(all, [](const Held& one, const Held& other) {
        return one.block != other.block ? one.block < other.block
                                       : one.enters < other.enters;
    });
    for (std::size_t at = 1; at != all.size(); ++at) {
        if (all[at].block != all[at - 1U].block) {
            continue;  // A different block: its times say nothing about this one.
        }
        EXPECT_GE(all[at].enters, all[at - 1U].leaves - 1e-9)
            << "block " << all[at].block << ", line " << all[at].line;
    }
    // And the two lines really do share blocks: the second runs track the first
    // has reserved.
    bool shared = false;
    for (const auto& one : all) {
        shared = shared ||
                 (one.line == 1U && one.block < y.way.segments.size());
    }
    EXPECT_TRUE(shared) << "the second line runs none of the first line's track";

    // A run that is held starts later than its nominal minute - the minute it
    // would have started with nothing in its way. The line placed first is
    // never held; the line placed second, whose train follows the first's over
    // the whole trunk, is held over and over.
    const auto out = static_cast<double>(sim::kServiceStartMinute + sim::kDepotMinutes);
    std::vector<std::uint32_t> waits(timetable.LineCount(), 0U);
    for (std::uint32_t line = 0; line != timetable.LineCount(); ++line) {
        const auto& profile = timetable.ProfileOf(line);
        std::vector<std::uint32_t> laps(profile.trains, 0U);
        for (const auto& run : timetable.RunsOf(line)) {
            const auto nominal = out + static_cast<double>(run.train) *
                                            profile.headwayMinutes +
                                        static_cast<double>(laps[run.train]++) *
                                            profile.roundTripMinutes;
            if (run.arrives.front() > nominal + 1e-9) {
                waits[line] += 1U;
            }
            // Nothing runs before its own train's previous run is home.
            EXPECT_GE(run.arrives.front(), nominal);
        }
    }
    EXPECT_EQ(waits[0], 0U) << "the first line's trains were held";
    EXPECT_GT(waits[1], 100U) << "the later line's trains barely held";
}

// A hand-built loop line: a triangle of three 100 m segments, a station at each
// corner, and nothing to reverse in - so a ride can run past the end of the
// cycle onto the same train's next run. Its round trip is 300 m and 1.5
// minutes of standing: 2.1 minutes, so one train running every 2.1 minutes.
struct Loop {
    sim::Guideway way;
    std::vector<sim::TransitLine> lines;
};

Loop BuildLoop() {
    Loop loop;
    for (const std::array<std::int32_t, 2> corner : {
             std::array<std::int32_t, 2>{0, 0}, std::array<std::int32_t, 2>{100000, 0},
             std::array<std::int32_t, 2>{50000, -86603}}) {
        loop.way.nodes.push_back(
            sim::TrackPoint{.x = corner[0], .y = 0, .z = corner[1]});
    }
    for (const std::uint32_t from : {0U, 1U, 2U}) {
        AddTrack(loop.way, from, (from + 1U) % 3U, 100000U);
    }
    sim::TransitLine line;
    line.stations = std::vector<std::uint32_t>{0U, 1U, 2U};
    line.level = 0U;
    for (const std::uint32_t segment : {0U, 1U, 2U}) {
        line.cycle.push_back(sim::TrackMove{.segment = segment, .forward = true});
    }
    // A platform at each corner, where the cycle enters it and leaves it again.
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> place{{0U, 0U},
                                                                    {0U, 100000U},
                                                                    {1U, 100000U}};
    for (std::size_t at = 0; at != place.size(); ++at) {
        line.stops.push_back(sim::LineStop{.move = place[at].first,
                                           .atMm = place[at].second,
                                           .platform = static_cast<std::uint32_t>(
                                               loop.way.platforms.size())});
        loop.way.platforms.push_back(
            sim::Platform{.station = line.stations[at],
                          .segment = place[at].first,
                          .centerMm = place[at].second,
                          .side = 1});
    }
    loop.lines.push_back(std::move(line));
    return loop;
}

}  // namespace

// REQ-070
TEST(Timetable, GridLinesRunAtTheMetrosMinutes) {
    const sim::World world = City();
    const sim::City& city = world.State().city;
    const sim::Metro metro(world.State().city);
    const sim::Timetable timetable(city.guideway, city.lines);
    ASSERT_FALSE(metro.Lines().empty());
    ASSERT_EQ(timetable.LineCount(), metro.Lines().size());
    for (std::uint32_t line = 0; line != metro.Lines().size(); ++line) {
        const sim::MetroLine& metroLine = metro.Lines()[line];
        const auto& profile = timetable.ProfileOf(line);
        const auto& saved = city.lines[line];
        const std::size_t count = metroLine.stations.size();
        ASSERT_EQ(profile.stops.size(), 2U * count + 2U) << "line " << line;
        EXPECT_EQ(saved.stops[count].platform, sim::kNoPlatform) << "line " << line;
        EXPECT_EQ(saved.stops.back().platform, sim::kNoPlatform) << "line " << line;
        for (std::size_t index = 0; index != count; ++index) {
            for (const bool down : {false, true}) {
                const auto stop = StopOf(count, down, index);
                const auto platform = saved.stops[stop].platform;
                ASSERT_NE(platform, sim::kNoPlatform) << "line " << line;
                EXPECT_EQ(city.guideway.platforms[platform].station,
                          metroLine.stations[index])
                    << "line " << line << " stop " << stop;
                const double tolerance = 0.01;
                if (down) {
                    EXPECT_NEAR(profile.stops[stop].arrives,
                                metroLine.downArrives[index], tolerance)
                        << "line " << line << " stop " << stop;
                    EXPECT_NEAR(profile.stops[stop].departs,
                                metroLine.downDeparts[index], tolerance)
                        << "line " << line << " stop " << stop;
                } else {
                    EXPECT_NEAR(profile.stops[stop].arrives,
                                metroLine.upArrives[index], tolerance)
                        << "line " << line << " stop " << stop;
                    EXPECT_NEAR(profile.stops[stop].departs,
                                metroLine.upDeparts[index], tolerance)
                        << "line " << line << " stop " << stop;
                }
            }
        }
        EXPECT_EQ(profile.trains, metroLine.trains) << "line " << line;
        EXPECT_NEAR(profile.headwayMinutes, metroLine.headwayMinutes, 0.01)
            << "line " << line;
        // No grid line shares a block with another, so nothing ever holds: every
        // run starts at its nominal minute, one train's runs back to back. The
        // round trip is a hair over `Metro`'s - the guideway's turns add 0.32 m
        // - so the minutes are the timetable's own, and later runs of a train
        // drift from the metro's formula by that much per round trip.
        std::vector<std::uint32_t> runs(metroLine.trains, 0U);
        double lastStart = -1.0;
        for (const auto& run : timetable.RunsOf(line)) {
            const auto nominal = static_cast<double>(sim::kServiceStartMinute +
                                                     sim::kDepotMinutes) +
                                 static_cast<double>(run.train) *
                                     profile.headwayMinutes +
                                 static_cast<double>(runs[run.train]++) *
                                     profile.roundTripMinutes;
            EXPECT_NEAR(run.arrives.front(), nominal, 1e-9) << "line " << line;
            EXPECT_GE(run.arrives.front(), lastStart);
            lastStart = run.arrives.front();
        }
    }
}

TEST(Timetable, RidesLeaveAndArriveAsTheMetroDoes) {
    const sim::World world = City();
    const sim::City& city = world.State().city;
    const sim::Metro metro(world.State().city);
    const sim::Timetable timetable(city.guideway, city.lines);
    for (std::uint32_t line = 0; line != metro.Lines().size(); ++line) {
        const auto& metroLine = metro.Lines()[line];
        const auto& stations = metroLine.stations;
        for (std::size_t from = 0; from != stations.size(); ++from) {
            for (std::size_t to = 0; to != stations.size(); ++to) {
                if (from == to) {
                    continue;
                }
                // The minutes asked about are set off `Metro`'s own grid: a rider
                // waiting just before a train reaches the platform, and one
                // waiting half a headway before it. The two timetables' runs
                // drift apart by 0.0006 minutes a round trip - the guideway's
                // turns - so a ready-at time of its own could land a hair either
                // side of a train and ask for the next one; these cannot.
                const auto anchor = metro.Ride(line, stations[from], stations[to], 320.0);
                ASSERT_TRUE(anchor.has_value()) << "line " << line;
                const auto aboard = anchor->departs - sim::kDwellMinutes;
                const double halfHeadway = metroLine.headwayMinutes / 2.0;
                for (const double before : {0.4, halfHeadway}) {
                    const auto readyAt = aboard - before;
                    const auto leg = metro.Ride(line, stations[from],
                                                stations[to], readyAt);
                    const auto ride = timetable.Ride(line, stations[from],
                                                     stations[to], readyAt);
                    ASSERT_TRUE(leg.has_value()) << "line " << line << " at " << readyAt;
                    ASSERT_TRUE(ride.has_value()) << "line " << line << " at " << readyAt;
                    EXPECT_NEAR(leg->departs, ride->fromDeparts, 0.02)
                        << "line " << line << " at " << readyAt;
                    EXPECT_NEAR(leg->arrives, ride->toArrives, 0.02)
                        << "line " << line << " at " << readyAt;
                    EXPECT_EQ(leg->train, ride->train)
                        << "line " << line << " at " << readyAt;
                }
            }
        }
    }
}

TEST(Timetable, ALoopLineRidesOnIntoItsNextRun) {
    const Loop loop = BuildLoop();
    const sim::Timetable timetable(loop.way, loop.lines);
    ASSERT_EQ(timetable.LineCount(), 1U);
    EXPECT_NEAR(timetable.ProfileOf(0).roundTripMinutes, 2.1, 1e-9);
    EXPECT_EQ(timetable.ProfileOf(0).trains, 1U);
    const auto& runs = timetable.RunsOf(0);
    ASSERT_GE(runs.size(), 2U);
    // From its last station to its second, boarded as the train reaches that
    // last station: the cycle ends before the rider's stop, so the ride runs
    // on into the same train's next run.
    const auto& run = runs.front();
    const auto ride = timetable.Ride(0, 2U, 1U, run.arrives.back());
    ASSERT_TRUE(ride.has_value());
    EXPECT_EQ(ride->run, 0U);
    EXPECT_EQ(ride->train, 0U);
    EXPECT_EQ(ride->fromStop, 2U);
    EXPECT_EQ(ride->toStop, 1U);
    EXPECT_LT(ride->toStop, ride->fromStop);
    EXPECT_NEAR(ride->fromDeparts, run.departs.back(), 1e-9);
    EXPECT_GT(ride->toArrives, run.departs.back());
    EXPECT_NEAR(ride->toArrives, runs[1].arrives[1], 1e-9);
}
