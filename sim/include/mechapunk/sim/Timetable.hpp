#pragma once

// REQ-070
// The timetable: when every train of every line runs, read off the guideway.
//
// A line's saved cycle gives its **run profile**: the minutes from a run's start
// (its arrival at the cycle's first stop) to each of its stops' arrival and
// departure. A move takes `lengthMm / 1000 / metersPerMinute` minutes; a
// platform stop stands `kDwellMinutes`, a reversal stop `kReverseMinutes`; the
// first stop's arrival is 0. Trains and headway come out as today's do, and the
// times are added in the order today's `Metro` constructor adds them, so a line
// over straight grid track gets today's numbers to within the extra length of
// its crossovers.
//
// One service day's runs are then placed line by line, train by train, and
// every piece of the way may hold only one train at a time: a **block** is a
// segment, plus each `TrackCrossing` pair as one block, plus each switch node
// with its segments' first and last 30 m. A run that would enter a block
// another train holds waits at its previous stop until the block is clear plus
// `kHoldWaitMinutes` and runs late from there, and that train's next run starts
// no earlier than it ended. Where no track is shared nothing ever waits, so a
// grid city's timetable is today's.
//
// A run's stored times count from the start of the service day it runs on;
// queries take and give minutes since Day 1 00:00 and shift whole days, as
// `Metro` does today. Nothing here is saved: it follows from the guideway and
// the lines.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"

namespace mechapunk::sim {

// A train waits this long past the moment a block it wanted clears: the design's
// half a minute, so two lines sharing a trunk keep a breathing space.
inline constexpr double kHoldWaitMinutes = 0.5;

class Timetable {
public:
    explicit Timetable(const Guideway& guideway, const std::vector<TransitLine>& lines);

    // How many trains a timetable gives a line, as its profile says, without
    // placing anybody's day.
    // REQ-273
    [[nodiscard]] static std::uint32_t TrainsFor(const Guideway& guideway, const TransitLine& line);

    // A line's run profile: minutes from a run's start, one per stop of
    // `TransitLine::stops` in cycle order.
    struct StopTime {
        double arrives{}, departs{};
    };
    struct Profile {
        std::vector<StopTime> stops;
        double roundTripMinutes{};
        std::uint32_t trains{};
        double headwayMinutes{};
    };

    // One train's run of a service day: one lap of the cycle, times in minutes
    // from that day's start, one per stop in cycle order.
    struct Run {
        std::uint32_t train{};
        std::vector<double> arrives, departs;
    };

    // A ride: which run of a line's service day carries it, at which stops of
    // the cycle its doors open at `fromStation` and at `toStation`, and when -
    // minutes since Day 1 00:00. `dayStart` is the day the run counts from.
    // Named `Boarding`, as the query that finds one is `Ride`.
    struct Boarding {
        std::uint32_t run{};
        std::uint32_t train{};
        std::int64_t dayStart{};
        std::uint32_t fromStop{}, toStop{};
        double fromDeparts{}, toArrives{};
        // How many times of runs the search read; only the tests ask.
        std::uint32_t examined{};
    };

    // Where a running train's middle is: the move of its line's cycle and how
    // far along it in millimetres, in the move's direction.
    struct Position {
        std::uint32_t move{};
        double alongMm{};
    };

    // A line's train at `time`: the run of its service day that `time` falls
    // in, when that run starts and ends (between runs the train stands at its
    // first stop or waits in its depot, which `Metro` draws), and where it is
    // when `time` is inside the run. Nothing when the train runs on neither
    // `time`'s day nor the day before, as today's `Metro::TrainAt` decides.
    struct TrainRun {
        std::uint32_t run{};
        std::int64_t dayStart{};
        double starts{}, ends{};
        std::optional<Position> at{};
        // The stop of the cycle the train stands at when `time` falls between
        // its arrival and its departure there, else nothing; `into` is the
        // minutes since its service day's start, as the run's times count.
        std::optional<std::uint32_t> standing{};
        double into{};
    };

    // The blocks a run is on and the interval of its service day it is on each
    // - its travel over every piece of every block, and standing inside a block
    // at a stop. Placed while the day is built; the tests of a hand-made
    // guideway use it to check no two trains are on one block at once.
    struct BlockSpan {
        std::uint32_t block{};
        double enters{}, leaves{};
    };

    // The stops and the cycle of a saved line, and which station each stop's
    // platform belongs to (`kNoPlatform` at a reversal): what `Metro` reads to
    // tell the view where a train is.
    [[nodiscard]] const std::vector<LineStop>& StopsOf(std::uint32_t line) const {
        return lines_.at(line).stops;
    }
    [[nodiscard]] const std::vector<TrackMove>& CycleOf(std::uint32_t line) const {
        return lines_.at(line).cycle;
    }
    [[nodiscard]] std::uint32_t StationOfStop(std::uint32_t line, std::size_t stop) const {
        return lines_.at(line).stationOfStop.at(stop);
    }
    // When a run ends, minutes from its service day's start: back at the
    // cycle's first stop, which is when the same train's next run starts.
    [[nodiscard]] double RunEndMinute(std::uint32_t line, std::uint32_t run) const {
        return RunEnd(line, run);
    }

    // How many lines the timetable runs: one per saved `TransitLine`, in the
    // order they are saved.
    [[nodiscard]] std::uint32_t LineCount() const {
        return static_cast<std::uint32_t>(lines_.size());
    }
    [[nodiscard]] const Profile& ProfileOf(std::uint32_t line) const {
        return lines_.at(line).profile;
    }
    // The line's runs of one service day, sorted by start: the same every day.
    [[nodiscard]] const std::vector<Run>& RunsOf(std::uint32_t line) const {
        return lines_.at(line).runs;
    }
    // The blocks of a line's run, minutes from its service day's start.
    [[nodiscard]] std::vector<BlockSpan> Occupied(std::uint32_t line,
                                                  std::uint32_t run) const;

    // The earliest ride from one station to another on a line, doors open at
    // `readyAt` or later, as today's `Metro::Ride`: the first run of `readyAt`'s
    // service day, the day before or the day after that boards at `fromStation`
    // at or after `readyAt` and reaches `toStation` at a later stop of that run
    // before the cycle comes back to the platform boarded at - a train that
    // returns to the station is a wait, not a ride. On a loop line the ride may
    // run on into the same train's next run, and `run` is the run boarded at.
    [[nodiscard]] std::optional<Boarding> Ride(std::uint32_t line, std::uint32_t fromStation,
                                               std::uint32_t toStation, double readyAt) const;

    // Where a line's train is at `time`, as today's `Metro::TrainAt` finds it.
    [[nodiscard]] std::optional<TrainRun> TrainRunAt(std::uint32_t line, std::uint32_t train,
                                                    double time) const;
    // The train's next arrival at its cycle's first stop at or after `after`,
    // as today's `Metro::NextStopAt`.
    [[nodiscard]] std::optional<double> NextStopAt(std::uint32_t line, std::uint32_t train,
                                                  double after) const;
    // A driver's run: the train it takes over and hands on, and when, as today's
    // `Metro::PlanDriverRun`.
    [[nodiscard]] std::optional<DriverRun> PlanDriverRun(std::uint32_t line, std::uint32_t train,
                                                        double readyAt, double handoverAt,
                                                        double latestOff) const;

private:
    // One piece of the way between two stops of a cycle: a move of the line's
    // cycle over part of its segment, from `fromMm` to `toMm` along the move.
    struct Piece {
        std::uint32_t move{}, segment{};
        std::uint32_t fromMm{}, toMm{};
        bool forward{true};
        double minutes{};
    };
    // The piece of a block that lies on one segment, in that segment's
    // millimetres from its `from` end.
    struct Span {
        std::uint32_t block{};
        std::uint32_t fromMm{}, toMm{};
    };
    // A stretch of the cycle from one stop to the next: its pieces and the
    // minutes over them.
    struct Leg {
        std::vector<Piece> pieces;
        double minutes{};
    };
    struct LineData {
        Profile profile;
        std::vector<TrackMove> cycle;  // As saved: the moves of one round trip.
        std::vector<Leg> legs;  // One per stop: the last one comes back to stop 0.
        std::vector<LineStop> stops;
        // The station of each stop's platform, `kNoPlatform` at a reversal.
        std::vector<std::uint32_t> stationOfStop;
        std::vector<Run> runs;
        bool loop{};  // A cycle with no reversal stop: a ride may run on.
        // Per stop at a platform and run: the latest any run up to and including
        // this one arrives there. It never falls, so `Ride` finds the first run
        // still to come by binary search, however late some of them are. Nobody
        // boards a run that starts after service ends, so it leaves it as it was.
        // REQ-271
        std::vector<std::vector<double>> peakArrivals;
        // Per station index: the stops of the cycle at it, where `Ride` may board.
        std::vector<std::vector<std::uint32_t>> stopsAtStation;
    };
    // A leg's piece, measured along its segment rather than along the move, so
    // the blocks of that segment can be found: `from` and `to` are the segment's
    // millimetres the piece starts and ends at in the direction of travel, `lo`
    // and `hi` the whole range of it, `enter` the minute its train starts over
    // it and `At` the minute its train is at one of them.
    struct Measured {
        std::uint32_t segment{};
        std::uint32_t from{}, to{}, lo{}, hi{};
        double enter{}, minutes{}, along{};  // `along`: the millimetres travelled, signed.

        [[nodiscard]] double At(std::uint32_t mm) const {
            if (along == 0.0 || minutes <= 0.0) {
                return enter;
            }
            return enter + minutes * (static_cast<double>(mm) - static_cast<double>(from)) /
                        along;
        }
    };

    void AddBlocks(const Guideway& guideway);
    Timetable() = default;
    void BuildLine(const Guideway& guideway, const TransitLine& saved);
    // One service day's runs of one line, against the blocks the lines placed
    // before it already hold.
    void PlaceLine(std::uint32_t line);
    // Add a run's blocks to what the day holds so far.
    void ReserveSpans(std::uint32_t line, const Run& run);
    // The minutes from a service day's start at which a line's train's first
    // run reaches the line's first stop: out of its depot `kDepotMinutes` after
    // `kServiceStartMinute`, and every train behind the one before it by one
    // headway.
    [[nodiscard]] double FirstRunMinute(std::uint32_t line, std::uint32_t train) const;
    // A leg's piece along its segment, entered at minute `enter`.
    [[nodiscard]] Measured MeasuredFor(const Piece& piece, double enter) const;
    // Where a rider who boards at stop `from` of the cycle gets off for a station:
    // at a later stop of the run, else on a loop line at a stop of the same
    // train's next run. In either run it looks no further than where the train is
    // back at the station boarded at: that is a wait, not a ride. It is the same
    // stop for every run.
    struct WayOff {
        std::size_t stop{};
        bool inNextRun{false};
    };
    [[nodiscard]] static std::optional<WayOff> WayOffFrom(const LineData& data, std::size_t from,
                                                          std::uint32_t toStation);
    [[nodiscard]] static std::size_t NextRunOf(const LineData& data, std::size_t run);
    // The interval a train measured along a segment spends on one of that
    // segment's blocks, when the two overlap at all.
    [[nodiscard]] std::optional<std::pair<double, double>> OverBlock(const Measured& track,
                                                                    const Span& span) const;
    // When a run ends: back at the cycle's first stop, which is when the same
    // train's next run starts if there is one.
    [[nodiscard]] double RunEnd(std::uint32_t line, std::uint32_t run) const;
    [[nodiscard]] Position PositionInto(std::uint32_t line, std::uint32_t run,
                                        double into) const;
    [[nodiscard]] std::vector<BlockSpan> SpansOf(std::uint32_t line, const Run& run) const;
    // How late a train leaving a stop at `depart` must wait for the blocks its
    // leg's pieces cross, if another train holds any of them.
    [[nodiscard]] std::optional<double> WaitsFor(const std::vector<Piece>& pieces,
                                                 double depart) const;
    // How late a train must arrive at a stop to stand there without holding a
    // block another train holds.
    [[nodiscard]] std::optional<double> WaitsAt(std::uint32_t line, std::size_t stop,
                                                double at) const;

    std::vector<LineData> lines_;
    // The blocks each segment belongs to: its own, every crossing it takes part
    // in, and the near-30 m spans of the blocks of its ends' switch nodes.
    std::vector<std::vector<Span>> blocksOfSegment_;
    std::vector<std::uint32_t> lengthMm_;
    // Held while one service day is being placed: every interval the runs
    // placed so far hold on each block, sorted by start. Emptied afterwards.
    std::vector<std::vector<std::pair<double, double>>> held_;
};

}  // namespace mechapunk::sim
