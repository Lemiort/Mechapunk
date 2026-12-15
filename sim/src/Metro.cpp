#include "mechapunk/sim/Metro.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Timetable.hpp"

namespace mechapunk::sim {

namespace {
constexpr double kDay = static_cast<double>(kMinutesPerDay);

// How far a standing train's doors are open, since minutes after it stopped
// and until minutes before it leaves.
double DoorsOpen(double since, double until) {
    return std::clamp(std::min(since, until) / kDoorMinutes, 0.0, 1.0);
}
}  // namespace

Metro::Metro(const City& city)
    : rowLine_(city.stations.size()),
      columnLine_(city.stations.size()) {
    timetable_ = std::make_shared<const Timetable>(city.guideway, city.lines);
    const Guideway& guideway = city.guideway;
    frames_.resize(city.lines.size());
    linesAt_.resize(city.stations.size());
    indexAt_.resize(city.stations.size());
    for (std::uint32_t number = 0; number < city.lines.size(); ++number) {
        const TransitLine& saved = city.lines[number];
        const bool row = saved.level == 0;
        const LineAxis axis = row ? LineAxis::Row : LineAxis::Column;
        MetroLine line{.axis = axis, .stations = saved.stations};
        // Meters along the street from the first station; straight lines only
        // until a town lays track round corners (step N7c).
        const CityNode& first = city.nodes.at(city.stations.at(saved.stations.front()).node.value);
        const auto along = [&](std::uint32_t station) {
            const CityNode& node = city.nodes.at(city.stations.at(station).node.value);
            return static_cast<double>(row ? node.x : node.z);
        };
        const double origin = along(saved.stations.front());
        for (const std::uint32_t station : saved.stations) {
            line.meters.push_back(along(station) - origin);
        }
        // The profile's stops in cycle order: a station's first stop is on
        // the up track, its second on the way down.
        const Timetable::Profile& profile = timetable_->ProfileOf(number);
        const std::size_t count = saved.stations.size();
        line.upArrives.assign(count, 0.0);
        line.upDeparts.assign(count, 0.0);
        line.downArrives.assign(count, 0.0);
        line.downDeparts.assign(count, 0.0);
        std::vector<bool> seen(count, false);
        for (std::size_t stop = 0; stop < saved.stops.size(); ++stop) {
            if (saved.stops[stop].platform == kNoPlatform) {
                continue;
            }
            const std::uint32_t station = guideway.platforms.at(saved.stops[stop].platform).station;
            const auto index = static_cast<std::size_t>(
                std::ranges::find(saved.stations, station) - saved.stations.begin());
            if (index >= count) {
                continue;
            }
            auto& arrives = seen[index] ? line.downArrives : line.upArrives;
            auto& departs = seen[index] ? line.downDeparts : line.upDeparts;
            arrives[index] = profile.stops[stop].arrives;
            departs[index] = profile.stops[stop].departs;
            seen[index] = true;
        }
        line.roundTripMinutes = profile.roundTripMinutes;
        line.trains = profile.trains;
        line.headwayMinutes = profile.headwayMinutes;
        for (std::uint32_t index = 0; index < line.stations.size(); ++index) {
            const std::uint32_t station = line.stations[index];
            (axis == LineAxis::Row ? rowLine_ : columnLine_).at(station) = number;
            linesAt_.at(station).push_back(number);
            indexAt_.at(station).push_back(index);
        }
        // Where each move of the cycle lies along the street and across it.
        const double streetMm = (row ? static_cast<double>(first.z) : static_cast<double>(first.x)) * 1000.0;
        for (const TrackMove move : saved.cycle) {
            const TrackSegment& segment = guideway.segments.at(move.segment);
            const TrackPoint& a = guideway.nodes.at((move.forward ? segment.from : segment.to).node);
            const TrackPoint& b = guideway.nodes.at((move.forward ? segment.to : segment.from).node);
            const auto meters = [&](const TrackPoint& point) {
                return (static_cast<double>(row ? point.x : point.z) / 1000.0) - origin;
            };
            // Up tracks lie at the right of the street's up direction: z + for
            // a row, x - for a column (side -1), the down tracks across it.
            const auto side = [&](const TrackPoint& point) {
                const double across = static_cast<double>(row ? point.z : point.x) - streetMm;
                return std::clamp((row ? -across : across) / static_cast<double>(kTrackOffsetMm), -1.0, 1.0);
            };
            frames_[number].push_back({.from = meters(a), .to = meters(b), .sideFrom = side(a),
                                       .sideTo = side(b),
                                       .lengthMm = static_cast<double>(segment.lengthMm)});
        }
        // The way each train takes out of its depot, as move lengths.
        depotWays_.emplace_back();
        for (const auto& way : saved.fromDepot) {
            std::vector<double> lengths;
            for (const TrackMove& move : way) {
                lengths.push_back(static_cast<double>(guideway.segments.at(move.segment).lengthMm));
            }
            depotWays_.back().push_back(std::move(lengths));
        }
        lines_.push_back(std::move(line));
    }
}

std::optional<std::uint32_t> Metro::LineOf(std::uint32_t station, LineAxis axis) const {
    if (station >= rowLine_.size()) {
        return std::nullopt;
    }
    return axis == LineAxis::Row ? rowLine_[station] : columnLine_[station];
}

std::optional<std::size_t> Metro::IndexOn(std::uint32_t line, std::uint32_t station) const {
    if (line >= lines_.size()) {
        return std::nullopt;
    }
    if (station >= linesAt_.size()) {
        return std::nullopt;
    }
    const auto& lines = linesAt_[station];
    for (std::size_t at = 0; at < lines.size(); ++at) {
        if (lines[at] == line) {
            return indexAt_[station][at];
        }
    }
    return std::nullopt;
}

std::optional<std::uint32_t> Metro::Crossing(std::uint32_t rowLine,
                                             std::uint32_t columnLine) const {
    if (rowLine >= lines_.size() || columnLine >= lines_.size()) {
        return std::nullopt;
    }
    for (const std::uint32_t station : lines_[rowLine].stations) {
        if (columnLine_.at(station) == columnLine) {
            return station;
        }
    }
    return std::nullopt;
}

std::optional<Leg> Metro::Ride(std::uint32_t line, std::uint32_t fromStation,
                               std::uint32_t toStation, double readyAt) const {
    const auto from = IndexOn(line, fromStation);
    const auto to = IndexOn(line, toStation);
    if (!from || !to || *from == *to) {
        return std::nullopt;
    }
    const auto boarding = timetable_->Ride(line, fromStation, toStation, readyAt);
    if (!boarding) {
        return std::nullopt;
    }
    const auto& run = timetable_->RunsOf(line).at(boarding->run);
    return Leg{.line = line,
               .direction = *to > *from ? Direction::Up : Direction::Down,
               .fromStation = fromStation,
               .toStation = toStation,
               .departs = boarding->fromDeparts,
               .arrives = boarding->toArrives,
               .train = boarding->train,
               .run = boarding->run,
               .roundTripStart = static_cast<double>(boarding->dayStart) + run.arrives.front(),
               .fromStop = boarding->fromStop,
               .toStop = boarding->toStop};
}

std::vector<Leg> Metro::Route(std::uint32_t fromStation, std::uint32_t toStation,
                              double readyAt) const {
    std::vector<Leg> best;
    const auto consider = [&](std::vector<Leg> legs) {
        if (!legs.empty() && (best.empty() || legs.back().arrives < best.back().arrives)) {
            best = std::move(legs);
        }
    };
    const auto serves = [&](std::uint32_t line, std::uint32_t station) {
        return IndexOn(line, station).has_value();
    };
    if (fromStation >= linesAt_.size() || toStation >= linesAt_.size()) {
        return best;
    }
    for (const std::uint32_t first : linesAt_[fromStation]) {
        if (serves(first, toStation)) {
            if (auto leg = Ride(first, fromStation, toStation, readyAt)) {
                consider({*leg});
            }
            continue;
        }
        // Change at a station both this line and one through the destination
        // serve; the earliest arrival wins, the lower line number on a tie.
        for (const std::uint32_t via : lines_[first].stations) {
            if (via == fromStation || via == toStation) {
                continue;
            }
            for (const std::uint32_t second : linesAt_[via]) {
                if (second == first || !serves(second, toStation)) {
                    continue;
                }
                const auto one = Ride(first, fromStation, via, readyAt);
                if (!one) {
                    continue;
                }
                if (const auto two = Ride(second, via, toStation, one->arrives + kTransferMinutes)) {
                    consider({*one, *two});
                }
            }
        }
    }
    return best;
}

// The run of a line's service day: the timetable keeps them sorted by the minute
// they start, so a run index is a place in that list and carries the train the
// day assigned to it.
std::uint32_t Metro::TrainOfRun(std::uint32_t line, std::uint32_t run) const {
    if (line >= lines_.size()) {
        return 0;
    }
    const std::vector<Timetable::Run>& runs = timetable_->RunsOf(line);
    return run < runs.size() ? runs[run].train : 0;
}

std::size_t Metro::RunCount(std::uint32_t line) const {
    return line < lines_.size() ? timetable_->RunsOf(line).size() : 0;
}

std::int64_t Metro::ServiceDayOf(std::uint32_t line, std::uint32_t run, std::uint32_t stop,
                                double time) const {
    constexpr double kDay = 1440.0;
    if (line >= lines_.size()) {
        return static_cast<std::int64_t>(std::floor(time / kDay));
    }
    const std::vector<Timetable::Run>& runs = timetable_->RunsOf(line);
    if (run >= runs.size() || stop >= runs[run].departs.size()) {
        return static_cast<std::int64_t>(std::floor(time / kDay));
    }
    return std::llround((time - runs[run].departs[stop]) / kDay);
}

TrainState Metro::TrainAt(std::uint32_t line, std::uint32_t train, double time) const {
    TrainState state{.line = line, .train = train};  // In the depot.
    if (line >= lines_.size()) {
        return state;
    }
    const Timetable& table = *timetable_;
    const auto& frames = frames_[line];
    const auto run = table.TrainRunAt(line, train, time);
    // A moment before a day's first run starts the train is still leaving its
    // depot, not standing at the platform: the run counts from its start.
    const auto firstOfDay = [&](std::uint32_t index) {
        const auto& all = table.RunsOf(line);
        return std::ranges::none_of(all.begin(), all.begin() + index,
                                    [&](const Timetable::Run& other) { return other.train == train; });
    };
    if (run && run->at && (time >= run->starts || !firstOfDay(run->run))) {
        state.phase = TrainState::Phase::Running;
        state.move = run->at->move;
        state.alongMm = run->at->alongMm;
        const auto& frame = frames.at(run->at->move);
        const double fraction = frame.lengthMm > 0.0 ? run->at->alongMm / frame.lengthMm : 0.0;
        state.meters = frame.from + ((frame.to - frame.from) * fraction);
        state.side = frame.sideFrom + ((frame.sideTo - frame.sideFrom) * fraction);
        state.towardEnd = frame.to >= frame.from;
        state.cab = state.towardEnd ? 1.0 : -1.0;
        if (run->standing) {
            const std::size_t stop = *run->standing;
            const auto& timing = table.RunsOf(line).at(run->run);
            if (table.StopsOf(line)[stop].platform != kNoPlatform) {
                state.doors = DoorsOpen(run->into - timing.arrives[stop], timing.departs[stop] - run->into);
            } else {
                // A reversal: the driver walks to the other cab, and the train
                // crosses over to the other track in the second half.
                const double outward = state.towardEnd ? 1.0 : -1.0;
                const double since = run->into - timing.arrives[stop];
                const double half = kReverseMinutes * 0.5;
                const double cross = since < half ? 0.0 : std::min(1.0, (since - half) / half);
                const auto& onward = frames[(table.StopsOf(line)[stop].move + 1) % frames.size()];
                state.meters += (onward.to - state.meters) * cross;
                state.side += (onward.sideTo - state.side) * cross;
                state.towardEnd = since < half ? outward > 0.0 : outward < 0.0;
                // Into the tail and braking, at rest while the driver walks
                // through, then out from rest up to line speed: each run
                // takes 2 D / v, so its speed meets the line's at the node.
                const double brake = std::min(2.0 * kTurnInMeters / kTrainMetersPerMinute, kReverseMinutes * 0.25);
                const double walk = std::clamp((since - brake) / (kReverseMinutes - (2.0 * brake)), 0.0, 1.0);
                const double out = since - (kReverseMinutes - brake);
                if (out < 0.0) {
                    const double left = 1.0 - std::min(since / brake, 1.0);
                    state.tailMm = kTurnInMeters * 1000.0 * (1.0 - (left * left));
                    state.cabAhead = 1.0 - (2.0 * walk);
                } else {
                    const double gone = std::min(out / brake, 1.0);
                    state.tailMm = kTurnInMeters * 1000.0 * (1.0 - (gone * gone));
                    state.turned = true;
                    state.cabAhead = 1.0;
                }
                state.cab = outward * (1.0 - (2.0 * walk));
            }
        }
        return state;
    }
    // Out of its runs: leaving its depot before the day's first run, and at
    // the first platform a last time, doors open, then into the depot.
    const double today = std::floor(time / kDay) * kDay;
    const auto& runs = table.RunsOf(line);
    for (const double day : {today - kDay, today}) {
        std::optional<std::uint32_t> firstRun;
        std::optional<std::uint32_t> lastRun;
        for (std::uint32_t index = 0; index < runs.size(); ++index) {
            if (runs[index].train == train) {
                firstRun = firstRun ? firstRun : std::optional{index};
                lastRun = index;
            }
        }
        if (!firstRun) {
            continue;
        }
        const double first = day + runs[*firstRun].arrives.front();
        const double leaves = first - kDepotMinutes;
        const double back = day + table.RunEndMinute(line, *lastRun);
        const double home = back + kDwellMinutes;
        if (time < leaves || time >= home + kDepotMinutes) {
            continue;
        }
        if (time < first) {
            state.phase = TrainState::Phase::LeavingDepot;
            state.progress = (time - leaves) / kDepotMinutes;
            state.cab = 1.0;
            PlaceOnDepotWay(state, state.progress, false);
        } else if (time >= home) {
            state.phase = TrainState::Phase::EnteringDepot;
            state.progress = (time - home) / kDepotMinutes;
            state.cab = -1.0;
            PlaceOnDepotWay(state, state.progress, true);
        } else if (time >= back) {
            state.phase = TrainState::Phase::Running;
            state.meters = 0.0;
            state.side = -1.0;
            state.towardEnd = true;
            state.cab = 1.0;
            state.doors = DoorsOpen(time - back, home - time);
        } else {
            continue;
        }
        return state;
    }
    PlaceOnDepotWay(state, 0.0, false);  // Standing in the shed.
    return state;
}

void Metro::PlaceOnDepotWay(TrainState& state, double progress, bool backward) const {
    if (state.line >= depotWays_.size() || depotWays_[state.line].empty()) {
        return;  // No depot track: the view draws the old way.
    }
    const auto& ways = depotWays_[state.line];
    const auto& way = ways[std::min<std::size_t>(state.train, ways.size() - 1)];
    double total = 0.0;
    for (const double length : way) {
        total += length;
    }
    // From the middle of its siding to the first platform.
    const double start = way.empty() ? 0.0 : way.front() * 0.5;
    const double t = std::clamp(progress, 0.0, 1.0);
    double distance = start + ((total - start) * (backward ? 1.0 - t : t));
    state.onDepotWay = true;
    state.depotBackward = backward;
    for (std::uint32_t move = 0; move < way.size(); ++move) {
        if (distance <= way[move] || move + 1 == way.size()) {
            state.move = move;
            state.alongMm = std::min(distance, way[move]);
            return;
        }
        distance -= way[move];
    }
}

std::vector<TrainState> Metro::TrainsAt(double time) const {
    std::vector<TrainState> trains;
    for (std::uint32_t line = 0; line < lines_.size(); ++line) {
        for (std::uint32_t train = 0; train < lines_[line].trains; ++train) {
            trains.push_back(TrainAt(line, train, time));
        }
    }
    return trains;
}

std::optional<double> Metro::NextStopAt(std::uint32_t line, std::uint32_t train,
                                       double after) const {
    return timetable_->NextStopAt(line, train, after);
}

std::optional<DriverRun> Metro::PlanDriverRun(std::uint32_t line, std::uint32_t train,
                                              double readyAt, double handoverAt,
                                              double latestOff) const {
    if (line >= lines_.size() || lines_[line].stations.size() < 2 || train >= lines_[line].trains) {
        return std::nullopt;
    }
    return timetable_->PlanDriverRun(line, train, readyAt, handoverAt, latestOff);
}

bool IsDepot(const Building& building) noexcept {
    return !building.rooms.empty() &&
           std::ranges::all_of(building.rooms,
                               [](const Room& room) { return room.kind == RoomKind::CrewRoom; });
}

bool OnLineStreet(const City& city, std::uint32_t line, NodeId node) {
    if (line >= city.lines.size()) {
        return false;
    }
    const Guideway& guideway = city.guideway;
    const CityNode& at = city.nodes.at(node.value);
    const double px = static_cast<double>(at.x) * 1000.0;
    const double pz = static_cast<double>(at.z) * 1000.0;
    // On the street an end station's track runs along, either way past it -
    // where its tail runs out and a depot stands (a straight grid line's whole
    // row or column).
    const TransitLine& saved = city.lines[line];
    for (const std::uint32_t station : {saved.stations.front(), saved.stations.back()}) {
        const CityNode& end = city.nodes.at(city.stations.at(station).node.value);
        // The street's axis there: the way the line's track leaves the station.
        for (const TrackMove& step : saved.cycle) {
            const TrackSegment& segment = guideway.segments.at(step.segment);
            const TrackPoint& a = guideway.nodes.at(segment.from.node);
            const TrackPoint& b = guideway.nodes.at(segment.to.node);
            const bool fromHere = std::hypot(a.x - (end.x * 1000.0), a.z - (end.z * 1000.0)) <=
                                  static_cast<double>(kTrackOffsetMm) + 100.0;
            if (!fromHere || segment.metersPerMinute == kCurveMetersPerMinute) {
                continue;
            }
            const bool alongX = std::abs(b.x - a.x) > std::abs(b.z - a.z);
            if (alongX ? at.z == end.z : at.x == end.x) {
                return true;
            }
            break;
        }
    }
    // Beside a straight piece of the cycle, within its track's offset and 2 m;
    // at a turn, the corner the curve rounds.
    constexpr double kBesideMm = static_cast<double>(kTrackOffsetMm) + 2000.0;
    constexpr double kCornerMm = static_cast<double>(kCurveRadiusMm + kTrackOffsetMm) + 2000.0;
    for (const TrackMove& move : city.lines[line].cycle) {
        const TrackSegment& segment = guideway.segments.at(move.segment);
        const TrackPoint& a = guideway.nodes.at(segment.from.node);
        const TrackPoint& b = guideway.nodes.at(segment.to.node);
        if (segment.metersPerMinute == kCurveMetersPerMinute) {
            if (std::hypot(px - a.x, pz - a.z) <= kCornerMm && std::hypot(px - b.x, pz - b.z) <= kCornerMm) {
                return true;
            }
            continue;
        }
        const double dx = static_cast<double>(b.x) - a.x;
        const double dz = static_cast<double>(b.z) - a.z;
        const double length = std::hypot(dx, dz);
        if (length <= 0.0) {
            continue;
        }
        const double t = (((px - a.x) * dx) + ((pz - a.z) * dz)) / (length * length);
        const double slack = kBesideMm / length;
        if (t >= -slack && t <= 1.0 + slack &&
            std::abs(((px - a.x) * dz) - ((pz - a.z) * dx)) / length <= kBesideMm) {
            return true;
        }
    }
    return false;
}

std::vector<EntityId> LineDepots(const City& city, const Metro& metro) {
    // Each line's own depot, as saved; none when the building is gone.
    std::vector<EntityId> depots(metro.Lines().size());
    for (std::size_t line = 0; line != depots.size() && line != city.lines.size(); ++line) {
        const EntityId depot = city.lines[line].depot;
        if (const Building* building = depot.IsValid() ? city.FindBuilding(depot) : nullptr;
            building != nullptr && IsDepot(*building)) {
            depots[line] = depot;
        }
    }
    return depots;
}

}  // namespace mechapunk::sim
