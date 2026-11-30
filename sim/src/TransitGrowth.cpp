// World::ReviewTransit: a growing town opens metro stations where buildings
// stand out of reach of every station. A line needs two stations, so a town
// with none opens two at once; later ones are opened one at a time, anywhere,
// and joined by track laid along the streets (task N, step N7c): from the end
// of the line nearest by street, round its corners, or as a new line from the
// nearest station when no line can reach. City Hall pays for each station and
// for each block of track; it opens and lays nothing it cannot pay for, and a
// station it could not join yet waits for the next night.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>
#include <vector>

#include "CityInternal.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

void World::ReviewTransit() {
    const MetroSettings& settings = state_.settings.metro;
    if (settings.minBuildings == 0) {
        return;
    }
    City& city = state_.city;
    // Stations an earlier night could not join to a line wait for track first.
    bool laid = false;
    for (std::uint32_t station = 0; station < city.stations.size(); ++station) {
        laid = ConnectStation(station) || laid;
    }
    const std::int64_t reach = settings.stationReachMeters;
    const auto near = [&](NodeId first, NodeId second) {
        const CityNode& a = city.nodes[first.value];
        const CityNode& b = city.nodes[second.value];
        const std::int64_t dx = a.x - b.x;
        const std::int64_t dz = a.z - b.z;
        return (dx * dx) + (dz * dz) <= reach * reach;
    };
    // The buildings that stand (not the ones going up) out of reach of every station.
    std::vector<NodeId> stations;
    for (const Station& station : city.stations) {
        stations.push_back(station.node);
    }
    std::vector<NodeId> uncovered;
    for (const Building& building : city.buildings) {
        if (IsUnderConstruction(state_.projects, building.id)) {
            continue;
        }
        if (std::ranges::none_of(stations, [&](NodeId station) {
                return near(building.entrance, station);
            })) {
            uncovered.push_back(building.entrance);
        }
    }
    const auto refresh = [&] {
        metro_ = Metro(city);
        nearestStation_.clear();
        metersToStation_.clear();
        IndexStations();
        ++cityVersion_;
    };
    if (uncovered.size() < static_cast<std::size_t>(settings.minBuildings)) {
        if (laid) {
            refresh();
        }
        return;
    }

    // Stations to open: two for a town with fewer than two, else one.
    const std::size_t wanted = stations.size() < 2 ? 2 - stations.size() : 1;
    std::vector<NodeId> chosen;
    for (std::size_t round = 0; round != wanted; ++round) {
        const bool completesLine = stations.size() + chosen.size() == 1;
        std::vector<NodeId> all = stations;
        all.insert(all.end(), chosen.begin(), chosen.end());
        // A station stands on straight track only: never where a line turns.
        const auto turnsAt = [&](NodeId node) {
            const CityNode& at = city.nodes[node.value];
            return std::ranges::any_of(city.guideway.segments, [&](const TrackSegment& segment) {
                const TrackPoint& a = city.guideway.nodes[segment.from.node];
                const TrackPoint& b = city.guideway.nodes[segment.to.node];
                const auto near = [&](const TrackPoint& p) {
                    return std::abs(p.x - (at.x * 1000)) <= kCurveRadiusMm + kTrackOffsetMm &&
                           std::abs(p.z - (at.z * 1000)) <= kCurveRadiusMm + kTrackOffsetMm;
                };
                return segment.metersPerMinute == kCurveMetersPerMinute && near(a) && near(b);
            });
        };
        const auto taken = [&](NodeId node) { return std::ranges::contains(all, node) || turnsAt(node); };
        bool found = false;
        NodeId best;
        std::size_t bestScore = 0;
        for (const CityNode& node : city.nodes) {
            if (taken(node.id)) {
                continue;
            }
            const auto score = static_cast<std::size_t>(std::ranges::count_if(
                uncovered, [&](NodeId entrance) { return near(entrance, node.id); }));
            if (!found || score > bestScore) {
                found = true;
                best = node.id;
                bestScore = score;
            }
        }
        // The first station of a line must serve someone; the one that completes
        // a line is opened wherever it serves most, even nobody new.
        if (!found || (bestScore == 0 && !completesLine)) {
            break;
        }
        chosen.push_back(best);
        std::erase_if(uncovered, [&](NodeId entrance) { return near(entrance, best); });
    }
    if (chosen.empty() || (stations.size() + chosen.size() < 2)) {
        if (laid) {
            refresh();
        }
        return;
    }
    // The new stations, and the track that joins each to a line: planned first,
    // so City Hall opens nothing it cannot also join. A station no track can
    // reach yet still opens, and waits for its track.
    const std::size_t firstNew = city.stations.size();
    for (const NodeId node : chosen) {
        city.stations.push_back(
            {.node = node,
             .name = city_build::StationName(static_cast<std::uint32_t>(city.stations.size()))});
    }
    std::int64_t trackCost = 0;
    {
        // Plans against the lines as they will stand: the first of two new
        // stations needs none, the second opens a line to it.
        const auto plan = PlanConnection(city, static_cast<std::uint32_t>(city.stations.size() - 1));
        if (plan) {
            trackCost = state_.settings.metro.trackCostPerBlock * static_cast<std::int64_t>(plan->path.size() - 1);
        }
    }
    // City Hall pays the supply market, as it does for public works.
    Organization* hall = MutableOrganization(cityHall_);
    const std::int64_t cost = settings.stationCost * static_cast<std::int64_t>(chosen.size());
    if (hall == nullptr || hall->credits < cost + trackCost) {
        city.stations.resize(firstNew);
        if (laid) {
            refresh();
        }
        return;
    }
    hall->credits -= cost;
    hall->today.supplies += cost;
    state_.economy.supplyMarket += cost;
    state_.today.supplies += cost;
    state_.today.publicSpending += cost;
    for (std::size_t index = firstNew; index != city.stations.size(); ++index) {
        Emit({.tick = state_.tick, .kind = EventKind::StationOpened,
              .credits = static_cast<std::int64_t>(index)});
    }
    // Each new station joined by track; one it cannot be joined yet waits.
    for (std::size_t index = firstNew; index != city.stations.size(); ++index) {
        ConnectStation(static_cast<std::uint32_t>(index));
    }
    refresh();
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
// The street node a line's track comes into its end station from: the far end
// of the block beside the station that carries a straight of the line's own
// cycle, not of its tail. The line may have turned between its last two
// stations, so the station before is no guide (a path from the end must not
// turn at the station).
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
            const double along = ((mx * dx) + (mz * dz)) / length;
            const double across = std::abs((mx * dz) - (mz * dx)) / length;
            if (along > 0.0 && along < length && across <= kTrackOffsetMm + 100.0) {
                return other;
            }
        }
    }
    return NodeId{UINT32_MAX};
}
}  // namespace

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
