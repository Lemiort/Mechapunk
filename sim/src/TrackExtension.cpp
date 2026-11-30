// N7b (task N): a growing town lays track along its streets. A line is
// extended from an end station along a street path, or a new line is opened
// along one: both tracks block by block, a quarter arc at each turning
// corner, a tail beyond each end station as `LayGridTracks` lays them, and the
// line's cycle, stops and platforms rebuilt around the new stretch.
//
// Conventions, as in TrackLaying.cpp: every segment is laid in the direction
// trains run on it, its `from` end at a node's side A and its `to` end at side
// B, so `NextMoves` continues through every node; a track lies
// `kTrackOffsetMm` to the right of its direction of travel; a stub beyond a
// crossover is attached at the side a train arrives by, so it is never offered.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

namespace {

using Step = std::array<std::int32_t, 2>;

Step RightOf(Step d) { return {-d[1], d[0]}; }

Step Opposite(Step d) { return {-d[0], -d[1]}; }

// A section's deck follows its direction: east-west track on level 0 (8 m),
// north-south track on level 1 (14 m), as generation lays rows and columns. So
// two tracks that cross at right angles always pass one over the other, and a
// line that turns climbs or drops between the two on the curve.
std::int32_t DeckOf(Step along) { return kLevelDeckMm[along[0] != 0 ? 0 : 1]; }

Step StepOf(const City& city, NodeId from, NodeId to) {
    const CityNode& a = city.nodes.at(from.value);
    const CityNode& b = city.nodes.at(to.value);
    return {(b.x > a.x) - (b.x < a.x), (b.z > a.z) - (b.z < a.z)};
}

constexpr std::int32_t kTailMm = 40000;   // kTailMeters: the crossover node.
constexpr std::int32_t kBackMm = 20000;   // Where the crossover meets the other track.
constexpr std::int32_t kStubMm = 53500;   // Each track ends half a train beyond.
// Two tracks of one level closer than this at any sample cross in plan.
constexpr double kCrossingMm = 1500.0;
constexpr double kSampleMm = 2000.0;

// The straight segments some line's cycle runs over, which another line may
// share: not curves, not stubs.
std::vector<bool> SharedTrack(const City& city, std::optional<std::uint32_t> self = std::nullopt) {
    std::vector<bool> shared(city.guideway.segments.size(), false);
    for (std::uint32_t index = 0; index != city.lines.size(); ++index) {
        if (self && *self == index) {
            continue;  // A line never shares its own track.
        }
        for (const TrackMove& move : city.lines[index].cycle) {
            shared[move.segment] =
                city.guideway.segments[move.segment].metersPerMinute != kCurveMetersPerMinute;
        }
    }
    return shared;
}

// Laying into one city's guideway at one level.
struct Layer {
    City& city;
    std::optional<std::uint32_t> self{};  // The line being laid, which shares nothing of its own.

    Guideway& guideway() { return city.guideway; }

    // A point `acrossMm` to the right of `along` and `alongMm` on from a street node.
    TrackPoint At(NodeId node, Step along, std::int32_t alongMm, std::int32_t acrossMm) const {
        const CityNode& at = city.nodes.at(node.value);
        const Step right = RightOf(along);
        return {.x = (at.x * 1000) + (along[0] * alongMm) + (right[0] * acrossMm),
                .y = DeckOf(along),
                .z = (at.z * 1000) + (along[1] * alongMm) + (right[1] * acrossMm)};
    }
    std::uint32_t Node(TrackPoint point) {
        guideway().nodes.push_back(point);
        return static_cast<std::uint32_t>(guideway().nodes.size() - 1u);
    }
    std::uint32_t AddStraight(std::uint32_t from, std::uint32_t to) {
        guideway().segments.push_back(Straight(guideway(), {.node = from, .side = NodeSide::A},
                                               {.node = to, .side = NodeSide::B}));
        return static_cast<std::uint32_t>(guideway().segments.size() - 1u);
    }
    // A stub on the side a train arrives by, which no move ever takes.
    void AddStub(std::uint32_t at, std::uint32_t end) {
        guideway().segments.push_back(Straight(guideway(), {.node = at, .side = NodeSide::B},
                                               {.node = end, .side = NodeSide::A}));
    }

    // The node at a point of the guideway: a node already there, a new node
    // splitting the shared straight segment the point lies on, or a new node.
    std::uint32_t NodeAt(TrackPoint point, bool onShared) {
        for (std::uint32_t node = 0; node != guideway().nodes.size(); ++node) {
            const TrackPoint& there = guideway().nodes[node];
            if (std::abs(there.x - point.x) <= 50 && std::abs(there.z - point.z) <= 50 &&
                std::abs(there.y - point.y) <= 50) {
                return node;
            }
        }
        if (onShared) {
            const std::vector<bool> shared = SharedTrack(city, self);
            for (std::uint32_t segment = 0; segment != guideway().segments.size(); ++segment) {
                if (!shared[segment]) {
                    continue;
                }
                const TrackPoint& a = guideway().nodes[guideway().segments[segment].from.node];
                const TrackPoint& b = guideway().nodes[guideway().segments[segment].to.node];
                const double dx = b.x - a.x;
                const double dz = b.z - a.z;
                const double length = std::hypot(dx, dz);
                const double along = (((point.x - a.x) * dx) + ((point.z - a.z) * dz)) / length;
                const double across = std::abs(((point.x - a.x) * dz) - ((point.z - a.z) * dx)) / length;
                if (a.y == point.y && across <= 50.0 && along > 50.0 && along < length - 50.0) {
                    return SplitSegment(city.guideway, city.lines, segment, point);
                }
            }
        }
        return Node(point);
    }

    // The moves along shared track from `from` to `to`, both on it: the
    // straight segments that leave each node in the direction of travel.
    std::vector<TrackMove> SharedMoves(std::uint32_t from, std::uint32_t to, Step along) {
        std::vector<TrackMove> moves;
        const std::vector<bool> shared = SharedTrack(city, self);
        for (std::uint32_t at = from; at != to;) {
            bool found = false;
            for (std::uint32_t segment = 0; segment != guideway().segments.size(); ++segment) {
                const TrackSegment& piece = guideway().segments[segment];
                if (!shared[segment] || piece.from.node != at) {
                    continue;
                }
                const TrackPoint& a = guideway().nodes[piece.from.node];
                const TrackPoint& b = guideway().nodes[piece.to.node];
                if (((b.x - a.x) > 0) - ((b.x - a.x) < 0) == along[0] &&
                    ((b.z - a.z) > 0) - ((b.z - a.z) < 0) == along[1]) {
                    moves.push_back({.segment = segment, .forward = true});
                    at = piece.to.node;
                    found = true;
                    break;
                }
            }
            if (!found || moves.size() > guideway().segments.size()) {
                return {};  // No shared track runs on there: the caller checked it does.
            }
        }
        return moves;
    }

    // One track along `path` (street nodes) in its direction of travel, on its
    // right: from node `start` (on the track, beside path[0]) to a node beside
    // the path's last node, `end` if given, else a new one. Turning corners get
    // a quarter arc on the 15 m street curve, offset by the track. Blocks in
    // `shared` (by index along the path) run on the track already there: the
    // curve onto them joins it (a new node splits it), the curve off them
    // leaves it, and the moves between are the other line's (task N, N7d).
    std::pair<std::vector<TrackMove>, std::uint32_t> Track(const std::vector<NodeId>& path,
                                                          std::uint32_t start,
                                                          std::optional<std::uint32_t> end,
                                                          const std::vector<bool>& shared = {}) {
        const auto sharedBlock = [&](std::size_t block) {
            return block < shared.size() && shared[block];
        };
        std::vector<TrackMove> moves;
        std::uint32_t at = start;
        const auto runTo = [&](std::uint32_t node, std::size_t block, Step along) {
            if (sharedBlock(block)) {
                const auto chain = SharedMoves(at, node, along);
                moves.insert(moves.end(), chain.begin(), chain.end());
            } else {
                moves.push_back({.segment = AddStraight(at, node), .forward = true});
            }
        };
        for (std::size_t index = 1; index + 1 < path.size(); ++index) {
            const Step in = StepOf(city, path[index - 1], path[index]);
            const Step out = StepOf(city, path[index], path[index + 1]);
            if (in == out) {
                continue;  // Straight on: no node needed.
            }
            const bool right = out == RightOf(in);
            const std::int32_t radius = kCurveRadiusMm + (right ? -kTrackOffsetMm : kTrackOffsetMm);
            const std::uint32_t enters =
                NodeAt(At(path[index], in, -kCurveRadiusMm, kTrackOffsetMm), sharedBlock(index - 1));
            const std::uint32_t leaves =
                NodeAt(At(path[index], out, kCurveRadiusMm, kTrackOffsetMm), sharedBlock(index));
            runTo(enters, index - 1, in);
            guideway().segments.push_back(QuarterArc(guideway(), {.node = enters, .side = NodeSide::A},
                                                     {.node = leaves, .side = NodeSide::B}, radius, in, out));
            moves.push_back({.segment = static_cast<std::uint32_t>(guideway().segments.size() - 1u),
                             .forward = true});
            at = leaves;
        }
        const Step last = StepOf(city, path[path.size() - 2], path.back());
        const std::uint32_t finish = end ? *end : Node(At(path.back(), last, 0, kTrackOffsetMm));
        runTo(finish, path.size() - 2, last);
        return {moves, finish};
    }

    // The turn at an end station: the arriving track runs on 40 m to a
    // crossover node, the crossover takes the train 20 m back onto the other
    // track, and that track runs back to the station; both end 53.5 m out.
    // `outward` points away from the line. The segments in cycle order.
    std::array<std::uint32_t, 3> Tail(NodeId station, Step outward, std::uint32_t arriving,
                                      std::uint32_t departing) {
        const std::uint32_t crossover = Node(At(station, outward, kTailMm, kTrackOffsetMm));
        const std::uint32_t back = Node(At(station, outward, kBackMm, -kTrackOffsetMm));
        const std::array<std::uint32_t, 3> moves{AddStraight(arriving, crossover),
                                                 AddStraight(crossover, back),
                                                 AddStraight(back, departing)};
        AddStub(crossover, Node(At(station, outward, kStubMm, kTrackOffsetMm)));
        AddStub(back, Node(At(station, outward, kStubMm, -kTrackOffsetMm)));
        return moves;
    }
};

std::uint32_t LengthOf(const Guideway& guideway, std::uint32_t segment) {
    return guideway.segments.at(segment).lengthMm;
}

// A platform for a stop at the end of a segment (or its start), and the stop.
LineStop PlatformStop(Guideway& guideway, std::uint32_t station, std::uint32_t move,
                      std::uint32_t segment, bool atStart) {
    const std::uint32_t at = atStart ? 0U : LengthOf(guideway, segment);
    guideway.platforms.push_back({.station = station, .segment = segment, .centerMm = at, .side = 1});
    return {.move = move, .atMm = at, .platform = static_cast<std::uint32_t>(guideway.platforms.size() - 1u)};
}

// Records where each of these new segments crosses another of its level in plan
// without meeting it at a node.
void AddCrossings(Guideway& guideway, std::uint32_t firstNew) {
    const auto samples = [&](std::uint32_t segment) {
        std::vector<TrackPose> points;
        const double length = static_cast<double>(guideway.segments[segment].lengthMm);
        const auto count = static_cast<std::size_t>(std::max(1.0, std::ceil(length / kSampleMm)));
        for (std::size_t index = 0; index <= count; ++index) {
            points.push_back(PoseAt(guideway, {.segment = segment, .forward = true},
                                    length * static_cast<double>(index) / static_cast<double>(count)));
        }
        return points;
    };
    const auto meets = [&](const TrackSegment& a, const TrackSegment& b) {
        return a.from.node == b.from.node || a.from.node == b.to.node || a.to.node == b.from.node ||
               a.to.node == b.to.node;
    };
    const auto total = static_cast<std::uint32_t>(guideway.segments.size());
    for (std::uint32_t mine = firstNew; mine != total; ++mine) {
        const auto ours = samples(mine);
        for (std::uint32_t other = 0; other != total; ++other) {
            if (other == mine || (other >= firstNew && other < mine) ||
                meets(guideway.segments[mine], guideway.segments[other]) ||
                std::abs(guideway.nodes[guideway.segments[mine].from.node].y -
                         guideway.nodes[guideway.segments[other].from.node].y) > 3000) {
                continue;
            }
            bool crosses = false;
            for (const TrackPose& point : samples(other)) {
                for (const TrackPose& ourPoint : ours) {
                    if (std::hypot(point.x - ourPoint.x, point.z - ourPoint.z) * 1000.0 < kCrossingMm) {
                        crosses = true;
                    }
                }
            }
            if (crosses) {
                guideway.crossings.push_back({.first = std::min(mine, other), .second = std::max(mine, other)});
            }
        }
    }
}

std::vector<NodeId> Reversed(std::vector<NodeId> path) {
    std::ranges::reverse(path);
    return path;
}

}  // namespace

void EraseSegments(Guideway& guideway, std::vector<TransitLine>& lines,
                   std::vector<std::uint32_t> segments) {
    std::ranges::sort(segments);
    constexpr std::uint32_t kGone = UINT32_MAX;
    std::vector<std::uint32_t> segmentTo(guideway.segments.size(), kGone);
    std::vector<TrackSegment> kept;
    for (std::uint32_t index = 0; index != guideway.segments.size(); ++index) {
        if (!std::ranges::binary_search(segments, index)) {
            segmentTo[index] = static_cast<std::uint32_t>(kept.size());
            kept.push_back(guideway.segments[index]);
        }
    }
    // The nodes still used, renumbered in order.
    std::vector<bool> used(guideway.nodes.size(), false);
    for (const TrackSegment& segment : kept) {
        used[segment.from.node] = true;
        used[segment.to.node] = true;
    }
    std::vector<std::uint32_t> nodeTo(guideway.nodes.size(), kGone);
    std::vector<TrackPoint> nodes;
    for (std::uint32_t index = 0; index != guideway.nodes.size(); ++index) {
        if (used[index]) {
            nodeTo[index] = static_cast<std::uint32_t>(nodes.size());
            nodes.push_back(guideway.nodes[index]);
        }
    }
    for (TrackSegment& segment : kept) {
        segment.from.node = nodeTo[segment.from.node];
        segment.to.node = nodeTo[segment.to.node];
    }
    std::vector<TrackCrossing> crossings;
    for (const TrackCrossing& crossing : guideway.crossings) {
        if (segmentTo[crossing.first] != kGone && segmentTo[crossing.second] != kGone) {
            crossings.push_back({.first = segmentTo[crossing.first], .second = segmentTo[crossing.second]});
        }
    }
    for (Platform& platform : guideway.platforms) {
        platform.segment = segmentTo.at(platform.segment);
    }
    for (TransitLine& line : lines) {
        for (TrackMove& move : line.cycle) {
            move.segment = segmentTo.at(move.segment);
        }
    }
    guideway.nodes = std::move(nodes);
    guideway.segments = std::move(kept);
    guideway.crossings = std::move(crossings);
}

std::vector<std::uint32_t> TailSegments(const City& city, std::uint32_t line, bool atEnd) {
    const TransitLine& saved = city.lines.at(line);
    const Guideway& guideway = city.guideway;
    const std::uint32_t endStation = atEnd ? saved.stations.back() : saved.stations.front();
    std::vector<std::size_t> visits;
    for (std::size_t stop = 0; stop != saved.stops.size(); ++stop) {
        if (saved.stops[stop].platform != kNoPlatform &&
            guideway.platforms[saved.stops[stop].platform].station == endStation) {
            visits.push_back(stop);
        }
    }
    std::vector<std::uint32_t> turn;
    if (visits.size() < 2) {
        return turn;
    }
    if (atEnd) {
        for (std::uint32_t move = saved.stops[visits[0]].move + 1; move <= saved.stops[visits[1]].move; ++move) {
            turn.push_back(saved.cycle[move].segment);
        }
    } else {
        for (std::uint32_t move = saved.stops[visits[1]].move + 1; move < saved.cycle.size(); ++move) {
            turn.push_back(saved.cycle[move].segment);
        }
    }
    // The stubs: segments of no cycle at a node only the turn's segments use.
    std::vector<bool> inCycle(guideway.segments.size(), false);
    for (const TransitLine& each : city.lines) {
        for (const TrackMove& move : each.cycle) {
            inCycle[move.segment] = true;
        }
    }
    std::vector<bool> kept(guideway.nodes.size(), false);
    for (std::uint32_t segment = 0; segment != guideway.segments.size(); ++segment) {
        if (inCycle[segment] && !std::ranges::contains(turn, segment)) {
            kept[guideway.segments[segment].from.node] = true;
            kept[guideway.segments[segment].to.node] = true;
        }
    }
    std::vector<std::uint32_t> all = turn;
    for (const std::uint32_t segment : turn) {
        for (const std::uint32_t node : {guideway.segments[segment].from.node, guideway.segments[segment].to.node}) {
            if (kept[node]) {
                continue;
            }
            for (std::uint32_t stub = 0; stub != guideway.segments.size(); ++stub) {
                if (!inCycle[stub] && (guideway.segments[stub].from.node == node ||
                                       guideway.segments[stub].to.node == node)) {
                    all.push_back(stub);
                }
            }
        }
    }
    std::ranges::sort(all);
    all.erase(std::ranges::unique(all).begin(), all.end());
    return all;
}

std::vector<bool> SharedBlocks(const City& city, const std::vector<NodeId>& path,
                               std::optional<std::uint32_t> self) {
    // Every segment no other line's cycle runs straight over counts as none.
    const std::vector<bool> shareable = SharedTrack(city, self);
    std::vector<std::uint32_t> ignore;
    for (std::uint32_t segment = 0; segment != shareable.size(); ++segment) {
        if (!shareable[segment]) {
            ignore.push_back(segment);
        }
    }
    const std::vector<bool> carries = BlocksWithTrack(city, ignore);
    std::vector<bool> shared;
    for (std::size_t block = 0; block + 1 < path.size(); ++block) {
        bool found = false;
        for (std::size_t edge = 0; edge != city.edges.size(); ++edge) {
            const CityEdge& street = city.edges[edge];
            if ((street.from == path[block] && street.to == path[block + 1]) ||
                (street.to == path[block] && street.from == path[block + 1])) {
                found = carries[edge];
                break;
            }
        }
        shared.push_back(found);
    }
    return shared;
}

bool ShareablePath(const City& city, const std::vector<NodeId>& path, const std::vector<bool>& shared) {
    if (shared.empty() || shared.front() || shared.back()) {
        return std::ranges::none_of(shared, [](bool block) { return block; });
    }
    // A shared stretch is joined and left on curves: the path turns where it
    // starts and where it ends, so both joins are switches off a straight.
    for (std::size_t block = 1; block < shared.size(); ++block) {
        if (shared[block] != shared[block - 1] &&
            StepOf(city, path[block - 1], path[block]) == StepOf(city, path[block], path[block + 1])) {
            return false;
        }
    }
    return true;
}

std::uint32_t SplitSegment(Guideway& guideway, std::vector<TransitLine>& lines,
                           std::uint32_t segment, TrackPoint point) {
    guideway.nodes.push_back(point);
    const auto middle = static_cast<std::uint32_t>(guideway.nodes.size() - 1u);
    const TrackSegment whole = guideway.segments[segment];
    // The first part keeps the index and the second is appended, so no other
    // segment is renumbered; both are straight, as the shared track is.
    guideway.segments[segment] = Straight(guideway, whole.from, {.node = middle, .side = NodeSide::B});
    guideway.segments.push_back(Straight(guideway, {.node = middle, .side = NodeSide::A}, whole.to));
    const auto second = static_cast<std::uint32_t>(guideway.segments.size() - 1u);
    const std::uint32_t split = guideway.segments[segment].lengthMm;
    for (Platform& platform : guideway.platforms) {
        if (platform.segment == segment && platform.centerMm > split) {
            platform.segment = second;
            platform.centerMm -= split;
        }
    }
    const auto crossings = guideway.crossings;
    for (const TrackCrossing& crossing : crossings) {
        if (crossing.first == segment || crossing.second == segment) {
            const std::uint32_t other = crossing.first == segment ? crossing.second : crossing.first;
            guideway.crossings.push_back({.first = std::min(second, other), .second = std::max(second, other)});
        }
    }
    for (TransitLine& line : lines) {
        std::vector<TrackMove> cycle;
        std::vector<std::uint32_t> newIndex(line.cycle.size());
        for (std::size_t move = 0; move != line.cycle.size(); ++move) {
            newIndex[move] = static_cast<std::uint32_t>(cycle.size());
            const TrackMove step = line.cycle[move];
            if (step.segment != segment) {
                cycle.push_back(step);
            } else if (step.forward) {
                cycle.push_back(step);
                cycle.push_back({.segment = second, .forward = true});
            } else {
                cycle.push_back({.segment = second, .forward = false});
                cycle.push_back(step);
            }
        }
        for (LineStop& stop : line.stops) {
            const TrackMove step = line.cycle[stop.move];
            std::uint32_t move = newIndex[stop.move];
            if (step.segment == segment) {
                // Along the move: forward, the second part starts at the split;
                // reversed, the second part comes first.
                const std::uint32_t partOne = step.forward ? split : whole.lengthMm - split;
                if (step.forward && stop.atMm > split) {
                    ++move;
                    stop.atMm -= split;
                } else if (!step.forward) {
                    if (stop.atMm > partOne) {
                        ++move;
                        stop.atMm -= partOne;
                    }
                }
            }
            stop.move = move;
        }
        line.cycle = std::move(cycle);
    }
    return middle;
}

void ExtendLine(City& city, std::uint32_t line, bool atEnd, const std::vector<NodeId>& path,
                std::uint32_t station) {
    const std::vector<std::uint32_t> oldTail = TailSegments(city, line, atEnd);
    TransitLine& saved = city.lines.at(line);
    Layer layer{.city = city, .self = line};
    // The blocks it shares with other lines' track, each way along the path.
    const std::vector<bool> shared = SharedBlocks(city, path, line);
    const std::vector<bool> sharedBack(shared.rbegin(), shared.rend());
    Guideway& guideway = city.guideway;
    const auto firstNew = static_cast<std::uint32_t>(guideway.segments.size());
    const Step outward = StepOf(city, path[path.size() - 2], path.back());
    // The platform stops of the station extended from: the first visit is on
    // the up track, the second on the down track.
    const std::uint32_t endStation = atEnd ? saved.stations.back() : saved.stations.front();
    std::vector<std::size_t> visits;
    for (std::size_t stop = 0; stop != saved.stops.size(); ++stop) {
        if (saved.stops[stop].platform != kNoPlatform &&
            guideway.platforms[saved.stops[stop].platform].station == endStation) {
            visits.push_back(stop);
        }
    }
    const auto end = [&](std::uint32_t segment, bool to) {
        return to ? guideway.segments[segment].to.node : guideway.segments[segment].from.node;
    };
    std::vector<std::uint32_t> turnMoves;  // As TailSegments found them.
    if (atEnd) {
        // Up the line to the end station's up platform at move `up`; the turn
        // runs from the next move to the move arriving at its down platform.
        const LineStop upStop = saved.stops.at(visits.at(0));
        const LineStop downStop = saved.stops.at(visits.at(1));
        const std::uint32_t upNode = end(saved.cycle[upStop.move].segment, true);
        const std::uint32_t downNode = end(saved.cycle[downStop.move].segment, true);
        for (std::uint32_t move = upStop.move + 1; move <= downStop.move; ++move) {
            turnMoves.push_back(saved.cycle[move].segment);
        }
        // Up the new stretch, the new turn, and down it back to the old station.
        auto [up, newUp] = layer.Track(path, upNode, std::nullopt, shared);
        const std::uint32_t newDown = layer.Node(layer.At(path.back(), outward, 0, -kTrackOffsetMm));
        const auto tail = layer.Tail(path.back(), outward, newUp, newDown);
        const auto down = layer.Track(Reversed(path), newDown, downNode, sharedBack).first;
        // The new cycle's middle, with its stops.
        std::vector<TrackMove> middle = up;
        std::vector<LineStop> stops;
        const auto base = static_cast<std::uint32_t>(upStop.move + 1);
        stops.push_back(PlatformStop(guideway, station, base + static_cast<std::uint32_t>(middle.size()) - 1,
                                     up.back().segment, false));
        middle.push_back({tail[0], true});
        stops.push_back({.move = base + static_cast<std::uint32_t>(middle.size()) - 1,
                         .atMm = LengthOf(guideway, tail[0]), .platform = kNoPlatform});
        middle.push_back({tail[1], true});
        middle.push_back({tail[2], true});
        stops.push_back(PlatformStop(guideway, station, base + static_cast<std::uint32_t>(middle.size()) - 1,
                                     tail[2], false));
        middle.insert(middle.end(), down.begin(), down.end());
        // The old station's down platform moves onto the new track arriving there.
        LineStop moved = downStop;
        moved.move = base + static_cast<std::uint32_t>(middle.size()) - 1;
        moved.atMm = LengthOf(guideway, down.back().segment);
        guideway.platforms[moved.platform].segment = down.back().segment;
        guideway.platforms[moved.platform].centerMm = moved.atMm;
        stops.push_back(moved);
        const auto removed = static_cast<std::int64_t>(downStop.move - upStop.move);
        const auto shift = static_cast<std::int64_t>(middle.size()) - removed;
        std::vector<TrackMove> cycle(saved.cycle.begin(), saved.cycle.begin() + base);
        cycle.insert(cycle.end(), middle.begin(), middle.end());
        cycle.insert(cycle.end(), saved.cycle.begin() + downStop.move + 1, saved.cycle.end());
        std::vector<LineStop> allStops(saved.stops.begin(), saved.stops.begin() + static_cast<std::ptrdiff_t>(visits[0]) + 1);
        allStops.insert(allStops.end(), stops.begin(), stops.end());
        for (std::size_t stop = visits[1] + 1; stop < saved.stops.size(); ++stop) {
            LineStop later = saved.stops[stop];
            later.move = static_cast<std::uint32_t>(static_cast<std::int64_t>(later.move) + shift);
            allStops.push_back(later);
        }
        saved.cycle = std::move(cycle);
        saved.stops = std::move(allStops);
        saved.stations.push_back(station);
    } else {
        // Down the line to the first station's down platform at the end of move
        // `down`; the near turn is every move after it, back to move 0.
        const LineStop downStop = saved.stops.at(visits.at(1));
        const std::uint32_t downNode = end(saved.cycle[downStop.move].segment, true);
        const std::uint32_t upNode = end(saved.cycle.front().segment, false);
        for (std::uint32_t move = downStop.move + 1; move < saved.cycle.size(); ++move) {
            turnMoves.push_back(saved.cycle[move].segment);
        }
        // Down the new stretch outward, the new turn, and up it back.
        auto [down, newDown] = layer.Track(path, downNode, std::nullopt, shared);
        const std::uint32_t newUp = layer.Node(layer.At(path.back(), outward, 0, -kTrackOffsetMm));
        const auto tail = layer.Tail(path.back(), outward, newDown, newUp);
        const auto up = layer.Track(Reversed(path), newUp, upNode, sharedBack).first;
        const auto shift = static_cast<std::uint32_t>(up.size());
        // The new first station's up platform starts the cycle; the old first
        // station's stays where it is, one stretch later in the cycle.
        std::vector<TrackMove> cycle = up;
        std::vector<LineStop> stops{PlatformStop(guideway, station, 0, up.front().segment, true)};
        for (std::size_t stop = 0; stop <= visits[1]; ++stop) {
            LineStop later = saved.stops[stop];
            later.move += shift;
            stops.push_back(later);
        }
        cycle.insert(cycle.end(), saved.cycle.begin(), saved.cycle.begin() + downStop.move + 1);
        cycle.insert(cycle.end(), down.begin(), down.end());
        stops.push_back(PlatformStop(guideway, station, static_cast<std::uint32_t>(cycle.size()) - 1,
                                     down.back().segment, false));
        cycle.push_back({tail[0], true});
        stops.push_back({.move = static_cast<std::uint32_t>(cycle.size()) - 1,
                         .atMm = LengthOf(guideway, tail[0]), .platform = kNoPlatform});
        cycle.push_back({tail[1], true});
        cycle.push_back({tail[2], true});
        saved.cycle = std::move(cycle);
        saved.stops = std::move(stops);
        saved.stations.insert(saved.stations.begin(), station);
    }
    std::vector<std::uint32_t> erase = oldTail;
    AddCrossings(guideway, firstNew);
    EraseSegments(guideway, city.lines, erase);
}

std::uint32_t OpenLine(City& city, const std::vector<NodeId>& path, std::uint32_t firstStation,
                       std::uint32_t lastStation) {
    Layer layer{.city = city};
    Guideway& guideway = city.guideway;
    const auto firstNew = static_cast<std::uint32_t>(guideway.segments.size());
    const Step first = StepOf(city, path[0], path[1]);
    const Step last = StepOf(city, path[path.size() - 2], path.back());
    const std::vector<bool> shared = SharedBlocks(city, path, std::nullopt);
    const std::vector<bool> sharedBack(shared.rbegin(), shared.rend());
    const std::uint32_t firstUp = layer.Node(layer.At(path.front(), first, 0, kTrackOffsetMm));
    auto [up, lastUp] = layer.Track(path, firstUp, std::nullopt, shared);
    const std::uint32_t lastDown = layer.Node(layer.At(path.back(), last, 0, -kTrackOffsetMm));
    const auto far = layer.Tail(path.back(), last, lastUp, lastDown);
    auto [down, firstDown] = layer.Track(Reversed(path), lastDown, std::nullopt, sharedBack);
    const auto near = layer.Tail(path.front(), Opposite(first), firstDown, firstUp);
    // A line's level is its first section's; a turned line changes level on
    // its curves.
    TransitLine line{.stations = {firstStation, lastStation},
                     .level = static_cast<std::uint8_t>(first[0] != 0 ? 0 : 1)};
    line.stops.push_back(PlatformStop(guideway, firstStation, 0, up.front().segment, true));
    line.cycle = up;
    line.stops.push_back(PlatformStop(guideway, lastStation, static_cast<std::uint32_t>(line.cycle.size()) - 1,
                                      up.back().segment, false));
    line.cycle.push_back({far[0], true});
    line.stops.push_back({.move = static_cast<std::uint32_t>(line.cycle.size()) - 1,
                          .atMm = LengthOf(guideway, far[0]), .platform = kNoPlatform});
    line.cycle.push_back({far[1], true});
    line.cycle.push_back({far[2], true});
    line.stops.push_back(PlatformStop(guideway, lastStation, static_cast<std::uint32_t>(line.cycle.size()) - 1,
                                      far[2], false));
    line.cycle.insert(line.cycle.end(), down.begin(), down.end());
    line.stops.push_back(PlatformStop(guideway, firstStation, static_cast<std::uint32_t>(line.cycle.size()) - 1,
                                      down.back().segment, false));
    line.cycle.push_back({near[0], true});
    line.stops.push_back({.move = static_cast<std::uint32_t>(line.cycle.size()) - 1,
                          .atMm = LengthOf(guideway, near[0]), .platform = kNoPlatform});
    line.cycle.push_back({near[1], true});
    line.cycle.push_back({near[2], true});
    city.lines.push_back(std::move(line));
    AddCrossings(guideway, firstNew);
    return static_cast<std::uint32_t>(city.lines.size() - 1u);
}

}  // namespace mechapunk::sim
