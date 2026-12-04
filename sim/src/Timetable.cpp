#include "mechapunk/sim/Timetable.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace mechapunk::sim {

namespace {

constexpr double kDay = static_cast<double>(kMinutesPerDay);
// A switch node's block reaches this far along each segment attached to it.
constexpr std::uint32_t kSwitchMm = 30000;
// Today's ride search tolerance, in minutes.
constexpr double kSlack = 1e-9;
// Times one run may wait for another train before its place is fixed. Past this
// the guideway holds so much track that a day's runs would chase each other.
constexpr int kHoldTries = 64;

// How long a train stands at a stop: at a reversal, where its driver changes
// ends, otherwise at a platform.
double DwellOf(const LineStop& stop) {
    return stop.platform == kNoPlatform ? kReverseMinutes : kDwellMinutes;
}

}  // namespace

Timetable::Timetable(const Guideway& guideway, const std::vector<TransitLine>& lines) {
    AddBlocks(guideway);
    for (const auto& saved : lines) {
        BuildLine(guideway, saved);
    }
    // One service day, built once: it is the same every day, and a day's last
    // run comes home hours before the next day's first one leaves, so held
    // blocks never reach across a day.
    for (std::uint32_t line = 0; line != lines_.size(); ++line) {
        PlaceLine(line);
        auto& data = lines_[line];
        for (std::uint32_t stop = 0; stop != data.stops.size(); ++stop) {
            const std::uint32_t station = data.stationOfStop[stop];
            if (station == kNoPlatform) {
                continue;
            }
            if (station >= data.stopsAtStation.size()) {
                data.stopsAtStation.resize(station + 1);
                data.latestOffsetAt.resize(station + 1, 0.0);
            }
            data.stopsAtStation[station].push_back(stop);
            data.latestOffsetAt[station] =
                std::max(data.latestOffsetAt[station], data.profile.stops[stop].arrives);
        }
        for (const auto& run : data.runs) {
            for (std::size_t stop = 0; stop != run.arrives.size(); ++stop) {
                data.maxLateMinutes = std::max(
                    data.maxLateMinutes,
                    run.arrives[stop] - run.arrives.front() - data.profile.stops[stop].arrives);
            }
        }
    }
    held_.clear();
    held_.shrink_to_fit();
}

// Blocks: one per segment, one per `TrackCrossing` pair, one per switch node.
void Timetable::AddBlocks(const Guideway& guideway) {
    lengthMm_.reserve(guideway.segments.size());
    for (const auto& segment : guideway.segments) {
        lengthMm_.push_back(segment.lengthMm);
    }
    blocksOfSegment_.assign(guideway.segments.size(), {});
    for (std::uint32_t segment = 0; segment != guideway.segments.size(); ++segment) {
        blocksOfSegment_[segment].push_back({segment, 0, lengthMm_[segment]});
    }
    std::uint32_t block = static_cast<std::uint32_t>(guideway.segments.size());
    for (const auto& crossing : guideway.crossings) {
        // Two tracks of one level that cross in plan are one block, so only one
        // train may stand where they cross.
        if (crossing.first >= blocksOfSegment_.size() ||
            crossing.second >= blocksOfSegment_.size()) {
            continue;
        }
        for (const std::uint32_t segment : {crossing.first, crossing.second}) {
            blocksOfSegment_[segment].push_back({block, 0, lengthMm_[segment]});
        }
        ++block;
    }
    // Two segments attached to one side of a node are a switch: a train that
    // arrives there and turns needs the end of both segments clear, so the
    // node's block covers the first and last 30 m of every segment at it.
    struct Attachment {
        std::uint32_t segment{};
        std::uint8_t side{};
        bool from{true};  // Attached at the segment's `from` end.
    };
    std::map<std::uint32_t, std::vector<Attachment>> attached;
    for (std::uint32_t segment = 0; segment != guideway.segments.size(); ++segment) {
        const auto& track = guideway.segments[segment];
        attached[track.from.node].push_back(
            {segment, static_cast<std::uint8_t>(track.from.side), true});
        attached[track.to.node].push_back(
            {segment, static_cast<std::uint8_t>(track.to.side), false});
    }
    for (const auto& [node, list] : attached) {
        std::map<std::uint8_t, std::uint32_t> perSide;
        for (const auto& one : list) {
            ++perSide[one.side];
        }
        bool isSwitch = false;
        for (const auto& [side, count] : perSide) {
            isSwitch = isSwitch || count > 1;
        }
        if (!isSwitch) {
            continue;
        }
        for (const auto& one : list) {
            const auto reach = std::min<std::uint32_t>(lengthMm_[one.segment], kSwitchMm);
            const auto from = one.from ? std::uint32_t{0} : lengthMm_[one.segment] - reach;
            blocksOfSegment_[one.segment].push_back({block, from, from + reach});
        }
        ++block;
    }
    held_.resize(block);
}

void Timetable::BuildLine(const Guideway& guideway, const TransitLine& saved) {
    lines_.push_back({});
    auto& line = lines_.back();
    line.cycle = saved.cycle;
    line.stops = saved.stops;
    bool reversed = false;
    for (const auto& stop : saved.stops) {
        line.stationOfStop.push_back(stop.platform == kNoPlatform
                                        ? kNoPlatform
                                        : guideway.platforms[stop.platform].station);
        reversed = reversed || stop.platform == kNoPlatform;
    }
    line.loop = line.stops.size() >= 2 && !reversed;
    if (line.stops.size() < 2) {
        return;  // Nothing to run: no stretch between two stops.
    }
    const auto cycle = saved.cycle.size();
    for (const auto& stop : saved.stops) {
        if (stop.move >= cycle) {
            return;  // A stop off the cycle: nothing to time, as a bad save.
        }
    }
    for (std::size_t stop = 0; stop != line.stops.size(); ++stop) {
        // The stretch of the cycle from this stop to the next one, which for
        // the last stop is the way round to the first one again.
        const auto& target = line.stops[(stop + 1) % line.stops.size()];
        Leg leg;
        auto move = line.stops[stop].move;
        auto fromMm = line.stops[stop].atMm;
        for (std::size_t step = 0; step != cycle + 1; ++step) {
            const auto& at = saved.cycle[move];
            const auto& segment = guideway.segments[at.segment];
            // The next stop lies on this move ahead of the train, or ahead of
            // it the way round: the first case ends the stretch here.
            const bool done = move == target.move &&
                              (step != 0 || target.atMm >= fromMm);
            const auto toMm = done ? target.atMm : segment.lengthMm;
            const auto along =
                static_cast<double>(toMm > fromMm ? toMm - fromMm : fromMm - toMm);
            const auto minutes = along / 1000.0 / static_cast<double>(segment.metersPerMinute);
            if (toMm != fromMm) {
                leg.pieces.push_back({move, at.segment, fromMm, toMm, at.forward, minutes});
                leg.minutes += minutes;
            }  // A stop at a move's very start adds no stretch to run over.
            if (done) {
                break;
            }
            move = static_cast<std::uint32_t>((move + 1) % cycle);
            fromMm = 0;
        }
        line.legs.push_back(std::move(leg));
    }
    // The profile: minutes from the arrival at the cycle's first stop. Each
    // move's time is added once, in the order today's Metro constructor adds
    // them, so a straight line's numbers are today's.
    auto& profile = line.profile;
    double time = 0.0;
    for (std::size_t stop = 0; stop != line.stops.size(); ++stop) {
        if (stop != 0) {
            time += line.legs[stop - 1].minutes;
        }
        profile.stops.push_back({time, time + DwellOf(line.stops[stop])});
        time += DwellOf(line.stops[stop]);
    }
    time += line.legs.back().minutes;  // Back to the first stop: a round trip.
    profile.roundTripMinutes = time;
    profile.trains = saved.trains > 0
                         ? saved.trains
                         : std::max<std::uint32_t>(
                               1, static_cast<std::uint32_t>(std::ceil(time / kTargetHeadwayMinutes)));
    profile.headwayMinutes = time / static_cast<double>(profile.trains);
}

// Runs of one service day, minutes from its start, each train's runs back to
// back; a run that would enter a held block waits at its previous stop.
void Timetable::PlaceLine(std::uint32_t line) {
    auto& data = lines_[line];
    const auto& profile = data.profile;
    if (profile.stops.size() < 2 || profile.roundTripMinutes <= 0.0) {
        return;
    }
    for (std::uint32_t train = 0; train != profile.trains; ++train) {
        const auto first = FirstRunMinute(line, train);
        if (first >= kServiceEndMinute) {
            continue;  // This train sits the day out.
        }
        // As today: a run starts for every nominal start before the end of
        // service, and the last of them may come home after it.
        const auto laps = static_cast<std::int64_t>(std::ceil(
            (static_cast<double>(kServiceEndMinute) - first) / profile.roundTripMinutes));
        double cursor = first;  // The earliest this train's next run may start.
        for (std::int64_t lap = 0; lap < laps; ++lap) {
            Run run{.train = train};
            auto at = std::max(cursor,
                               first + static_cast<double>(lap) * profile.roundTripMinutes);
            for (std::size_t stop = 0; stop != profile.stops.size(); ++stop) {
                // It stands here a dwell and leaves when the way on is clear: a
                // train that would enter a held block waits here, and that
                // shifts its arrival here - and every later stop of its run -
                // by the same minutes.
                const auto dwell = profile.stops[stop].departs - profile.stops[stop].arrives;
                for (int attempt = 0; attempt != kHoldTries; ++attempt) {
                    // Not earlier than this: standing at a stop holds the blocks
                    // that reach where it stands, and the way on is the leg out
                    // of here, so both are asked about.
                    double need = at;
                    if (const auto stay = WaitsAt(line, stop, at); stay && *stay > need) {
                        need = *stay;
                    }
                    if (const auto on = WaitsFor(data.legs[stop].pieces, at + dwell);
                        on && *on - dwell > need) {
                        need = *on - dwell;
                    }
                    if (need <= at + kSlack) {
                        break;
                    }
                    at = need;  // Waits here, and runs late from here.
                }
                run.arrives.push_back(at);
                run.departs.push_back(at + dwell);
                at = at + dwell + data.legs[stop].minutes;  // And later at every later stop.
            }
            cursor = at;  // Back at the first stop, or later after a hold there.
            data.runs.push_back(std::move(run));
            ReserveSpans(line, data.runs.back());
        }
    }
    std::ranges::sort(data.runs, [](const Run& one, const Run& other) {
        return one.arrives.front() < other.arrives.front();
    });
}

void Timetable::ReserveSpans(std::uint32_t line, const Run& run) {
    for (const auto& span : SpansOf(line, run)) {
        auto& list = held_[span.block];
        const auto place =
            std::upper_bound(list.begin(), list.end(), std::make_pair(span.enters, 0.0));
        list.insert(place, std::make_pair(span.enters, span.leaves));
    }
}

double Timetable::FirstRunMinute(std::uint32_t line, std::uint32_t train) const {
    const auto& profile = lines_[line].profile;
    // Out of its depot `kDepotMinutes` before the first platform, and one
    // headway behind the train before it.
    return static_cast<double>(kServiceStartMinute + kDepotMinutes) +
           static_cast<double>(train) * profile.headwayMinutes;
}

// A leg's piece along its segment: the segment's millimetres it runs over,
// entered at minute `enter`, and the minute its train is at any of them.
Timetable::Measured Timetable::MeasuredFor(const Piece& piece, double enter) const {
    const auto length = lengthMm_[piece.segment];
    const auto from = piece.forward ? piece.fromMm : length - piece.fromMm;
    const auto to = piece.forward ? piece.toMm : length - piece.toMm;
    return Measured{.segment = piece.segment,
                    .from = from,
                    .to = to,
                    .lo = std::min(from, to),
                    .hi = std::max(from, to),
                    .enter = enter,
                    .minutes = piece.minutes,
                    .along = static_cast<double>(to) - static_cast<double>(from)};
}

// The minutes a train running over `track` spends on one block of that segment,
// when it runs over that block at all.
std::optional<std::pair<double, double>> Timetable::OverBlock(const Measured& track,
                                                             const Span& span) const {
    if (span.toMm <= track.lo || span.fromMm >= track.hi) {
        return std::nullopt;
    }
    const auto from = track.At(std::max(span.fromMm, track.lo));
    const auto to = track.At(std::min(span.toMm, track.hi));
    return std::make_pair(std::min(from, to), std::max(from, to));
}

// Every block the run is on, and when: standing at a stop inside one, and its
// travel over every piece of the way.
std::vector<Timetable::BlockSpan> Timetable::SpansOf(std::uint32_t line,
                                                     const Run& run) const {
    const auto& data = lines_[line];
    std::vector<BlockSpan> spans;
    for (std::size_t stop = 0; stop != run.arrives.size(); ++stop) {
        // Standing at a stop holds the blocks that cover its place.
        const auto& at = data.stops[stop];
        const auto& move = data.cycle[at.move];
        const auto mm = move.forward ? at.atMm : lengthMm_[move.segment] - at.atMm;
        for (const auto& span : blocksOfSegment_[move.segment]) {
            if (span.fromMm <= mm && mm <= span.toMm) {
                spans.push_back({span.block, run.arrives[stop], run.departs[stop]});
            }
        }
        // Then the stretch to the next stop, the way round for the last one.
        double enter = run.departs[stop];
        for (const auto& piece : data.legs[stop].pieces) {
            const auto track = MeasuredFor(piece, enter);
            for (const auto& span : blocksOfSegment_[piece.segment]) {
                if (const auto on = OverBlock(track, span)) {
                    spans.push_back({span.block, on->first, on->second});
                }
            }
            enter += piece.minutes;
        }
    }
    return spans;
}

// How late a train leaving a stop at `depart` must wait until the blocks its
// leg's pieces cross are clear of the trains placed before it.
std::optional<double> Timetable::WaitsFor(const std::vector<Piece>& pieces,
                                          double depart) const {
    std::optional<double> need;
    double enter = depart;
    for (const auto& piece : pieces) {
        const auto track = MeasuredFor(piece, enter);
        for (const auto& span : blocksOfSegment_[piece.segment]) {
            if (const auto on = OverBlock(track, span)) {
                for (const auto& [heldAt, heldEnd] : held_[span.block]) {
                    if (heldAt >= on->second) {
                        break;  // The held intervals are sorted by start.
                    }
                    if (heldEnd <= on->first) {
                        continue;
                    }
                    const auto until = heldEnd + kHoldWaitMinutes;
                    if (!need || *need < until) {
                        need = until;
                    }
                }
            }
        }
        enter += piece.minutes;
    }
    return need;
}

// How late a train must arrive at a stop to stand there without holding a block
// another train holds: the blocks that reach where its doors open.
std::optional<double> Timetable::WaitsAt(std::uint32_t line, std::size_t stop,
                                         double at) const {
    const auto& data = lines_[line];
    const auto& place = data.stops[stop];
    const auto& move = data.cycle[place.move];
    const auto mm = move.forward ? place.atMm : lengthMm_[move.segment] - place.atMm;
    const auto leaves = at + DwellOf(place);
    std::optional<double> need;
    for (const auto& span : blocksOfSegment_[move.segment]) {
        if (span.fromMm > mm || mm > span.toMm) {
            continue;  // The block does not reach where the train stands.
        }
        for (const auto& [heldAt, heldEnd] : held_[span.block]) {
            if (heldAt >= leaves) {
                break;
            }
            if (heldEnd <= at) {
                continue;
            }
            const auto until = heldEnd + kHoldWaitMinutes;
            if (!need || *need < until) {
                need = until;
            }
        }
    }
    return need;
}

// A run ends back at its cycle's first stop, which is where the same train's
// next run of the day starts; the day's last run of a train just ends there.
double Timetable::RunEnd(std::uint32_t line, std::uint32_t run) const {
    const auto& data = lines_[line];
    for (std::size_t next = run + 1; next != data.runs.size(); ++next) {
        if (data.runs[next].train == data.runs[run].train) {
            return data.runs[next].arrives.front();
        }
    }
    return data.runs[run].departs.back() + data.legs.back().minutes;
}

// Where the train of a run is `into` minutes after it started.
Timetable::Position Timetable::PositionInto(std::uint32_t line, std::uint32_t run,
                                           double into) const {
    const auto& data = lines_[line];
    const auto& current = data.runs[run];
    if (into <= current.arrives.front()) {
        return {data.stops[0].move, static_cast<double>(data.stops[0].atMm)};
    }
    for (std::size_t stop = 0; stop != current.arrives.size(); ++stop) {
        if (into <= current.departs[stop]) {
            return {data.stops[stop].move, static_cast<double>(data.stops[stop].atMm)};
        }
        const auto& leg = data.legs[stop];
        if (into >= current.departs[stop] + leg.minutes) {
            continue;  // The train is over this stretch already.
        }
        double enter = current.departs[stop];
        for (const auto& piece : leg.pieces) {
            if (into <= enter + piece.minutes) {
                if (piece.minutes <= 0.0) {
                    return {piece.move, static_cast<double>(piece.toMm)};
                }
                const auto along = static_cast<double>(piece.toMm) -
                                   static_cast<double>(piece.fromMm);
                const auto mm = static_cast<double>(piece.fromMm) +
                                along * (into - enter) / piece.minutes;
                return {piece.move, mm};
            }
            enter += piece.minutes;
        }
    }
    return {data.stops[0].move, static_cast<double>(data.stops[0].atMm)};  // At the run's end.
}

std::vector<Timetable::BlockSpan> Timetable::Occupied(std::uint32_t line,
                                                      std::uint32_t run) const {
    return SpansOf(line, RunsOf(line).at(run));
}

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
