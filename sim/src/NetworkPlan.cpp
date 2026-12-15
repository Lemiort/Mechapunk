// The metro's planner for a growing town: see NetworkPlan.hpp.

#include "mechapunk/sim/NetworkPlan.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

namespace {

constexpr double kWalkMetersPerMinute = 75.0;
constexpr double kRideMetersPerMinute = 500.0;
// A boarding: down the stairs, and half a headway's wait on the platform.
constexpr double kBoardMinutes = 1.0 + (kTargetHeadwayMinutes * 0.5);
// A trip may start or end at any of the few stations nearest it.
constexpr std::size_t kNearest = 3;
// An extension adds up to this many stations.
constexpr std::size_t kMostStations = 3;
constexpr double kNever = std::numeric_limits<double>::max();

using Stops = std::vector<NodeId>;

std::int64_t Manhattan(const City& city, NodeId a, NodeId b) {
    const CityNode& p = city.nodes[a.value];
    const CityNode& q = city.nodes[b.value];
    return std::abs(static_cast<std::int64_t>(p.x) - q.x) + std::abs(static_cast<std::int64_t>(p.z) - q.z);
}

// Door-to-door minutes of the commutes over a network of lines, each its
// stops in order.
class Model {
public:
    Model(const City& city, const std::vector<Commute>& commutes) : city_(city), commutes_(commutes), routes_(city) {}

    double Walk(NodeId a, NodeId b) {
        const auto meters = routes_.DistanceMeters(a, b);
        return meters ? static_cast<double>(*meters) / kWalkMetersPerMinute : kNever;
    }

    // Minutes a day the network saves the commutes over walking.
    double Saved(const std::vector<Stops>& lines) {
        // The stations, and the ride between every two of them.
        std::vector<NodeId> stations;
        for (const Stops& line : lines) {
            for (const NodeId node : line) {
                if (!std::ranges::contains(stations, node)) {
                    stations.push_back(node);
                }
            }
        }
        if (stations.size() < 2) {
            return 0.0;
        }
        const std::vector<std::vector<double>> ride = Rides(lines, stations);
        double saved = 0.0;
        std::map<std::uint32_t, std::vector<std::pair<double, std::size_t>>> nearest;
        const auto near = [&](NodeId node) -> const std::vector<std::pair<double, std::size_t>>& {
            auto found = nearest.find(node.value);
            if (found != nearest.end()) {
                return found->second;
            }
            std::vector<std::pair<double, std::size_t>> all;
            for (std::size_t index = 0; index != stations.size(); ++index) {
                all.emplace_back(Walk(node, stations[index]), index);
            }
            std::ranges::sort(all);
            all.resize(std::min(all.size(), kNearest));
            return nearest.emplace(node.value, std::move(all)).first->second;
        };
        for (const Commute& commute : commutes_) {
            const double walking = Walk(commute.home, commute.work);
            double best = walking;
            for (const auto& [toBoard, from] : near(commute.home)) {
                for (const auto& [fromAlight, to] : near(commute.work)) {
                    if (from != to && ride[from][to] < kNever) {
                        best = std::min(best, toBoard + ride[from][to] + fromAlight);
                    }
                }
            }
            saved += 2.0 * commute.robots * std::max(0.0, walking - best);
        }
        return saved;
    }

private:
    // Minutes from boarding at one station to stepping off at another: a wait at
    // every boarding, the ride and a dwell at every stop passed.
    std::vector<std::vector<double>> Rides(const std::vector<Stops>& lines, const std::vector<NodeId>& stations) {
        const std::size_t count = stations.size();
        std::vector<std::vector<std::pair<std::size_t, double>>> edges(count);
        for (const Stops& line : lines) {
            const std::size_t first = edges.size();
            for (std::size_t stop = 0; stop != line.size(); ++stop) {
                const auto station = static_cast<std::size_t>(std::ranges::find(stations, line[stop]) - stations.begin());
                edges.emplace_back();
                edges[station].emplace_back(first + stop, kBoardMinutes);
                edges[first + stop].emplace_back(station, 0.0);
                if (stop > 0) {
                    const double minutes =
                        (static_cast<double>(Manhattan(city_, line[stop - 1], line[stop])) / kRideMetersPerMinute) +
                        kDwellMinutes;
                    edges[first + stop - 1].emplace_back(first + stop, minutes);
                    edges[first + stop].emplace_back(first + stop - 1, minutes);
                }
            }
        }
        std::vector<std::vector<double>> ride(count, std::vector<double>(count, kNever));
        for (std::size_t from = 0; from != count; ++from) {
            std::vector<double> best(edges.size(), kNever);
            using Item = std::pair<double, std::size_t>;
            std::priority_queue<Item, std::vector<Item>, std::greater<>> open;
            best[from] = 0.0;
            open.emplace(0.0, from);
            while (!open.empty()) {
                const auto [minutes, at] = open.top();
                open.pop();
                if (minutes > best[at]) {
                    continue;
                }
                for (const auto& [next, cost] : edges[at]) {
                    if (minutes + cost < best[next]) {
                        best[next] = minutes + cost;
                        open.emplace(best[next], next);
                    }
                }
            }
            for (std::size_t to = 0; to != count; ++to) {
                ride[from][to] = best[to];
            }
        }
        return ride;
    }

    const City& city_;
    const std::vector<Commute>& commutes_;
    RoutePlanner routes_;
};

// The streets as a grid: the node at a point, the nodes of every row and
// column in order along it, and whether two nodes are joined.
struct Grid {
    explicit Grid(const City& city) {
        for (const CityNode& node : city.nodes) {
            at[{node.x, node.z}] = node.id;
            rows[node.z][node.x] = node.id;
            columns[node.x][node.z] = node.id;
        }
        for (std::size_t index = 0; index != city.edges.size(); ++index) {
            const CityEdge& edge = city.edges[index];
            edges[{std::min(edge.from.value, edge.to.value), std::max(edge.from.value, edge.to.value)}] = index;
        }
    }
    std::optional<std::size_t> Edge(NodeId a, NodeId b) const {
        const auto found = edges.find({std::min(a.value, b.value), std::max(a.value, b.value)});
        return found == edges.end() ? std::nullopt : std::optional{found->second};
    }
    // The nearest node on the same row or column strictly ahead of (x, z) in
    // the walk's direction (dx, dz): the next node on the axis, however far
    // on it stands - street edges run 90-230 m, so the next node is rarely
    // exactly one block on (task AA2). Nothing when the axis stands no node
    // further on.
    std::optional<NodeId> NodeAhead(std::int32_t x, std::int32_t z, std::int32_t dx, std::int32_t dz) const {
        const auto& axis = dx != 0 ? rows : columns;
        const auto found = axis.find(dx != 0 ? z : x);
        if (found == axis.end()) {
            return std::nullopt;
        }
        const std::map<std::int32_t, NodeId>& along = found->second;
        const std::int32_t ahead = dx != 0 ? x : z;
        if (dx > 0 || dz > 0) {
            const auto next = along.upper_bound(ahead);
            return next == along.end() ? std::nullopt : std::optional{next->second};
        }
        const auto before = along.lower_bound(ahead);
        if (before == along.begin()) {
            return std::nullopt;
        }
        return std::prev(before)->second;
    }
    std::map<std::pair<std::int32_t, std::int32_t>, NodeId> at;
    std::map<std::int32_t, std::map<std::int32_t, NodeId>> rows;     // z, then x
    std::map<std::int32_t, std::map<std::int32_t, NodeId>> columns;  // x, then z
    std::map<std::pair<std::uint32_t, std::uint32_t>, std::size_t> edges;
};

// Whether a line turns at a node: a curve rounds its corner.
bool TurnsAt(const City& city, NodeId node) {
    const CityNode& at = city.nodes[node.value];
    const Guideway& guideway = city.guideway;
    return std::ranges::any_of(guideway.segments, [&](const TrackSegment& segment) {
        const auto near = [&](const TrackPoint& p) {
            return std::abs(p.x - (at.x * 1000)) <= kCurveRadiusMm + kTrackOffsetMm &&
                   std::abs(p.z - (at.z * 1000)) <= kCurveRadiusMm + kTrackOffsetMm;
        };
        return segment.metersPerMinute == kCurveMetersPerMinute && near(guideway.nodes[segment.from.node]) &&
               near(guideway.nodes[segment.to.node]);
    });
}

// Whether a node stands closer than `spacing` meters to a line's straight track
// running the same way (`alongX`), other than line `self`'s.
bool TooCloseToParallel(const City& city, NodeId node, bool alongX, std::int64_t spacing,
                        std::optional<std::uint32_t> self) {
    const CityNode& at = city.nodes[node.value];
    const Guideway& guideway = city.guideway;
    for (std::uint32_t line = 0; line != city.lines.size(); ++line) {
        if (self && *self == line) {
            continue;
        }
        for (const TrackMove& move : city.lines[line].cycle) {
            const TrackSegment& segment = guideway.segments[move.segment];
            const TrackPoint& a = guideway.nodes[segment.from.node];
            const TrackPoint& b = guideway.nodes[segment.to.node];
            if (segment.metersPerMinute == kCurveMetersPerMinute || (alongX ? a.z != b.z : a.x != b.x)) {
                continue;
            }
            const double across = std::abs((alongX ? a.z : a.x) - ((alongX ? at.z : at.x) * 1000.0));
            const double low = std::min(alongX ? a.x : a.z, alongX ? b.x : b.z);
            const double high = std::max(alongX ? a.x : a.z, alongX ? b.x : b.z);
            const double along = (alongX ? at.x : at.z) * 1000.0;
            if (across < (static_cast<double>(spacing) * 1000.0) - kTrackOffsetMm && along >= low - 1000.0 &&
                along <= high + 1000.0) {
                return true;
            }
        }
    }
    return false;
}

// Stations stand on a lattice: at every intersection whose coordinates are
// both multiples of the spacing (from the town's first intersection, 0, 0), and
// lines run only along its rows and columns. So every two crossing lines meet
// at a station, and a trip changes once at most.
bool OnLattice(std::int32_t coordinate, std::int64_t spacing) {
    return ((coordinate % spacing) + spacing) % spacing == 0;
}

struct Placed {
    std::vector<NodeId> path;
    Stops stops;
};

// Stops along straight street nodes: at the lattice's intersections and
// wherever a station stands already, a stop too near the one before left out;
// the path cut back to its last stop at either end unless that end is half a
// spacing on from it, when the end is a stop too. `first` false: the first
// node is a line's end station, kept and not a new stop.
Placed PlaceStops(const City& city, std::vector<NodeId> path, std::int64_t spacing, bool alongX, bool first) {
    const auto stationAt = [&](NodeId node) {
        return std::ranges::any_of(city.stations, [&](const Station& station) { return station.node == node; });
    };
    const auto lattice = [&](NodeId node) {
        const CityNode& at = city.nodes[node.value];
        return OnLattice(alongX ? at.x : at.z, spacing) || stationAt(node);
    };
    std::vector<std::size_t> at;
    for (std::size_t index = first ? 0 : 1; index < path.size(); ++index) {
        if (lattice(path[index]) &&
            (at.empty() || stationAt(path[index]) || Manhattan(city, path[at.back()], path[index]) * 2 >= spacing)) {
            at.push_back(index);
        }
    }
    // The ends.
    if (first && (at.empty() || at.front() != 0) &&
        (at.empty() || Manhattan(city, path.front(), path[at.front()]) * 2 >= spacing)) {
        at.insert(at.begin(), 0);
    }
    if (!at.empty() && at.back() + 1 != path.size() &&
        Manhattan(city, path[at.back()], path.back()) * 2 >= spacing) {
        at.push_back(path.size() - 1);
    }
    if (at.empty() && !first && path.size() >= 2 && Manhattan(city, path.front(), path.back()) * 2 >= spacing) {
        at.push_back(path.size() - 1);
    }
    Placed placed;
    if (at.empty()) {
        return placed;
    }
    const std::size_t begin = first ? at.front() : 0;
    placed.path.assign(path.begin() + static_cast<std::ptrdiff_t>(begin),
                       path.begin() + static_cast<std::ptrdiff_t>(at.back()) + 1);
    for (const std::size_t index : at) {
        placed.stops.push_back(path[index]);
    }
    return placed;
}

std::int64_t CostOf(const City& city, const MetroSettings& settings, const Stops& stops, std::size_t blocks) {
    std::int64_t cost = settings.trackCostPerBlock * static_cast<std::int64_t>(blocks);
    for (const NodeId node : stops) {
        if (std::ranges::none_of(city.stations, [&](const Station& station) { return station.node == node; })) {
            cost += settings.stationCost;
        }
    }
    return cost;
}

}  // namespace

double MinutesSaved(const City& city, const std::vector<Commute>& commutes) {
    std::vector<Stops> lines;
    for (const TransitLine& line : city.lines) {
        Stops stops;
        for (const std::uint32_t station : line.stations) {
            stops.push_back(city.stations[station].node);
        }
        lines.push_back(std::move(stops));
    }
    Model model(city, commutes);
    return model.Saved(lines);
}

std::optional<NetworkStep> PlanNetwork(const City& city, const std::vector<Commute>& commutes,
                                       const MetroSettings& settings) {
    if (commutes.empty() || city.edges.empty()) {
        return std::nullopt;
    }
    const Grid grid(city);
    std::uint32_t block = city.edges.front().lengthMeters;
    for (const CityEdge& edge : city.edges) {
        block = std::min(block, edge.lengthMeters);
    }
    // Whole blocks: the lattice's intersections are intersections.
    const std::int64_t spacing =
        std::max<std::int64_t>(1, (settings.stationSpacingMeters + (block / 2)) / block) * block;
    const std::int64_t lineSpacing = std::max<std::int64_t>(settings.lineSpacingMeters, block);
    const std::vector<bool> carries = BlocksWithTrack(city);
    // Where buildings stand: a stretch of street with none near is not served.
    std::vector<bool> built(city.nodes.size(), false);
    for (const Building& building : city.buildings) {
        const CityNode& entrance = city.nodes[building.entrance.value];
        for (const CityNode& node : city.nodes) {
            if (std::abs(node.x - entrance.x) + std::abs(node.z - entrance.z) <= spacing / 2) {
                built[node.id.value] = true;
            }
        }
    }
    std::vector<Stops> base;
    for (const TransitLine& line : city.lines) {
        Stops stops;
        for (const std::uint32_t station : line.stations) {
            stops.push_back(city.stations[station].node);
        }
        base.push_back(std::move(stops));
    }
    Model model(city, commutes);
    const double now = model.Saved(base);
    std::optional<NetworkStep> best;
    double bestRatio = 0.0;
    const auto consider = [&](NetworkStep step, std::vector<Stops> lines) {
        if (step.stops.empty() || step.cost <= 0) {
            return;
        }
        step.minutesSaved = model.Saved(lines) - now;
        const double ratio = step.minutesSaved * 1000.0 / static_cast<double>(step.cost);
        if (step.minutesSaved > 0.0 && ratio >= static_cast<double>(settings.minutesPerThousandCredits) &&
            (!best || ratio > bestRatio)) {
            best = std::move(step);
            bestRatio = ratio;
        }
    };

    // New lines: every street axis, cut where it ends, where track runs along
    // it already, where a line turns, where a parallel line runs too near and
    // where no building stands; each piece long enough is one candidate.
    for (const bool alongX : {true, false}) {
        std::map<std::int32_t, std::vector<NodeId>> axes;
        for (const auto& [point, node] : grid.at) {
            axes[alongX ? point.second : point.first].push_back(node);
        }
        for (auto& [coordinate, nodes] : axes) {
            if (!OnLattice(coordinate, spacing)) {
                continue;  // Lines run along the lattice's rows and columns only.
            }
            std::ranges::sort(nodes, [&](NodeId a, NodeId b) {
                return alongX ? city.nodes[a.value].x < city.nodes[b.value].x
                              : city.nodes[a.value].z < city.nodes[b.value].z;
            });
            const auto usable = [&](NodeId node) {
                return built[node.value] && !TurnsAt(city, node) &&
                       !TooCloseToParallel(city, node, alongX, lineSpacing, std::nullopt);
            };
            std::vector<NodeId> piece;
            const auto flush = [&] {
                // Both tails need their blocks free: a stop less at that end until they fit.
                if (piece.size() < 2) {
                    piece.clear();
                    return;
                }
                Placed placed = PlaceStops(city, piece, spacing, alongX, true);
                piece.clear();
                while (placed.stops.size() >= 2 && !TailFits(city, placed.path.front(), placed.path[1])) {
                    placed.stops.erase(placed.stops.begin());
                    placed.path.erase(placed.path.begin(), std::ranges::find(placed.path, placed.stops.front()));
                }
                while (placed.stops.size() >= 2 &&
                       !TailFits(city, placed.path.back(), placed.path[placed.path.size() - 2])) {
                    placed.stops.pop_back();
                    placed.path.erase(std::ranges::find(placed.path, placed.stops.back()) + 1, placed.path.end());
                }
                if (placed.stops.size() < 2) {
                    return;
                }
                NetworkStep step{.path = placed.path, .stops = placed.stops};
                step.cost = CostOf(city, settings, step.stops, step.path.size() - 1);
                std::vector<Stops> lines = base;
                lines.push_back(step.stops);
                consider(std::move(step), std::move(lines));
            };
            for (const NodeId node : nodes) {
                if (!usable(node)) {
                    flush();
                    continue;
                }
                if (!piece.empty()) {
                    const auto edge = grid.Edge(piece.back(), node);
                    if (!edge || carries[*edge]) {
                        flush();
                    }
                }
                piece.push_back(node);
            }
            flush();
        }
    }

    // Extensions: straight on from either end of every line.
    for (std::uint32_t line = 0; line != city.lines.size(); ++line) {
        const TransitLine& saved = city.lines[line];
        if (saved.stations.size() < 2 || saved.cycle.empty()) {
            continue;
        }
        for (const bool atEnd : {true, false}) {
            const std::uint32_t endStation = atEnd ? saved.stations.back() : saved.stations.front();
            const std::vector<std::uint32_t> tail = TailSegments(city, line, atEnd);
            const NodeId end = city.stations[endStation].node;
            const NodeId before = ArrivesFrom(city, line, endStation, tail);
            if (before.value >= city.nodes.size()) {
                continue;
            }
            const CityNode& e = city.nodes[end.value];
            const CityNode& b = city.nodes[before.value];
            const std::int32_t dx = (e.x > b.x) - (e.x < b.x);
            const std::int32_t dz = (e.z > b.z) - (e.z < b.z);
            const bool alongX = dx != 0;
            const std::vector<bool> free = BlocksWithTrack(city, tail);
            std::vector<NodeId> path{end};
            for (;;) {
                const CityNode& here = city.nodes[path.back().value];
                // The next node on the axis, however far on it stands (task
                // AA2): street edges run 90-230 m, so the next node is rarely
                // exactly one block on.
                const std::optional<NodeId> next = grid.NodeAhead(here.x, here.z, dx, dz);
                if (!next) {
                    break;
                }
                const auto edge = grid.Edge(path.back(), *next);
                if (!edge || free[*edge] || !built[next->value] || TurnsAt(city, *next) ||
                    TooCloseToParallel(city, *next, alongX, lineSpacing, line)) {
                    break;
                }
                path.push_back(*next);
            }
            if (path.size() < 2) {
                continue;
            }
            const Stops all = PlaceStops(city, path, spacing, alongX, false).stops;
            for (std::size_t count = 1; count <= std::min(all.size(), kMostStations); ++count) {
                const NodeId last = all[count - 1];
                const auto upTo = std::ranges::find(path, last);
                const std::vector<NodeId> stretch(path.begin(), upTo + 1);
                if (!TailFits(city, last, stretch[stretch.size() - 2], tail)) {
                    continue;
                }
                NetworkStep step{.extend = true, .line = line, .atEnd = atEnd, .path = stretch};
                step.stops.assign(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(count));
                step.cost = CostOf(city, settings, step.stops, stretch.size() - 1);
                std::vector<Stops> lines = base;
                Stops& grown = lines[line];
                if (atEnd) {
                    grown.insert(grown.end(), step.stops.begin(), step.stops.end());
                } else {
                    grown.insert(grown.begin(), step.stops.rbegin(), step.stops.rend());
                }
                consider(std::move(step), std::move(lines));
            }
        }
    }
    return best;
}

}  // namespace mechapunk::sim
