// N7a (task N): where new track runs over the streets. A growing town lays
// track from a line's end along its streets to a new station, or between two
// stations for a new line; this finds the street nodes it runs over. The
// track already laid is read from the guideway: a straight segment of a level
// runs over the street blocks (edges) whose two nodes lie beside it, within
// `kTrackOffsetMm` and 2 m of its line.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <queue>
#include <tuple>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

namespace {

// How far beside a segment's line a street node may lie and still be under it.
constexpr double kBesideMm = static_cast<double>(kTrackOffsetMm) + 2000.0;

// What a turn costs, in meters, so that a straight way wins over a crooked one
// of almost the same length.
constexpr std::uint32_t kTurnMeters = 200;

// The level a segment's deck stands on: the nearest of `kLevelDeckMm`.
std::uint8_t LevelOf(const Guideway& guideway, const TrackSegment& segment) {
    const std::int32_t y = guideway.nodes.at(segment.from.node).y;
    return std::abs(y - kLevelDeckMm[0]) <= std::abs(y - kLevelDeckMm[1]) ? 0 : 1;
}

// Whether a street node lies under a segment: beside its line and within it.
bool Under(const TrackPoint& a, const TrackPoint& b, const CityNode& node) {
    const double ax = a.x, az = a.z;
    const double dx = static_cast<double>(b.x) - ax;
    const double dz = static_cast<double>(b.z) - az;
    const double length2 = (dx * dx) + (dz * dz);
    if (length2 <= 0.0) {
        return false;
    }
    const double px = static_cast<double>(node.x) * 1000.0 - ax;
    const double pz = static_cast<double>(node.z) * 1000.0 - az;
    const double t = ((px * dx) + (pz * dz)) / length2;
    const double length = std::sqrt(length2);
    const double slack = kBesideMm / length;
    if (t < -slack || t > 1.0 + slack) {
        return false;
    }
    const double across = std::abs((px * dz) - (pz * dx)) / length;
    return across <= kBesideMm;
}

// The street blocks (edge indices) that carry track of `level`.
std::vector<bool> BlocksWithTrack(const City& city, std::uint8_t level) {
    std::vector<bool> carries(city.edges.size(), false);
    const Guideway& guideway = city.guideway;
    for (const TrackSegment& segment : guideway.segments) {
        if (LevelOf(guideway, segment) != level) {
            continue;
        }
        const TrackPoint& a = guideway.nodes.at(segment.from.node);
        const TrackPoint& b = guideway.nodes.at(segment.to.node);
        for (std::size_t edge = 0; edge != city.edges.size(); ++edge) {
            if (!carries[edge] && Under(a, b, city.nodes.at(city.edges[edge].from.value)) &&
                Under(a, b, city.nodes.at(city.edges[edge].to.value))) {
                carries[edge] = true;
            }
        }
    }
    return carries;
}

}  // namespace

std::vector<NodeId> PlanTrackPath(const City& city, NodeId from, NodeId before, NodeId to,
                                  std::uint8_t level, bool shareTrack) {
    const std::size_t count = city.nodes.size();
    if (from.value >= count || to.value >= count) {
        return {};
    }
    if (from == to) {
        return {from};
    }
    // Neighbours by node, with the block between them.
    std::vector<std::vector<std::pair<std::uint32_t, std::uint32_t>>> next(count);
    for (std::uint32_t edge = 0; edge != city.edges.size(); ++edge) {
        next.at(city.edges[edge].from.value).push_back({city.edges[edge].to.value, edge});
        next.at(city.edges[edge].to.value).push_back({city.edges[edge].from.value, edge});
    }
    for (auto& around : next) {
        std::ranges::sort(around);
    }
    const std::vector<bool> carries = BlocksWithTrack(city, level);
    std::vector<bool> station(count, false);
    for (const Station& each : city.stations) {
        station.at(each.node.value) = true;
    }
    const auto step = [&](std::uint32_t a, std::uint32_t b) {
        const CityNode& p = city.nodes[a];
        const CityNode& q = city.nodes[b];
        return std::pair{(q.x > p.x) - (q.x < p.x), (q.z > p.z) - (q.z < p.z)};
    };
    // Whether this level's track crosses `node` on blocks other than the two
    // a straight way through it uses.
    const auto crossedAt = [&](std::uint32_t node, std::uint32_t inEdge, std::uint32_t outEdge) {
        for (const auto& [other, edge] : next[node]) {
            if (edge != inEdge && edge != outEdge && carries[edge]) {
                return true;
            }
        }
        return false;
    };
    // Dijkstra over (node, the node it came from); `count` stands for none.
    const auto none = static_cast<std::uint32_t>(count);
    using State = std::pair<std::uint32_t, std::uint32_t>;
    std::map<State, std::uint64_t> best;
    std::map<State, State> cameFrom;
    using Entry = std::tuple<std::uint64_t, std::uint32_t, std::uint32_t>;  // cost, node, previous
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
    const State start{from.value, before.value < count ? before.value : none};
    best[start] = 0;
    open.push({0, start.first, start.second});
    std::optional<State> reached;
    while (!open.empty()) {
        const auto [cost, node, previous] = open.top();
        open.pop();
        const State here{node, previous};
        if (best.at(here) != cost) {
            continue;
        }
        if (node == to.value) {
            reached = here;
            break;
        }
        // The block it came over, to tell a straight way from a turn.
        std::optional<std::uint32_t> inEdge;
        if (previous != none) {
            for (const auto& [other, edge] : next[node]) {
                if (other == previous) {
                    inEdge = edge;
                }
            }
        }
        for (const auto& [onward, edge] : next[node]) {
            if (onward == previous) {
                continue;  // No turning back.
            }
            bool turns = false;
            if (previous != none) {
                const auto in = step(previous, node);
                const auto out = step(node, onward);
                turns = in != out;
                if (in.first == -out.first && in.second == -out.second) {
                    continue;  // A U-turn by another block back.
                }
                if (turns && station[node]) {
                    continue;  // Track never turns at a station.
                }
                // A flat crossing: straight on across this level's track,
                // which runs on the node's other blocks. Turning onto that
                // track instead is a junction, and allowed. (The path's own
                // blocks may carry track already - a line's tail runs on past
                // its end station - so they do not make a crossing a junction.)
                if (!turns && inEdge && crossedAt(node, *inEdge, edge)) {
                    continue;
                }
            }
            // Without sharing, track of this level keeps the path off its
            // block, but a line's own tail on the first block it lays on.
            const bool ownTail = node == from.value && previous != none;
            if (!shareTrack && carries[edge] && !ownTail) {
                continue;
            }
            const std::uint64_t length = city.edges[edge].lengthMeters + (turns ? kTurnMeters : 0);
            const State there{onward, node};
            const auto found = best.find(there);
            if (found == best.end() || cost + length < found->second) {
                best[there] = cost + length;
                cameFrom[there] = here;
                open.push({cost + length, onward, node});
            }
        }
    }
    if (!reached) {
        return {};
    }
    std::vector<NodeId> path;
    for (State at = *reached;;) {
        path.push_back(NodeId{at.first});
        if (at == start) {
            break;
        }
        at = cameFrom.at(at);
    }
    std::ranges::reverse(path);
    return path;
}

}  // namespace mechapunk::sim
