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

// Whether a straight piece of track from `a` to `b` runs along a block for a
// metre or more: both the block's nodes lie on its line (within the track's
// offset and 2 m) and the two overlap along it.
bool Along(double ax, double az, double bx, double bz, const CityNode& u, const CityNode& v) {
    const double dx = bx - ax;
    const double dz = bz - az;
    const double length = std::hypot(dx, dz);
    if (length <= 0.0) {
        return false;
    }
    const auto across = [&](const CityNode& node) {
        const double px = (static_cast<double>(node.x) * 1000.0) - ax;
        const double pz = (static_cast<double>(node.z) * 1000.0) - az;
        return std::abs((px * dz) - (pz * dx)) / length;
    };
    const auto along = [&](const CityNode& node) {
        return (((static_cast<double>(node.x) * 1000.0) - ax) * dx +
                ((static_cast<double>(node.z) * 1000.0) - az) * dz) / length;
    };
    if (across(u) > kBesideMm || across(v) > kBesideMm) {
        return false;
    }
    const double low = std::max(0.0, std::min(along(u), along(v)));
    const double high = std::min(length, std::max(along(u), along(v)));
    return high - low >= 1000.0;
}

// Calls `visit` with every block (edge index) `segment` runs along that
// `wanted` asks about; a curve may come to the same block twice.
template <typename Wanted, typename Visit>
void ForBlocksAlong(const City& city, const TrackSegment& segment, const Wanted& wanted,
                    const Visit& visit) {
    const auto mark = [&](double ax, double az, double bx, double bz) {
        for (std::uint32_t edge = 0; edge != city.edges.size(); ++edge) {
            if (wanted(edge) && Along(ax, az, bx, bz, city.nodes.at(city.edges[edge].from.value),
                                      city.nodes.at(city.edges[edge].to.value))) {
                visit(edge);
            }
        }
    };
    const TrackPoint& a = city.guideway.nodes.at(segment.from.node);
    const TrackPoint& b = city.guideway.nodes.at(segment.to.node);
    if (segment.metersPerMinute != kCurveMetersPerMinute) {
        mark(a.x, a.z, b.x, b.z);
        return;
    }
    // A curve runs along the two blocks it joins, 15 m into each: as two
    // straight pieces through the corner it rounds, the one of (a.x, b.z)
    // and (b.x, a.z) its handles point to.
    const double c1x = segment.control1.x - a.x;
    const double c1z = segment.control1.z - a.z;
    const bool alongX = std::abs(c1x) > std::abs(c1z);
    const double cx = alongX ? b.x : a.x;
    const double cz = alongX ? a.z : b.z;
    mark(a.x, a.z, cx, cz);
    mark(cx, cz, b.x, b.z);
}

}  // namespace

std::vector<bool> BlocksWithTrack(const City& city, const std::vector<std::uint32_t>& ignore) {
    std::vector<bool> carries(city.edges.size(), false);
    const auto& segments = city.guideway.segments;
    for (std::uint32_t index = 0; index != segments.size(); ++index) {
        if (!std::ranges::contains(ignore, index)) {
            ForBlocksAlong(
                city, segments[index], [&](std::uint32_t block) { return !carries[block]; },
                [&](std::uint32_t block) { carries[block] = true; });
        }
    }
    return carries;
}

// REQ-273
TrackMarks::TrackMarks(const City& city) : blocks_(city.edges.size()) {
    along_.reserve(city.guideway.segments.size());
    for (const TrackSegment& segment : city.guideway.segments) {
        auto& along = along_.emplace_back();
        ForBlocksAlong(
            city, segment, [](std::uint32_t) { return true; },
            [&](std::uint32_t block) { along.push_back(block); });
    }
}

std::vector<bool> TrackMarks::Blocks(const std::vector<std::uint32_t>& ignore) const {
    std::vector<bool> carries(blocks_, false);
    for (std::uint32_t index = 0; index != along_.size(); ++index) {
        if (!std::ranges::contains(ignore, index)) {
            for (const std::uint32_t block : along_[index]) {
                carries[block] = true;
            }
        }
    }
    return carries;
}

bool TailFits(const City& city, NodeId station, NodeId from, const std::vector<std::uint32_t>& ignore) {
    return TailFits(city, station, from, BlocksWithTrack(city, ignore));
}

bool TailFits(const City& city, NodeId station, NodeId from, const std::vector<bool>& carries) {
    // The tail runs 53.5 m on past the station: the next block and part of
    // the one after it, both of which must be free of track along them.
    const CityNode& end = city.nodes.at(station.value);
    const CityNode& back = city.nodes.at(from.value);
    const std::int32_t dx = (end.x > back.x) - (end.x < back.x);
    const std::int32_t dz = (end.z > back.z) - (end.z < back.z);
    NodeId at = station;
    for (int block = 0; block < 2; ++block) {
        const CityNode& here = city.nodes.at(at.value);
        bool found = false;
        for (std::size_t edge = 0; edge != city.edges.size(); ++edge) {
            const CityEdge& street = city.edges[edge];
            const NodeId other = street.from == at ? street.to : street.to == at ? street.from : NodeId{UINT32_MAX};
            if (other.value == UINT32_MAX) {
                continue;
            }
            const CityNode& there = city.nodes.at(other.value);
            if (((there.x > here.x) - (there.x < here.x)) == dx && ((there.z > here.z) - (there.z < here.z)) == dz) {
                // Nor may it reach into a street kept free for the ramps. REQ-302
                if (carries[edge] || ClosedToMetro(city, street)) {
                    return false;
                }
                at = other;
                found = true;
                break;
            }
        }
        if (!found) {
            return true;  // The street ends: the tail runs over open ground.
        }
    }
    return true;
}

std::vector<NodeId> PlanTrackPath(const City& city, NodeId from, NodeId before, NodeId to,
                                  bool shareTrack, const std::vector<std::uint32_t>& ignore) {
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
        if (ClosedToMetro(city, city.edges[edge]) || ServedOnlyInPassing(city, city.edges[edge].from) ||
            ServedOnlyInPassing(city, city.edges[edge].to)) {
            continue;  // Only the network's planner takes a line below the centre. REQ-302 REQ-314
        }
        next.at(city.edges[edge].from.value).push_back({city.edges[edge].to.value, edge});
        next.at(city.edges[edge].to.value).push_back({city.edges[edge].from.value, edge});
    }
    for (auto& around : next) {
        std::ranges::sort(around);
    }
    const std::vector<bool> carries = BlocksWithTrack(city, ignore);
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
            // Without sharing, track along a block keeps the path off it.
            if (!shareTrack && carries[edge]) {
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
