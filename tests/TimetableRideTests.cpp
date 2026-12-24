// The next train by binary search: its answers are those of a plain search over
// every run, and very late runs do not make it look at more of them.
#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr double kDay = static_cast<double>(sim::kMinutesPerDay);

// The most a run arrives anywhere later than its line's profile says.
double LatestBy(const sim::Timetable& timetable, std::uint32_t line) {
    double late = 0.0;
    const auto& stops = timetable.ProfileOf(line).stops;
    for (const auto& run : timetable.RunsOf(line)) {
        for (std::size_t stop = 0; stop != run.arrives.size(); ++stop) {
            late = std::max(late, run.arrives[stop] - run.arrives.front() - stops[stop].arrives);
        }
    }
    return late;
}

// The ride a plain search finds: every run of yesterday, today and tomorrow in
// the order they start, every stop of the cycle, no shortcuts. On a loop, a line
// that never turns back, a ride can run on into the same train's next run.
std::optional<sim::Timetable::Boarding> PlainRide(const sim::Timetable& timetable,
                                                  std::uint32_t line, std::uint32_t from,
                                                  std::uint32_t to, double readyAt) {
    const auto& runs = timetable.RunsOf(line);
    const std::size_t stops = timetable.StopsOf(line).size();
    bool loop = true;
    for (std::size_t stop = 0; stop != stops; ++stop) {
        loop = loop && timetable.StationOfStop(line, stop) != sim::kNoPlatform;
    }
    const auto ride = [&](double day, std::size_t index, std::size_t on, std::size_t offRun,
                          std::size_t off) {
        return sim::Timetable::Boarding{.run = static_cast<std::uint32_t>(index),
                                        .train = runs[index].train,
                                        .dayStart = static_cast<std::int64_t>(day),
                                        .fromStop = static_cast<std::uint32_t>(on),
                                        .toStop = static_cast<std::uint32_t>(off),
                                        .fromDeparts = day + runs[index].departs[on],
                                        .toArrives = day + runs[offRun].arrives[off]};
    };
    const double today = std::floor(readyAt / kDay) * kDay;
    for (const double day : {today - kDay, today, today + kDay}) {
        for (std::size_t index = 0; index != runs.size(); ++index) {
            const auto& run = runs[index];
            if (run.arrives.front() >= sim::kServiceEndMinute) {
                continue;
            }
            for (std::size_t on = 0; on != stops; ++on) {
                if (timetable.StationOfStop(line, on) != from ||
                    run.arrives[on] + day + 1e-9 < readyAt) {
                    continue;
                }
                // The stops the train makes from here: the rest of this run's and,
                // on a loop, those of its next run.
                std::vector<std::pair<std::size_t, std::size_t>> ahead;
                for (std::size_t off = on + 1; off != stops; ++off) {
                    ahead.emplace_back(index, off);
                }
                for (std::size_t next = index + 1; loop && next != runs.size(); ++next) {
                    if (runs[next].train == run.train) {
                        for (std::size_t off = 0; off != stops; ++off) {
                            ahead.emplace_back(next, off);
                        }
                        break;
                    }
                }
                bool back = false;  // Back where it boarded: a wait, not a ride.
                std::size_t inRun = index;
                for (const auto& [offRun, off] : ahead) {
                    back = back && offRun == inRun;  // The next run counts afresh.
                    inRun = offRun;
                    const std::uint32_t station = timetable.StationOfStop(line, off);
                    back = back || station == from;
                    if (!back && station == to) {
                        return ride(day, index, on, offRun, off);
                    }
                }
            }
        }
    }
    return std::nullopt;
}

struct Lines {
    sim::Guideway way;
    std::vector<sim::TransitLine> lines;
};

Lines CityLines(std::uint64_t seed) {
    const auto world = sim::World::Generate({.seed = seed, .robots = 2000});
    return {world.State().city.guideway, world.State().city.lines};
}

// The same lines with trains added to each, one at a time, until a run of it
// is over an hour late: what the Metro Authority does to crowded lines.
Lines WithLateRuns(Lines city) {
    for (std::uint32_t line = 0; line != city.lines.size(); ++line) {
        auto& trains = city.lines[line].trains;
        trains = sim::Timetable(city.way, city.lines).ProfileOf(line).trains;
        for (int added = 0; added != 12; ++added) {
            if (LatestBy(sim::Timetable(city.way, city.lines), line) > 60.0) {
                return city;
            }
            ++trains;
        }
    }
    return city;
}

// A one-way street of a hand-made network, and a loop line along some of them
// with a station where each begins.
struct Street {
    std::uint32_t from{}, to{}, lengthMm{};
};
struct Ring {
    std::vector<std::uint32_t> streets;
    std::uint32_t trains{};
};

Lines Rings(std::uint32_t nodes, const std::vector<Street>& streets,
            const std::vector<Ring>& rings) {
    Lines made;
    for (std::uint32_t node = 0; node != nodes; ++node) {
        made.way.nodes.push_back(sim::TrackPoint{.x = static_cast<std::int32_t>(node) * 1000});
    }
    for (const auto& [from, to, lengthMm] : streets) {
        made.way.segments.push_back(
            sim::TrackSegment{.from = sim::TrackEnd{.node = from, .side = sim::NodeSide::A},
                              .to = sim::TrackEnd{.node = to, .side = sim::NodeSide::B},
                              .control1 = made.way.nodes[from],
                              .control2 = made.way.nodes[to],
                              .lengthMm = lengthMm,
                              .metersPerMinute = 500U});
    }
    for (const Ring& ring : rings) {
        sim::TransitLine line;
        line.trains = ring.trains;
        for (std::uint32_t move = 0; move != ring.streets.size(); ++move) {
            const std::uint32_t segment = ring.streets[move];
            const std::uint32_t station = streets[segment].from;
            if (std::ranges::find(line.stations, station) == line.stations.end()) {
                line.stations.push_back(station);
            }
            line.cycle.push_back(sim::TrackMove{.segment = segment, .forward = true});
            line.stops.push_back(sim::LineStop{
                .move = move,
                .atMm = 0,
                .platform = static_cast<std::uint32_t>(made.way.platforms.size())});
            made.way.platforms.push_back(sim::Platform{
                .station = station, .segment = segment, .centerMm = 0, .side = 1});
        }
        made.lines.push_back(std::move(line));
    }
    return made;
}

// Reads a binary search over `runs` runs can need, for two stops on three days.
std::uint32_t SearchReads(std::size_t runs) {
    return 6U * (static_cast<std::uint32_t>(std::log2(static_cast<double>(runs))) + 3U);
}

// Every pair of stations of every line, over a day, around the minutes the
// service day turns at - 00:00, 01:00 and 05:00 - and around a train's very
// arrival. Fails when a ride read more times than a binary search does.
void CompareRides(const Lines& city) {
    const sim::Timetable timetable(city.way, city.lines);
    std::vector<double> minutes;
    for (double at = 0.0; at < kDay; at += 97.0) {
        minutes.push_back((3.0 * kDay) + at);
    }
    for (const double turn : {0.0, 60.0, 300.0}) {
        for (const double by : {-1.0, -0.5, 0.0, 0.25, 1.0, 9.0}) {
            minutes.push_back((4.0 * kDay) + turn + by);
        }
    }
    for (std::uint32_t line = 0; line != city.lines.size(); ++line) {
        const auto& runs = timetable.RunsOf(line);
        ASSERT_FALSE(runs.empty());
        std::vector<double> asked = minutes;
        for (const std::size_t run : {std::size_t{0}, runs.size() / 2, runs.size() - 1}) {
            for (const double by : {0.0, 5e-10, 2e-9}) {  // Either side of the tolerance.
                asked.push_back((3.0 * kDay) + runs[run].arrives[1] + by);
            }
        }
        // The last trains of the day, when a loop's train may have no next run.
        for (std::size_t run = runs.size() - std::min<std::size_t>(runs.size(), 12);
             run != runs.size(); ++run) {
            for (const double arrives : runs[run].arrives) {
                asked.push_back((3.0 * kDay) + arrives);
            }
        }
        for (const std::uint32_t from : city.lines[line].stations) {
            for (const std::uint32_t to : city.lines[line].stations) {
                for (const double ready : asked) {
                    if (from == to) {
                        continue;
                    }
                    const auto expected = PlainRide(timetable, line, from, to, ready);
                    const auto ride = timetable.Ride(line, from, to, ready);
                    EXPECT_EQ(ride.has_value(), expected.has_value());
                    if (!ride || !expected) {
                        continue;
                    }
                    EXPECT_EQ(ride->run, expected->run) << line << ' ' << from << ' ' << to << ' ' << ready;
                    EXPECT_EQ(ride->train, expected->train);
                    EXPECT_EQ(ride->dayStart, expected->dayStart);
                    EXPECT_EQ(ride->fromStop, expected->fromStop);
                    EXPECT_EQ(ride->toStop, expected->toStop);
                    // To the last bit: a rounding apart is another future.
                    EXPECT_EQ(ride->fromDeparts, expected->fromDeparts);
                    EXPECT_EQ(ride->toArrives, expected->toArrives);
                    EXPECT_LE(ride->examined, SearchReads(runs.size()));
                }
            }
        }
    }
}

// REQ-271
TEST(TimetableRide, AnswersAsAPlainSearchDoes) {
    for (const std::uint64_t seed : {3U, 5U, 8U}) {
        SCOPED_TRACE(seed);
        CompareRides(CityLines(seed));
    }
}

// REQ-271
TEST(TimetableRide, VeryLateRunsAreNotSearchedForever) {
    for (const std::uint64_t seed : {3U, 5U, 8U}) {
        SCOPED_TRACE(seed);
        const Lines onTime = CityLines(seed);
        const Lines late = WithLateRuns(onTime);
        const sim::Timetable timetable(late.way, late.lines);
        double latest = 0.0;
        for (std::uint32_t line = 0; line != late.lines.size(); ++line) {
            latest = std::max(latest, LatestBy(timetable, line));
        }
        ASSERT_GT(latest, 60.0) << "no line of this city can be made late";
        CompareRides(late);
    }
}

// REQ-271
TEST(TimetableRide, ALoopRunsOnIntoTheSameTrainsNextRun) {
    // Two rings that share the street from 0 to 1, so their trains wait there.
    const Lines rings = Rings(5,
                              {{0, 1, 1000000}, {1, 2, 1000000}, {2, 3, 1000000},
                               {3, 0, 1000000}, {1, 4, 1000000}, {4, 0, 1000000}},
                              {{.streets = {0, 1, 2, 3}, .trains = 3},
                               {.streets = {0, 4, 5}, .trains = 2}});
    const sim::Timetable timetable(rings.way, rings.lines);
    ASSERT_EQ(timetable.ProfileOf(0).trains, 3U);
    ASSERT_GT(std::max(LatestBy(timetable, 0), LatestBy(timetable, 1)), 0.0);
    CompareRides(rings);
}

// Late in the day the first train still to come may be on its last run, which
// takes nobody past the end of the cycle; a later one of another train does.
// REQ-271
TEST(TimetableRide, ALoopsLastRunIsPassedOverForOneThatRunsOn) {
    CompareRides(Rings(6,
                       {{0, 2, 5450317}, {2, 1, 2534351}, {1, 0, 1454564}, {5, 1, 3765134},
                        {1, 4, 6276017}, {4, 3, 2627251}, {3, 0, 3959649}, {0, 5, 1701023}},
                       {{.streets = {0, 1, 2}, .trains = 6},
                        {.streets = {3, 4, 5, 6, 7}, .trains = 3}}));
}

// REQ-271
TEST(TimetableRide, ALoopMayCallAtAStationTwice) {
    CompareRides(Rings(3, {{0, 1, 1000000}, {1, 2, 1000000}, {2, 1, 1000000}, {1, 0, 1000000}},
                       {{.streets = {0, 1, 2, 3}, .trains = 2}}));
}

}  // namespace
