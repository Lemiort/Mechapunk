#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"

namespace mechapunk::sim {

// The elevated metro. Every row and every column of stations with at least
// two stations is a line. A line has two tracks, one each way, and a tail
// track beyond each end: a train runs into the tail, the driver changes
// ends, and it crosses over to the other track. Each line has a depot
// beyond its first station; trains leave it from kServiceStartMinute, run
// whole round trips, and go back once a round trip would start after
// kServiceEndMinute (01:00 the next day), standing kDwellMinutes at the first
// platform a last time to let everyone off.
//
// The timetable is fixed by the city alone, so it is never saved: a train
// about every kTargetHeadwayMinutes each way, evenly spaced. Times are game
// minutes since Day 1 00:00, as fractions, for smooth drawing; the
// simulation rounds them up to whole ticks.

inline constexpr double kTrainMetersPerMinute = 500.0;  // 30 km/h
inline constexpr double kDwellMinutes = 0.5;       // At each platform.
inline constexpr double kReverseMinutes = 1.0;     // In a tail track.
inline constexpr double kTailMeters = 40.0;        // Beyond an end station.
// How far each track runs on past its tail's crossover before it ends: a
// whole train (27 m) and a little, so a train fits clear of the switch.
inline constexpr double kStubMeters = 30.0;
// How far a turning train's middle runs on past the crossover into the tail:
// half the train (13.5 m) and a meter, so its back clears the switch.
inline constexpr double kTurnInMeters = 14.5;
inline constexpr double kDepotMinutes = 1.5;       // Depot to first platform.
inline constexpr double kDoorMinutes = 0.05;       // Doors sliding open or shut.
inline constexpr double kTargetHeadwayMinutes = 4.0;
inline constexpr std::uint32_t kServiceStartMinute = 5 * 60;
inline constexpr std::uint32_t kServiceEndMinute = 25 * 60;
// The minute of day the Metro Authority changes a line's trains: after service
// ends (01:00) and before the depot runs begin (04:58).
inline constexpr std::uint32_t kTrainReviewMinute = 3 * 60;
// A driver's walk between its crew room and its line's first platform. The
// crew's shifts (Venues.cpp) overlap by enough for this and a round trip, so
// a driver going off hands its train to the next shift's at that platform.
inline constexpr double kCrewWalkMinutes = 2.0;
// Changing lines at a station: down or up a level to the other platform.
inline constexpr double kTransferMinutes = 1.0;

enum class LineAxis : std::uint8_t { Row, Column };
// Up runs from a line's first station to its last, Down back.
enum class Direction : std::uint8_t { Up, Down };

struct MetroLine {
    LineAxis axis{LineAxis::Row};
    // Indices into City::stations, in order along the line (west to east
    // for rows, north to south for columns).
    std::vector<std::uint32_t> stations;
    // Meters along the line from its first station.
    std::vector<double> meters;
    // The line's timetable: minutes from a round trip's start, when a train
    // reaches its first station on the up track.
    std::vector<double> upArrives, upDeparts, downArrives, downDeparts;
    double roundTripMinutes{};
    std::uint32_t trains{};
    double headwayMinutes{};
};

// One ride on one line.
struct Leg {
    std::uint32_t line{};
    Direction direction{Direction::Up};
    std::uint32_t fromStation{};  // Indices into City::stations.
    std::uint32_t toStation{};
    double departs{};
    double arrives{};
    // Which train, which run of its service day carries the ride, and the
    // start of that run's round trip. A route step names its train by run
    // (task O, step O2), so a leg has to say which run it boards.
    std::uint32_t train{};
    std::uint32_t run{};
    double roundTripStart{};
    // The stops of the line's saved cycle the ride boards and leaves at:
    // their platforms are where a rider waits and gets off.
    std::uint32_t fromStop{};
    std::uint32_t toStop{};
};

// A metro driver's run in one shift: the train it takes over at its line's
// first station, and the stop there where it hands the train on.
struct DriverRun {
    std::uint32_t train{};
    double boards{};   // Doors open at the first station, up track.
    double departs{};
    double alights{};  // The train stands at the same platform again.
};

// Where a train is, for drawing.
struct TrainState {
    enum class Phase : std::uint8_t { InDepot, LeavingDepot, Running, EnteringDepot };
    std::uint32_t line{};
    std::uint32_t train{};
    Phase phase{Phase::InDepot};
    // Running: meters along the line (negative and beyond its length in the
    // tail tracks), the track's side from -1 (up track) to +1 (down track);
    // trains keep right, so -1 is the right of a train running up,
    // and whether it is driven toward the line's end.
    double meters{};
    double side{-1.0};
    bool towardEnd{true};
    // The end the driver drives from, along the line: +1 toward its end, -1
    // toward its start. While a train reverses in a tail track the driver
    // walks to the other end, and this passes smoothly between the two.
    double cab{1.0};
    // LeavingDepot and EnteringDepot: how far, 0 to 1, from the depot.
    double progress{};
    // Running: the move of its line's saved cycle the train's middle is on,
    // and how far along it in millimetres (Guideway.hpp's PoseAt).
    std::uint32_t move{};
    double alongMm{};
    // The driving end along the way the train is posed (its move's direction
    // of travel): +1 at the front, -1 at the back. It slides from front to
    // back while the train stands reversing, so the cab and the lights move
    // with the driver through the train; once the driver is at the back the
    // train is `turned` and that end is its front again (+1).
    double cabAhead{1.0};
    // In or out of its depot by laid depot track (TransitLine::fromDepot): the
    // train's middle is `alongMm` along move `move` of its way out of the shed,
    // driven toward the line, or back toward the shed when `depotBackward`.
    bool onDepotWay{false};
    bool depotBackward{false};
    // Turning at a reversal, as the timetable stands it at the crossover
    // node: the train runs on into the tail at line speed and brakes, its
    // middle `tailMm` past the node (up to kTurnInMeters); stands while the
    // driver walks to the back cab; then, `turned`, faces the other way and
    // pulls out through the switch onto the crossover's move, `tailMm` short
    // of the node. 0 and false anywhere else.
    double tailMm{};
    bool turned{false};
    // Running and standing at a platform: how far its doors are open, from 0
    // (shut) to 1. They slide open over kDoorMinutes after it stops and shut
    // over the same time before it leaves.
    double doors{};
};

class Timetable;

// The metro as the city's saved guideway and lines run it: the timetable
// (Timetable.hpp) says when every train is where, and `Metro` answers in
// the shape the rest of the game uses: stations, lines and a train's place
// along its street. A city whose guideway has not been laid has no lines.
class Metro {
public:
    explicit Metro(const City& city);

    [[nodiscard]] const std::vector<MetroLine>& Lines() const noexcept {
        return lines_;
    }
    // The line along `axis` through a station; nothing when none does.
    [[nodiscard]] std::optional<std::uint32_t> LineOf(std::uint32_t station,
                                                      LineAxis axis) const;
    // A station's place along a line.
    [[nodiscard]] std::optional<std::size_t> IndexOn(std::uint32_t line,
                                                     std::uint32_t station) const;
    // REQ-071
    // The earliest ride from one station to another on a line whose doors
    // open (kDwellMinutes before it leaves) at or after `readyAt`. Nothing when they are not both on it or no more
    // trains run before the next day's service.
    [[nodiscard]] std::optional<Leg> Ride(std::uint32_t line,
                                          std::uint32_t fromStation,
                                          std::uint32_t toStation,
                                          double readyAt) const;
    // The quickest way between two stations: one ride along a shared line,
    // or two with a change where the first station's line crosses the
    // second's. Empty when no train gets there before the next day.
    [[nodiscard]] std::vector<Leg> Route(std::uint32_t fromStation,
                                         std::uint32_t toStation,
                                         double readyAt) const;
    // The timetable the answers above come from; another metro has another one.
    [[nodiscard]] const std::shared_ptr<const Timetable>& SharedTimetable() const noexcept {
        return timetable_;
    }
    // Every train of every line at `time`.
    [[nodiscard]] std::vector<TrainState> TrainsAt(double time) const;
    // One train of a line at `time`.
    [[nodiscard]] TrainState TrainAt(std::uint32_t line, std::uint32_t train,
                                     double time) const;
    // Which train of a line runs one of its service day's runs, numbered as the
    // timetable numbers them (0 is the one that starts first). A route step names
    // the run it rides, so the view has to ask which train that run belongs to
    // before it can pose the car (task O, step O3c2b). 0 when the line has no
    // such run.
    [[nodiscard]] std::uint32_t TrainOfRun(std::uint32_t line, std::uint32_t run) const;
    // How many runs a line makes in one service day, numbered as the timetable
    // numbers them: a reader can ask whether the run a route step saved still exists.
    [[nodiscard]] std::size_t RunCount(std::uint32_t line) const;
    // The service day (whole days since Day 1 00:00) whose run `run` of `line`
    // leaves its `stop` at `time`: a run's number comes again every day.
    [[nodiscard]] std::int64_t ServiceDayOf(std::uint32_t line, std::uint32_t run,
                                            std::uint32_t stop, double time) const;
    // The run of a train's driver ready at the line's first station at
    // `readyAt`: on at the train's first stop there from then, off at its
    // first stop there from `handoverAt` (where the next driver gets on), or
    // at its last stop there by `latestOff` or before the depot if sooner.
    // Nothing when the train runs no round trip in between (at night, or a
    // shift too short).
    [[nodiscard]] std::optional<DriverRun> PlanDriverRun(std::uint32_t line, std::uint32_t train,
                                                         double readyAt, double handoverAt,
                                                         double latestOff) const;
    // The station where a row line and a column line cross.
    [[nodiscard]] std::optional<std::uint32_t> Crossing(std::uint32_t rowLine,
                                                        std::uint32_t columnLine) const;

private:
    // A train's first stop at its line's first platform, up track, at or
    // after `after`: the start of one of its round trips, or its last
    // arrival there before the depot.
    [[nodiscard]] std::optional<double> NextStopAt(std::uint32_t line, std::uint32_t train,
                                                   double after) const;
    // Puts a train in or out of its depot onto the laid depot track, `progress`
    // from 0 (the shed) to 1 (the first platform), or the other way back.
    void PlaceOnDepotWay(TrainState& state, double progress, bool backward) const;
    // Where a cycle move starts and ends along its line's street, in meters
    // from the first station, and on which side of the street (-1 up track,
    // +1 down track); a crossover runs between the two sides.
    struct MoveFrame {
        double from{}, to{}, sideFrom{}, sideTo{};
        double lengthMm{};
    };

    std::vector<MetroLine> lines_;
    // Immutable, shared by the copies of a Metro.
    std::shared_ptr<const Timetable> timetable_;
    std::vector<std::vector<MoveFrame>> frames_;  // Per line, per cycle move.
    // Per line and train: the lengths of the moves of its way out of the depot.
    std::vector<std::vector<std::vector<double>>> depotWays_;
    // Per station: the lines that serve it, in line order, and its place on
    // each of them (the same order).
    std::vector<std::vector<std::uint32_t>> linesAt_;
    std::vector<std::vector<std::uint32_t>> indexAt_;
    // Per station: its row line and column line, if any.
    std::vector<std::optional<std::uint32_t>> rowLine_;
    std::vector<std::optional<std::uint32_t>> columnLine_;
};

// A metro depot: a building whose rooms are all crew rooms, raised by
// generation at a line's first station or by a town's Metro Authority.
[[nodiscard]] bool IsDepot(const Building& building) noexcept;

// Whether an intersection is on a line's way: under a block or a turn its
// saved cycle runs over (task N, step N7c), wherever the line has turned.
[[nodiscard]] bool OnLineStreet(const City& city, std::uint32_t line, NodeId node);

// Each line's depot, by line: the one saved with the line (TransitLine::depot),
// when that building still stands. An invalid id: the line has none yet.
[[nodiscard]] std::vector<EntityId> LineDepots(const City& city, const Metro& metro);

}  // namespace mechapunk::sim
