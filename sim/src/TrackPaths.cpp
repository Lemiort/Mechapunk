// N7a (task N): where new track runs over the streets. A growing town lays
// track from a line's end along its streets to a new station, or between two
// stations for a new line; this finds the street nodes it runs over. The
// track already laid is read from the guideway: a straight segment runs over
// the street blocks (edges) whose two nodes lie beside it, within
// `kTrackOffsetMm` and 2 m of its line. East-west track stands on level 0 and
// north-south track on level 1, so no two tracks ever cross on one level.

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

// The street blocks (edge indices) that carry track along them: a straight
// segment beside both their nodes. Track across a block runs on the other
// level and is no part of it.
std::vector<bool> BlocksWithTrack(const City& city) {
    std::vector<bool> carries(city.edges.size(), false);
    const Guideway& guideway = city.guideway;
    for (const TrackSegment& segment : guideway.segments) {
        if (segment.metersPerMinute == kCurveMetersPerMinute) {
            continue;  // A curve rounds a corner: it runs along no block.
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
                                  bool shareTrack) {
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
    const std::vector<bool> carries = BlocksWithTrack(city);
    std::vector<bool> station(count, false);
    for (const Station& each : city.stations) {
        station.at(each.node.value) = true;
    }
    const auto step = [&](std::uint32_t a, std::uint32_t b) {
        const CityNode& p = city.nodes[a];
        const CityNode& q = city.nodes[b];
        return std::pair{(q.x > p.x) - (q.x < p.x), (q.z > p.z) - (q.z < p.z)};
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
