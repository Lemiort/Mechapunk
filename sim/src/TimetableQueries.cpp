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

std::optional<Timetable::WayOff> Timetable::WayOffFrom(const LineData& data, std::size_t from,
                                                       std::uint32_t toStation) {
    const std::uint32_t fromStation = data.stationOfStop[from];
    const auto next = [&](std::size_t stop) -> std::optional<std::size_t> {
        for (; stop != data.stops.size(); ++stop) {
            if (data.stationOfStop[stop] == fromStation) {
                return std::nullopt;  // Back where it boarded.
            }
            if (data.stationOfStop[stop] == toStation) {
                return stop;
            }
        }
        return std::nullopt;
    };
    if (const auto stop = next(from + 1)) {
        return WayOff{.stop = *stop};
    }
    if (const auto stop = data.loop ? next(0) : std::nullopt) {
        return WayOff{.stop = *stop, .inNextRun = true};
    }
    return std::nullopt;
}

std::optional<Timetable::Boarding> Timetable::Ride(std::uint32_t line, std::uint32_t fromStation,
                                                   std::uint32_t toStation,
                                                   double readyAt) const {
    if (line >= lines_.size() || fromStation == toStation) {
        return std::nullopt;
    }
    const auto& data = lines_[line];
    // The stops of the cycle at the boarding station, the only ones a ride can
    // start from.
    if (fromStation >= data.stopsAtStation.size() || data.runs.empty()) {
        return std::nullopt;
    }
    std::uint32_t examined = 0;
    const auto today = std::floor(readyAt / kDay) * kDay;
    // The service day that began yesterday may still run after midnight;
    // tomorrow's trains come if none of today's will take the rider.
    for (const double dayStart : {today - kDay, today, today + kDay}) {
        const auto gone = [&](double arrives) {
            ++examined;
            return arrives + dayStart + kSlack < readyAt;
        };
        // The day's first run, in the order they start, whose doors open at a
        // stop here at or after `readyAt` and that goes on to `toStation`; of two
        // stops of one run, the earlier one in the cycle. REQ-271
        std::optional<Boarding> best;
        for (const std::uint32_t from : data.stopsAtStation[fromStation]) {
            const auto& peaks = data.peakArrivals[from];
            if (gone(peaks.back())) {
                continue;  // Nothing comes here any more on this day.
            }
            const auto off = WayOffFrom(data, from, toStation);
            if (!off) {
                continue;
            }
            auto run = static_cast<std::size_t>(std::ranges::partition_point(peaks, gone) -
                                                peaks.begin());
            std::size_t offRun = run;
            if (off->inNextRun) {
                // Not every run has a next one, so look on from there.
                for (offRun = NextRunOf(data, run); offRun == data.runs.size() && ++run != offRun;) {
                    if (data.runs[run].arrives.front() < kServiceEndMinute &&
                        !gone(data.runs[run].arrives[from])) {
                        offRun = NextRunOf(data, run);
                    }
                }
                if (offRun == data.runs.size()) {
                    continue;
                }
            }
            if (!best || run < best->run) {
                best = Boarding{.run = static_cast<std::uint32_t>(run),
                                .train = data.runs[run].train,
                                .dayStart = static_cast<std::int64_t>(dayStart),
                                .fromStop = from,
                                .toStop = static_cast<std::uint32_t>(off->stop),
                                .fromDeparts = dayStart + data.runs[run].departs[from],
                                .toArrives = dayStart + data.runs[offRun].arrives[off->stop]};
            }
        }
        if (best) {
            best->examined = examined;
            return best;
        }
    }
    return std::nullopt;
}

// The same train's next run of the day, or the number of runs if it has none.
std::size_t Timetable::NextRunOf(const LineData& data, std::size_t run) {
    std::size_t next = run + 1;
    while (next < data.runs.size() && data.runs[next].train != data.runs[run].train) {
        ++next;
    }
    return std::min(next, data.runs.size());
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
