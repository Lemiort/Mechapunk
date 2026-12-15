#include "mechapunk/sim/Guideway.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <tuple>
#include <vector>

namespace mechapunk::sim {

namespace {

// One sample of a curve in double millimetres.
struct Vec3 {
    double x{}, y{}, z{};
};

// Curves are sampled in 64 straight pieces everywhere the guideway measures
// or draws them: LayLength sums them, PoseAt interpolates between them, and
// both get the same numbers from the same saved integers.
constexpr int kCurveSamples = 64;

Vec3 To(const TrackPoint& point) {
    return {static_cast<double>(point.x), static_cast<double>(point.y),
            static_cast<double>(point.z)};
}

TrackPoint ToPoint(const Vec3& point) {
    return {static_cast<std::int32_t>(std::llround(point.x)),
            static_cast<std::int32_t>(std::llround(point.y)),
            static_cast<std::int32_t>(std::llround(point.z))};
}

// The cubic Bézier at t, in its Bernstein form.
Vec3 BezierAt(const Vec3& a, const Vec3& c1, const Vec3& c2, const Vec3& b,
              double t) {
    const double u = 1.0 - t;
    const double w0 = u * u * u;
    const double w1 = 3.0 * u * u * t;
    const double w2 = 3.0 * u * t * t;
    const double w3 = t * t * t;
    return {w0 * a.x + w1 * c1.x + w2 * c2.x + w3 * b.x,
            w0 * a.y + w1 * c1.y + w2 * c2.y + w3 * b.y,
            w0 * a.z + w1 * c1.z + w2 * c2.z + w3 * b.z};
}

std::vector<Vec3> BezierSamples(const Vec3& a, const Vec3& c1, const Vec3& c2,
                                const Vec3& b) {
    std::vector<Vec3> samples;
    samples.reserve(kCurveSamples + 1);
    for (int index = 0; index <= kCurveSamples; ++index) {
        samples.push_back(
            BezierAt(a, c1, c2, b, static_cast<double>(index) / kCurveSamples));
    }
    return samples;
}

double Distance(const Vec3& a, const Vec3& b) {
    const double dx = b.x - a.x;
    const double dy = b.y - a.y;
    const double dz = b.z - a.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// The two control points of a cubic Bézier whose curve is a straight line.
void StraightControls(const Vec3& a, const Vec3& b, Vec3& c1, Vec3& c2) {
    c1 = {a.x + (b.x - a.x) / 3.0, a.y + (b.y - a.y) / 3.0,
          a.z + (b.z - a.z) / 3.0};
    c2 = {a.x + (b.x - a.x) * 2.0 / 3.0, a.y + (b.y - a.y) * 2.0 / 3.0,
          a.z + (b.z - a.z) * 2.0 / 3.0};
}

}  // namespace

std::uint32_t LayLength(TrackPoint a, TrackPoint c1, TrackPoint c2,
                        TrackPoint b) {
    const std::vector<Vec3> samples =
        BezierSamples(To(a), To(c1), To(c2), To(b));
    double total = 0.0;
    for (std::size_t index = 1; index < samples.size(); ++index) {
        total += Distance(samples[index - 1], samples[index]);
    }
    return static_cast<std::uint32_t>(std::llround(total));
}

TrackSegment Straight(const Guideway& guideway, TrackEnd from, TrackEnd to) {
    const Vec3 a = To(guideway.nodes[from.node]);
    const Vec3 b = To(guideway.nodes[to.node]);
    Vec3 c1, c2;
    StraightControls(a, b, c1, c2);
    const TrackPoint start = ToPoint(a);
    const TrackPoint end = ToPoint(b);
    TrackSegment segment;
    segment.from = from;
    segment.to = to;
    segment.control1 = ToPoint(c1);
    segment.control2 = ToPoint(c2);
    segment.lengthMm =
        LayLength(start, segment.control1, segment.control2, end);
    segment.metersPerMinute = 500;  // Straight track, TrackSegment's default.
    return segment;
}

TrackSegment QuarterArc(const Guideway& guideway, TrackEnd from, TrackEnd to,
                        std::int32_t radiusMm,
                        std::array<std::int32_t, 2> incoming,
                        std::array<std::int32_t, 2> outgoing) {
    const Vec3 a = To(guideway.nodes[from.node]);
    const Vec3 b = To(guideway.nodes[to.node]);
    // The handles leave the tangent points along the direction of travel:
    // the arc comes in along `incoming` and leaves along `outgoing`, and
    // each handle is kHandleFraction of the radius long.
    const double handle = kHandleFraction * static_cast<double>(radiusMm);
    const auto along = [](const Vec3& point,
                          const std::array<std::int32_t, 2>& direction,
                          double length) {
        return Vec3{point.x + static_cast<double>(direction[0]) * length,
                    point.y,
                    point.z + static_cast<double>(direction[1]) * length};
    };
    const Vec3 c1 = along(a, incoming, handle);
    const Vec3 c2 = along(b, outgoing, -handle);
    const TrackPoint start = ToPoint(a);
    const TrackPoint end = ToPoint(b);
    TrackSegment segment;
    segment.from = from;
    segment.to = to;
    segment.control1 = ToPoint(c1);
    segment.control2 = ToPoint(c2);
    segment.lengthMm =
        LayLength(start, segment.control1, segment.control2, end);
    segment.metersPerMinute = kCurveMetersPerMinute;
    return segment;
}

TrackPose PoseAt(const Guideway& guideway, TrackMove move, double mm) {
    const TrackSegment& segment = guideway.segments[move.segment];
    const std::vector<Vec3> samples = BezierSamples(
        To(guideway.nodes[segment.from.node]), To(segment.control1),
        To(segment.control2), To(guideway.nodes[segment.to.node]));
    // Arc length along the sample polyline; the saved lengthMm is this sum
    // rounded, so the two agree within a millimetre.
    std::vector<double> along(samples.size(), 0.0);
    for (std::size_t index = 1; index < samples.size(); ++index) {
        along[index] =
            along[index - 1] + Distance(samples[index - 1], samples[index]);
    }
    const double span = along.back();
    // Measured from the end the move travels away from.
    double target = std::clamp(mm, 0.0, span);
    if (!move.forward) {
        target = span - target;
    }
    // The piece that holds `target`.
    std::size_t piece = static_cast<std::size_t>(
        std::upper_bound(along.begin(), along.end(), target) - along.begin());
    if (piece == 0) {
        piece = 1;
    }
    if (piece >= samples.size()) {
        piece = samples.size() - 1;  // `target` is the move's far end.
    }
    // Zero-length pieces (a degenerate curve) are walked over backwards.
    while (piece > 1 && along[piece] == along[piece - 1]) {
        --piece;
    }
    const Vec3& p0 = samples[piece - 1];
    const Vec3& p1 = samples[piece];
    const double pieceLength = along[piece] - along[piece - 1];
    const double fraction =
        pieceLength > 0.0 ? (target - along[piece - 1]) / pieceLength : 0.0;
    Vec3 position{p0.x + (p1.x - p0.x) * fraction,
                  p0.y + (p1.y - p0.y) * fraction,
                  p0.z + (p1.z - p0.z) * fraction};
    // The tangent of the polyline piece, as a unit vector in the move's
    // direction of travel.
    Vec3 tangent{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
    const double norm = std::sqrt(
        tangent.x * tangent.x + tangent.y * tangent.y + tangent.z * tangent.z);
    if (norm > 0.0) {
        tangent = {tangent.x / norm, tangent.y / norm, tangent.z / norm};
    } else {
        tangent = {1.0, 0.0, 0.0};  // A degenerate curve has no direction.
    }
    if (!move.forward) {
        tangent = {-tangent.x, -tangent.y, -tangent.z};
    }
    // TrackPose is in meters.
    return {position.x / 1000.0, position.y / 1000.0, position.z / 1000.0,
            tangent.x,           tangent.y,           tangent.z};
}

std::vector<TrackMove> NextMoves(const Guideway& guideway, TrackMove move) {
    const TrackSegment& arrived = guideway.segments[move.segment];
    const std::uint32_t node =
        move.forward ? arrived.to.node : arrived.from.node;
    const NodeSide arrival = move.forward ? arrived.to.side : arrived.from.side;
    // A vehicle leaves through the other side; the way back is never offered.
    const NodeSide other = arrival == NodeSide::A ? NodeSide::B : NodeSide::A;
    std::vector<TrackMove> moves;
    for (std::uint32_t index = 0; index < guideway.segments.size(); ++index) {
        const TrackSegment& segment = guideway.segments[index];
        if (segment.from.node == node && segment.from.side == other) {
            moves.push_back({index, true});
        }
        if (segment.to.node == node && segment.to.side == other) {
            moves.push_back({index, false});
        }
    }
    return moves;  // In segment order.
}

TrackMove Reversed(TrackMove move) { return {move.segment, !move.forward}; }

TrackPose PoseOnCycle(const Guideway& guideway, const std::vector<TrackMove>& cycle,
                      std::uint32_t move, double alongMm, double offsetMm, bool wrap) {
    const auto length = [&](std::uint32_t index) {
        return static_cast<double>(guideway.segments[cycle[index].segment].lengthMm);
    };
    const auto count = static_cast<std::uint32_t>(cycle.size());
    // Straight on past a move's end along its tangent there.
    const auto onward = [&](std::uint32_t index, double atMm, double beyondMm) {
        TrackPose pose = PoseAt(guideway, cycle[index], atMm);
        pose.x += pose.dx * beyondMm / 1000.0;
        pose.y += pose.dy * beyondMm / 1000.0;
        pose.z += pose.dz * beyondMm / 1000.0;
        return pose;
    };
    const auto turnsBack = [&](const TrackPose& end, const TrackPose& start) {
        return (end.dx * start.dx) + (end.dy * start.dy) + (end.dz * start.dz) < 0.0;
    };
    double mm = alongMm + offsetMm;
    std::uint32_t at = move;
    for (std::uint32_t steps = 0; steps < count && mm > length(at); ++steps) {
        const std::uint32_t next = (at + 1) % count;
        if (!wrap && next == 0) {
            return onward(at, length(at), mm - length(at));
        }
        if (turnsBack(PoseAt(guideway, cycle[at], length(at)), PoseAt(guideway, cycle[next], 0.0))) {
            return onward(at, length(at), mm - length(at));
        }
        mm -= length(at);
        at = next;
    }
    for (std::uint32_t steps = 0; steps < count && mm < 0.0; ++steps) {
        const std::uint32_t previous = (at + count - 1) % count;
        if (!wrap && at == 0) {
            return onward(at, 0.0, mm);
        }
        const TrackPose arrived = PoseAt(guideway, cycle[previous], length(previous));
        if (turnsBack(arrived, PoseAt(guideway, cycle[at], 0.0))) {
            // Behind a train that has turned lies the tail it backed out of:
            // on along the arriving move past the node, travelling back
            // toward it.
            TrackPose pose = onward(previous, length(previous), -mm);
            pose.dx = -pose.dx;
            pose.dy = -pose.dy;
            pose.dz = -pose.dz;
            return pose;
        }
        at = previous;
        mm += length(at);
    }
    return PoseAt(guideway, cycle[at], mm);
}

std::optional<std::vector<TrackMove>> FindPath(const Guideway& guideway,
                                               TrackMove start,
                                               std::uint32_t targetSegment) {
    if (start.segment == targetSegment) {
        return std::vector<TrackMove>{start};  // Already running along it.
    }
    // Dijkstra over moves; move index 2 * segment + (forward ? 0 : 1). Only
    // saved integers and fixed orders decide the result: the queue breaks
    // ties by segment index, then forward before reversed.
    const auto index = [](TrackMove m) {
        return 2u * m.segment + (m.forward ? 0u : 1u);
    };
    const auto decode = [](std::uint32_t moveIndex) {
        return TrackMove{moveIndex / 2U, moveIndex % 2U == 0U};
    };
    const std::size_t count = guideway.segments.size() * 2;
    // Distances are whole millimetres; uint64 so a long line cannot overflow.
    constexpr std::uint64_t kUnreached =
        std::numeric_limits<std::uint64_t>::max();
    std::vector<std::uint64_t> best(count, kUnreached);
    // The move this move came from, or the seed mark for the moves that leave
    // `start`; only reached moves are read.
    std::vector<std::uint32_t> cameFrom(count, UINT32_MAX);
    std::vector<bool> seeded(count, false);
    // (distance in mm, segment index, forward) as a min-heap.
    using Entry = std::tuple<std::uint64_t, std::uint32_t, bool>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> queue;
    for (const TrackMove& move : NextMoves(guideway, start)) {
        const std::uint32_t moveIndex = index(move);
        const std::uint64_t cost = guideway.segments[move.segment].lengthMm;
        if (cost < best[moveIndex]) {
            best[moveIndex] = cost;
            cameFrom[moveIndex] = UINT32_MAX;
            seeded[moveIndex] = true;
            queue.emplace(cost, move.segment, move.forward);
        }
    }
    std::vector<bool> settled(count, false);
    while (!queue.empty()) {
        const auto [cost, segment, forward] = queue.top();
        queue.pop();
        const std::uint32_t moveIndex = 2U * segment + (forward ? 0U : 1U);
        if (settled[moveIndex]) {
            continue;
        }
        settled[moveIndex] = true;
        if (segment == targetSegment) {
            std::vector<TrackMove> chain;
            std::uint32_t cursor = moveIndex;
            while (true) {
                chain.push_back(decode(cursor));
                if (seeded[cursor]) {
                    break;
                }
                cursor = cameFrom[cursor];
            }
            std::reverse(chain.begin(), chain.end());
            return chain;
        }
        for (const TrackMove& next : NextMoves(guideway, decode(moveIndex))) {
            const std::uint32_t nextIndex = index(next);
            const std::uint64_t via =
                cost + guideway.segments[next.segment].lengthMm;
            if (!settled[nextIndex] && via < best[nextIndex]) {
                best[nextIndex] = static_cast<std::uint32_t>(via);
                cameFrom[nextIndex] = moveIndex;
                seeded[nextIndex] = false;
                queue.emplace(via, next.segment, next.forward);
            }
        }
    }
    return std::nullopt;  // The target segment is unreachable without
                          // reversing.
}

}  // namespace mechapunk::sim
