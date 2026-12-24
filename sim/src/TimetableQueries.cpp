// What the simulation and the view ask of a built timetable: the next ride,
// where a train is, and a driver's run. Timetable.cpp builds it.
#include "mechapunk/sim/Timetable.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

namespace mechapunk::sim {

namespace {

constexpr double kDay = static_cast<double>(kMinutesPerDay);
// Today's ride search tolerance, in minutes.
constexpr double kSlack = 1e-9;

}  // namespace

std::optional<Timetable::Boarding> Timetable::Ride(std::uint32_t line, std::uint32_t fromStation,
                                                   std::uint32_t toStation,
                                                   double readyAt) const {
    if (line >= lines_.size() || fromStation == toStation) {
        return std::nullopt;
    }
    const auto& data = lines_[line];
    const auto today = std::floor(readyAt / kDay) * kDay;
    // The service day that began yesterday may still run after midnight;
    // tomorrow's trains come if none of today's will take the rider.
    // The stops of the cycle at the boarding station, the only ones a ride can
    // start from.
    if (fromStation >= data.stopsAtStation.size() || data.stopsAtStation[fromStation].empty()) {
        return std::nullopt;
    }
    const auto& boardingStops = data.stopsAtStation[fromStation];
    const double latestOffset = data.latestOffsetAt[fromStation];
    for (const double dayStart : {today - kDay, today, today + kDay}) {
        // Runs are sorted by start, and none reaches a stop later than its
        // profile plus the most any run waits: skip the ones that are long gone.
        const double earliestStart =
            readyAt - dayStart - latestOffset - data.maxLateMinutes - (2.0 * kSlack);
        auto index = static_cast<std::size_t>(std::ranges::lower_bound(
            data.runs, earliestStart, {}, [](const Run& run) { return run.arrives.front(); }) - data.runs.begin());
        for (; index != data.runs.size(); ++index) {
            const auto& run = data.runs[index];
            if (run.arrives.front() >= kServiceEndMinute) {
                continue;  // As today, no run of the day starts after service ends.
            }
            // Where a rider boarding stop `from` of this run leaves at
            // `toStation`: at a later stop of the run, and on a loop line at a
            // stop of the same train's next run - but not past the place where
            // the cycle comes back to the platform boarded at, since a train
            // that returns to that station is a wait, not a ride.
            const auto alight = [&](std::size_t from)
                -> std::optional<std::pair<std::size_t, std::size_t>> {
                const auto inRun = [&](std::size_t first) -> std::optional<std::size_t> {
                    for (std::size_t to = first; to != data.stops.size(); ++to) {
                        if (data.stationOfStop[to] == fromStation) {
                            return std::nullopt;  // Back where it boarded.
                        }
                        if (data.stationOfStop[to] == toStation) {
                            return to;
                        }
                    }
                    return std::nullopt;
                };
                if (const auto to = inRun(from + 1)) {
                    return std::make_pair(index, *to);
                }
                if (!data.loop) {
                    return std::nullopt;
                }
                for (std::size_t next = index + 1; next != data.runs.size(); ++next) {
                    if (data.runs[next].train != run.train) {
                        continue;
                    }
                    if (const auto to = inRun(0)) {
                        return std::make_pair(next, *to);
                    }
                    return std::nullopt;  // That train runs no more this service day.
                }
                return std::nullopt;
            };
            for (const std::size_t from : boardingStops) {
                if (run.arrives[from] + dayStart + kSlack < readyAt) {
                    continue;  // The doors are not open at or after `readyAt`.
                }
                const auto where = alight(from);
                if (!where) {
                    continue;
                }
                const auto& carried = data.runs[where->first];
                return Boarding{.run = static_cast<std::uint32_t>(index),
                                .train = run.train,
                                .dayStart = static_cast<std::int64_t>(dayStart),
                                .fromStop = static_cast<std::uint32_t>(from),
                                .toStop = static_cast<std::uint32_t>(where->second),
                                .fromDeparts = dayStart + run.departs[from],
                                .toArrives = dayStart + carried.arrives[where->second]};
            }
        }
    }
    return std::nullopt;
}

// Where a line's train is at `time`: today's service day's run of it, or
// yesterday's if the train is still coming home from it, as today's
// `Metro::TrainAt` takes.
std::optional<Timetable::TrainRun> Timetable::TrainRunAt(std::uint32_t line, std::uint32_t train,
                                                        double time) const {
    if (line >= lines_.size()) {
        return std::nullopt;
    }
    const auto& data = lines_[line];
    const auto today = std::floor(time / kDay) * kDay;
    std::optional<TrainRun> found;
    for (const double dayStart : {today - kDay, today}) {
        for (std::size_t index = 0; index != data.runs.size(); ++index) {
            if (data.runs[index].train != train) {
                continue;
            }
            const auto starts = dayStart + data.runs[index].arrives.front();
            const auto ends = dayStart + RunEnd(line, index);
            if (starts - kSlack > time || time > ends + kSlack) {
                continue;
            }
            found = Timetable::TrainRun{.run = static_cast<std::uint32_t>(index),
                                        .dayStart = static_cast<std::int64_t>(dayStart),
                                        .starts = starts,
                                        .ends = ends,
                                        // A run's times count from its day's start.
                                        .at = PositionInto(line, index, time - dayStart),
                                        .into = time - dayStart};
            const auto& current = data.runs[index];
            for (std::size_t stop = 0; stop != current.arrives.size(); ++stop) {
                if (time - dayStart >= current.arrives[stop] && time - dayStart <= current.departs[stop]) {
                    found->standing = static_cast<std::uint32_t>(stop);
                    break;
                }
            }
        }
    }
    return found;
}

// The train's next arrival at its cycle's first stop at or after `after`, so a
// driver can take it there.
std::optional<double> Timetable::NextStopAt(std::uint32_t line, std::uint32_t train,
                                             double after) const {
    if (line >= lines_.size()) {
        return std::nullopt;
    }
    const auto& data = lines_[line];
    if (train >= data.profile.trains) {
        return std::nullopt;
    }
    const auto today = std::floor(after / kDay) * kDay;
    if (FirstRunMinute(line, train) >= kServiceEndMinute) {
        return std::nullopt;  // This train sits every service day out.
    }
    for (const double dayStart : {today - kDay, today, today + kDay}) {
        for (std::size_t index = 0; index != data.runs.size(); ++index) {
            if (data.runs[index].train != train) {
                continue;
            }
            if (const auto at = dayStart + data.runs[index].arrives.front(); at + kSlack >= after) {
                return at;  // The runs are sorted by start.
            }
        }
        // The train's last run of the day ends back at the first stop, after
        // the end of service, and that stop counts too, as today's.
        for (std::size_t index = data.runs.size(); index-- > 0;) {
            if (data.runs[index].train != train) {
                continue;
            }
            if (const auto at = dayStart + RunEnd(line, index); at + kSlack >= after) {
                return at;
            }
            break;  // The train runs no more of this day.
        }
    }
    return std::nullopt;
}

// A driver's run on a train, as today's `Metro::PlanDriverRun`: on at the first
// stop there from `readyAt`, off at its last stop there before the handover, the
// end of the shift or the train's own end.
std::optional<DriverRun> Timetable::PlanDriverRun(std::uint32_t line, std::uint32_t train,
                                                 double readyAt, double handoverAt,
                                                 double latestOff) const {
    if (line >= lines_.size() || train >= lines_[line].profile.trains) {
        return std::nullopt;
    }
    const auto boards = NextStopAt(line, train, readyAt);
    if (!boards) {
        return std::nullopt;
    }
    const auto roundTrip = lines_[line].profile.roundTripMinutes;
    std::optional<double> off;
    double at = *boards;
    while (at < handoverAt) {
        const auto next = NextStopAt(line, train, at + 1e-6);
        if (!next || *next > latestOff || *next - at > roundTrip + 1e-6) {
            break;
        }
        off = at = *next;
    }
    if (!off) {
        return std::nullopt;
    }
    return DriverRun{.train = train,
                     .boards = *boards,
                     .departs = *boards + kDwellMinutes,
                     .alights = *off};
}

}  // namespace mechapunk::sim
