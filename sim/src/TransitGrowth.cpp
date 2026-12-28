// World::ReviewTransit: a growing town plans its metro every night by the
// travel time it saves its commuters (NetworkPlan.hpp): a new straight line
// along a street, or stations straight on from a line's end, whatever saves the
// most minutes for the credits it costs. City Hall pays for each station and
// each block of track and builds nothing it cannot pay for. Stations opened by
// the rule of earlier versions that still wait for track are joined first
// (PlanConnection: from the end of the line nearest by street, round its
// corners, or as a new line from the nearest station).

#include <algorithm>
#include <map>
#include <cstdio>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/NetworkPlan.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

void World::ReviewTransit() {
    const MetroSettings& settings = state_.settings.metro;
    if (settings.minBuildings == 0 && state_.settings.city.plannedMetro == 0) {
        return;
    }
    City& city = state_.city;
    // Stations an earlier night could not join to a line wait for track first.
    bool laid = false;
    for (std::uint32_t station = 0; station < city.stations.size(); ++station) {
        laid = ConnectStation(station) || laid;
    }
    // Nothing before the town has the buildings for it.
    if (BuildingsButCivic(city) < static_cast<std::size_t>(settings.minBuildings)) {
        if (laid) {
            RefreshTransit();
        }
        return;
    }
    // The night's commutes: robots by where they live and where they work.
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> counted;
    for (const Robot& robot : state_.robots) {
        const auto home = rooms_.Find(robot.apartment);
        const auto work = rooms_.Find(robot.workspace);
        if (home && work && home->building->entrance != work->building->entrance) {
            ++counted[{home->building->entrance.value, work->building->entrance.value}];
        }
    }
    std::vector<Commute> commutes;
    for (const auto& [pair, robots] : counted) {
        commutes.push_back({.home = NodeId{pair.first}, .work = NodeId{pair.second}, .robots = robots});
    }
    const auto step = PlanNetwork(city, commutes, settings);
    if (step && BuildNetworkStep(*step)) {
        laid = true;
    }
    if (laid) {
        RefreshTransit();
    }
}

void World::RefreshTransit() {
    metro_ = Metro(state_.city);
    // Lengthening a line shortens the day's run count: a ride saved against the
    // old timetable can name a run the new one does not. Point it at the last run
    // and free it of its place; its minutes stay, so walks and records are unchanged.
    for (Robot& robot : state_.robots) {
        for (RouteStep& step : robot.route) {
            if (step.kind != StepKind::Ride || step.line >= state_.city.lines.size()) {
                continue;
            }
            const std::size_t runs = metro_.RunCount(step.line);
            if (runs > 0 && step.run >= runs) {
                step.run = runs - 1;
                step.place = kMaxPlacesPerCar;  // No place held: the robot stands.
            }
        }
    }
    nearestStation_.clear();
    metersToStation_.clear();
    venueEnds_.clear();  // They say how far their station is. REQ-276
    IndexStations();
    ++cityVersion_;
}

bool World::BuildNetworkStep(const NetworkStep& step) {
    City& city = state_.city;
    // City Hall pays the supply market, as it does for public works, or builds nothing.
    Organization* hall = MutableOrganization(cityHall_);
    if (hall == nullptr || hall->credits < step.cost) {
        return false;
    }
    hall->credits -= step.cost;
    hall->today.supplies += step.cost;
    state_.economy.supplyMarket += step.cost;
    state_.today.supplies += step.cost;
    state_.today.publicSpending += step.cost;
    // A station at every stop that has none.
    std::vector<std::uint32_t> stations;
    for (const NodeId node : step.stops) {
        const auto found = std::ranges::find_if(city.stations, [&](const Station& station) { return station.node == node; });
        if (found != city.stations.end()) {
            stations.push_back(static_cast<std::uint32_t>(found - city.stations.begin()));
            continue;
        }
        const auto index = static_cast<std::uint32_t>(city.stations.size());
        city.stations.push_back({.node = node, .name = city_build::StationName(index)});
        Emit({.tick = state_.tick, .kind = EventKind::StationOpened, .credits = static_cast<std::int64_t>(index)});
        stations.push_back(index);
    }
    // The track, stop by stop along the path.
    const auto stretch = [&](NodeId from, NodeId to) {
        const auto a = std::ranges::find(step.path, from);
        const auto b = std::ranges::find(step.path, to);
        return std::vector<NodeId>(a, b + 1);
    };
    if (step.extend) {
        TakeUpDepotTrack(city, step.line);
        NodeId from = step.path.front();
        for (std::size_t index = 0; index != step.stops.size(); ++index) {
            ExtendLine(city, step.line, step.atEnd, stretch(from, step.stops[index]), stations[index]);
            from = step.stops[index];
        }
        LayDepotTrack(city, step.line);
        return true;
    }
    const std::uint32_t line = OpenLine(city, stretch(step.stops[0], step.stops[1]), stations[0], stations[1]);
    for (std::size_t index = 2; index < step.stops.size(); ++index) {
        ExtendLine(city, line, true, stretch(step.stops[index - 1], step.stops[index]), stations[index]);
    }
    return true;
}

namespace {
// Whether a path that may share track does so only where it can: every block
// with track along it carries another line's straight track (no tail, stub or
// curve), and each shared stretch is joined and left on a turn.
bool MayShare(const City& city, const std::vector<NodeId>& path, std::optional<std::uint32_t> self,
              const std::vector<std::uint32_t>& ignore) {
    const std::vector<bool> shared = SharedBlocks(city, path, self);
    const std::vector<bool> carries = BlocksWithTrack(city, ignore);
    for (std::size_t block = 0; block + 1 < path.size(); ++block) {
        for (std::size_t edge = 0; edge != city.edges.size(); ++edge) {
            const CityEdge& street = city.edges[edge];
            if (((street.from == path[block] && street.to == path[block + 1]) ||
                 (street.to == path[block] && street.from == path[block + 1])) &&
                carries[edge] && !shared[block]) {
                return false;
            }
        }
    }
    return ShareablePath(city, path, shared);
}
}  // namespace

// Which node the line's track comes into `station` from, so an extension runs
// straight on away from it: the far end of a street edge at the station that
// carries a straight of the line's own cycle (not of `tail`, its turn there).
// The straight may run past several street blocks - its ends, not its
// midpoint, decide whether it arrives (task AA1).
// REQ-190
NodeId ArrivesFrom(const City& city, std::uint32_t line, std::uint32_t station,
                   const std::vector<std::uint32_t>& tail) {
    const NodeId end = city.stations[station].node;
    const CityNode& at = city.nodes[end.value];
    const Guideway& guideway = city.guideway;
    for (const CityEdge& street : city.edges) {
        if (street.from != end && street.to != end) {
            continue;
        }
        const NodeId other = street.from == end ? street.to : street.from;
        const CityNode& far = city.nodes[other.value];
        const double dx = (far.x - at.x) * 1000.0;
        const double dz = (far.z - at.z) * 1000.0;
        const double length = std::hypot(dx, dz);
        for (const TrackMove& move : city.lines[line].cycle) {
            const TrackSegment& piece = guideway.segments[move.segment];
            if (piece.metersPerMinute == kCurveMetersPerMinute || std::ranges::contains(tail, move.segment)) {
                continue;
            }
            const TrackPoint& a = guideway.nodes[piece.from.node];
            const TrackPoint& b = guideway.nodes[piece.to.node];
            const double mx = ((a.x + b.x) * 0.5) - (at.x * 1000.0);
            const double mz = ((a.z + b.z) * 0.5) - (at.z * 1000.0);
            const double across = std::abs((mx * dz) - (mz * dx)) / length;
            // The segment's span on the street axis, from the station toward
            // `other`: it arrives when the span reaches the station and runs
            // on toward `other`, however many blocks it spans.
            const double aAlong = (((a.x - at.x * 1000.0) * dx) + ((a.z - at.z * 1000.0) * dz)) / length;
            const double bAlong = (((b.x - at.x * 1000.0) * dx) + ((b.z - at.z * 1000.0) * dz)) / length;
            const double lo = std::min(aAlong, bAlong);
            const double hi = std::max(aAlong, bAlong);
            if (hi > 0.0 && lo < length && across <= kTrackOffsetMm + 100.0) {
                return other;
            }
        }
    }
    return NodeId{UINT32_MAX};
}

std::optional<TrackConnection> PlanConnection(const City& city, std::uint32_t station) {
    const auto serves = [&](std::uint32_t index) {
        return std::ranges::any_of(city.lines, [&](const TransitLine& line) {
            return std::ranges::contains(line.stations, index);
        });
    };
    if (serves(station)) {
        return std::nullopt;
    }
    const NodeId node = city.stations[station].node;
    // Street meters along a path (streets are straight between nodes).
    const auto meters = [&](const std::vector<NodeId>& path) {
        std::int64_t total = 0;
        for (std::size_t index = 1; index < path.size(); ++index) {
            const CityNode& a = city.nodes[path[index - 1].value];
            const CityNode& b = city.nodes[path[index].value];
            total += std::abs(static_cast<std::int64_t>(a.x) - b.x) + std::abs(static_cast<std::int64_t>(a.z) - b.z);
        }
        return total;
    };
    // On from the end of a line, nearest by street: lines in order, each line's
    // last end before its first; track keeps off blocks of its own level.
    std::optional<TrackConnection> best;
    std::int64_t bestMeters = 0;
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        const TransitLine& each = city.lines[line];
        for (const bool atEnd : {true, false}) {
            const std::uint32_t end = atEnd ? each.stations.back() : each.stations.front();
            const NodeId before = ArrivesFrom(city, line, end, TailSegments(city, line, atEnd));
            // The line's own tail at that end is taken up when it is laid
            // on, so it is no obstacle; the new tail beyond the station must
            // find its blocks free.
            const std::vector<std::uint32_t> tail = TailSegments(city, line, atEnd);
            // Along free streets first; then sharing another line's track,
            // where that is the shorter way (task N, step N7d).
            for (const bool share : {false, true}) {
                auto path = PlanTrackPath(city, city.stations[end].node, before, node, share, tail);
                if (path.size() >= 2 && TailFits(city, path.back(), path[path.size() - 2], tail) &&
                    (!share || MayShare(city, path, line, tail)) && (!best || meters(path) < bestMeters)) {
                    bestMeters = meters(path);
                    best = TrackConnection{.extend = true, .line = line, .atEnd = atEnd, .path = std::move(path)};
                }
            }
        }
    }
    if (best) {
        return best;
    }
    // A new line from the nearest other station by street; the first two
    // stations of a town open a line between them.
    for (std::uint32_t other = 0; other < city.stations.size(); ++other) {
        if (other == station) {
            continue;
        }
        for (const bool share : {false, true}) {
            auto path = PlanTrackPath(city, city.stations[other].node, NodeId{UINT32_MAX}, node, share);
            // Both of the new line's tails must find their blocks free.
            if (path.size() >= 2 && TailFits(city, path.back(), path[path.size() - 2]) &&
                TailFits(city, path.front(), path[1]) &&
                (!share || MayShare(city, path, std::nullopt, {})) && (!best || meters(path) < bestMeters)) {
                bestMeters = meters(path);
                best = TrackConnection{.extend = false, .from = other, .path = std::move(path)};
            }
        }
    }
    return best;  // Nothing when there is no way there yet.
}

// REQ-074
bool World::ConnectStation(std::uint32_t station) {
    City& city = state_.city;
    const auto plan = PlanConnection(city, station);
    if (!plan) {
        return false;  // Joined already, or no way there yet: the next night tries again.
    }
    // City Hall pays for every block it lays, or lays nothing.
    Organization* hall = MutableOrganization(cityHall_);
    const std::int64_t cost = state_.settings.metro.trackCostPerBlock *
                              static_cast<std::int64_t>(plan->path.size() - 1);
    if (hall == nullptr || hall->credits < cost) {
        return false;
    }
    hall->credits -= cost;
    hall->today.supplies += cost;
    state_.economy.supplyMarket += cost;
    state_.today.supplies += cost;
    state_.today.publicSpending += cost;
    if (plan->extend) {
        // The depot track joins the line's ends; it is laid again around the
        // new ones, with a siding for every train the longer line runs.
        TakeUpDepotTrack(city, plan->line);
        ExtendLine(city, plan->line, plan->atEnd, plan->path, station);
        LayDepotTrack(city, plan->line);
    } else {
        OpenLine(city, plan->path, plan->from, station);
    }
    return true;
}

}  // namespace mechapunk::sim
