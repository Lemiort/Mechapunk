// REQ-078
// The metro's guideway and lines, checked on load: what `ValidateGuideway`
// (declared in TrackLaying.hpp, called by `ValidateWorldState`) accepts of the
// city's track, its platforms and a line's cycle before a save may run on it.
//
// Moved out of Validation.cpp to keep the validation module inside the budget
// (the guide's recipe 1.6: a pure move of whole functions by topic into a new
// file, in its own module `guideway-validation`).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <utility>

#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

// The guideway and the metro lines: the graph the metro trains run on. Every
// index a segment's end, a crossing, a platform or a line's cycle names must
// exist, a saved length must be one a curve between those two nodes could have,
// and a line's cycle must be a walk that closes at the platform its first train
// starts from. A save that breaks any of this would send the timetable or the
// view past the end of an array or drive a train through a wall, so the load
// refuses it instead.

std::expected<void, std::string> ValidateGuideway(const City& city) {
    const auto fail = [](std::string message) {
        return std::unexpected(std::move(message));
    };
    const Guideway& guideway = city.guideway;
    const auto segmentCount = guideway.segments.size();
    // A segment's two ends name nodes that exist, and its laid length fits the
    // points it joins: a cubic Bézier is never shorter than the straight
    // between its ends (1 mm of rounding allowed), and never longer than that
    // straight doubled plus 1 m, which is further than the city's 15 m curves
    // and the laid tails in a line's ends measure.
    for (std::size_t index = 0; index != segmentCount; ++index) {
        const TrackSegment& segment = guideway.segments[index];
        if (segment.from.node >= guideway.nodes.size() ||
            segment.to.node >= guideway.nodes.size()) {
            return fail(std::format(
                "Track segment {} ends at node {} or {}, of only {} nodes",
                index, segment.from.node, segment.to.node,
                guideway.nodes.size()));
        }
        const TrackPoint& from = guideway.nodes[segment.from.node];
        const TrackPoint& to = guideway.nodes[segment.to.node];
        const double dx = static_cast<double>(from.x) -
                          static_cast<double>(to.x);
        const double dy = static_cast<double>(from.y) -
                          static_cast<double>(to.y);
        const double dz = static_cast<double>(from.z) -
                          static_cast<double>(to.z);
        const auto chordMm = static_cast<std::int64_t>(
            std::lround(std::sqrt(dx * dx + dy * dy + dz * dz)));
        const auto lengthMm = static_cast<std::int64_t>(segment.lengthMm);
        if (lengthMm < chordMm - 1) {
            return fail(std::format(
                "Track segment {} is {} mm long, less than the {} mm straight "
                "between its ends", index, lengthMm, chordMm));
        }
        if (lengthMm > 2 * chordMm + 1000) {
            return fail(std::format(
                "Track segment {} is {} mm long, more than twice the {} mm "
                "between its ends plus 1 m", index, lengthMm, chordMm));
        }
    }
    // A crossing names two segments of this guideway: the timetable holds the
    // pair as one block, so both must be track that is laid.
    for (std::size_t index = 0; index != guideway.crossings.size(); ++index) {
        const TrackCrossing& crossing = guideway.crossings[index];
        if (crossing.first >= segmentCount || crossing.second >= segmentCount) {
            return fail(std::format(
                "Track crossing {} names segment {} or {}, of only {} segments",
                index, crossing.first, crossing.second, segmentCount));
        }
    }
    // A platform stands on a segment of this guideway, within its length, and
    // belongs to a station of this city: a rider is walked to a platform of a
    // station that stands somewhere.
    for (std::size_t index = 0; index != guideway.platforms.size(); ++index) {
        const Platform& platform = guideway.platforms[index];
        if (platform.segment >= segmentCount) {
            return fail(std::format(
                "Platform {} stands on segment {}, which the guideway does "
                "not have", index, platform.segment));
        }
        if (platform.centerMm > guideway.segments[platform.segment].lengthMm) {
            return fail(std::format(
                "Platform {} is centred {} mm along a {} mm segment", index,
                platform.centerMm,
                guideway.segments[platform.segment].lengthMm));
        }
        if (platform.station >= city.stations.size()) {
            return fail(std::format(
                "Platform {} belongs to station {}, which the city does not "
                "have", index, platform.station));
        }
        // Platforms stand on straight, level track along a street.
        const TrackSegment& under = guideway.segments[platform.segment];
        if (under.from.node < guideway.nodes.size() && under.to.node < guideway.nodes.size()) {
            const TrackPoint& a = guideway.nodes[under.from.node];
            const TrackPoint& b = guideway.nodes[under.to.node];
            if (under.metersPerMinute == kCurveMetersPerMinute || a.y != b.y || (a.x != b.x && a.z != b.z)) {
                return fail(std::format("Platform {} stands on a curve, a ramp or a diagonal", index));
            }
        }
    }
    // Track passes a crossing over the street or below it, never through it, and
    // no straight piece is steeper than the ramps of the centre are laid. REQ-314
    for (std::uint32_t index = 0; index != segmentCount; ++index) {
        const TrackSegment& segment = guideway.segments[index];
        const TrackPoint& a = guideway.nodes[segment.from.node];
        const TrackPoint& b = guideway.nodes[segment.to.node];
        if (segment.metersPerMinute == kCurveMetersPerMinute) {
            continue;
        }
        constexpr int kSteps = 16;
        for (int step = 0; a.y != b.y && step <= kSteps; ++step) {
            const TrackPose pose = PoseAt(guideway, {.segment = index, .forward = true},
                                          static_cast<double>(segment.lengthMm) * step / kSteps);
            if (std::abs(pose.dy) * 1000.0 > (kSteepestPerMille + 1) * std::hypot(pose.dx, pose.dz)) {
                return fail(std::format("Track segment {} is steeper than {} in a thousand", index,
                                        kSteepestPerMille));
            }
        }
        constexpr std::int32_t kOverStreetMm = 5000;
        constexpr std::int32_t kUnderStreetMm = -6000;
        const auto clear = [&](std::int32_t y) { return y >= kOverStreetMm || y <= kUnderStreetMm; };
        const bool alongX = std::abs(b.x - a.x) > std::abs(b.z - a.z);
        for (const CityNode& node : city.nodes) {
            const std::int32_t across = alongX ? (node.z * 1000) - a.z : (node.x * 1000) - a.x;
            const std::int32_t along = alongX ? node.x * 1000 : node.z * 1000;
            const auto [low, high] = alongX ? std::minmax(a.x, b.x) : std::minmax(a.z, b.z);
            if (std::abs(across) > kTrackOffsetMm || along < low || along > high) {
                continue;
            }
            if (a.y != b.y || !clear(a.y)) {
                return fail(std::format("Track segment {} meets the street at crossing {}", index, node.id.value));
            }
        }
    }
    // No line turns at a station: a curve never rounds a station's corner.
    for (const TrackSegment& segment : guideway.segments) {
        if (segment.metersPerMinute != kCurveMetersPerMinute || segment.from.node >= guideway.nodes.size() ||
            segment.to.node >= guideway.nodes.size()) {
            continue;
        }
        const TrackPoint& a = guideway.nodes[segment.from.node];
        const TrackPoint& b = guideway.nodes[segment.to.node];
        for (const Station& station : city.stations) {
            if (station.node.value >= city.nodes.size()) {
                continue;
            }
            const CityNode& at = city.nodes[station.node.value];
            const auto near = [&](const TrackPoint& p) {
                return std::abs(p.x - (at.x * 1000)) <= kCurveRadiusMm + kTrackOffsetMm &&
                       std::abs(p.z - (at.z * 1000)) <= kCurveRadiusMm + kTrackOffsetMm;
            };
            if (near(a) && near(b)) {
                return fail(std::format("Track turns at {} station", station.name));
            }
        }
    }
    // A line is a round trip over this guideway: two stations or more, on a
    // level the guideway has a deck for, and a cycle of moves that runs on.
    for (std::size_t index = 0; index != city.lines.size(); ++index) {
        const TransitLine& line = city.lines[index];
        if (line.stations.size() < 2u) {
            return fail(std::format(
                "Metro line {} has {} stations, fewer than the two "
                "a line needs", index, line.stations.size()));
        }
        if (line.level >= kLevelDeckMm.size()) {
            return fail(std::format(
                "Metro line {} is on level {}, which the guideway has no deck "
                "for", index, line.level));
        }
        if (line.cycle.empty()) {
            return fail(std::format("Metro line {} has an empty cycle", index));
        }
        // Its depot ways run over segments this guideway has (step N8b).
        for (const auto& way : line.fromDepot) {
            for (const TrackMove& move : way) {
                if (move.segment >= segmentCount) {
                    return fail(std::format("Metro line {}'s depot way names segment {}, which the "
                                            "guideway does not have", index, move.segment));
                }
            }
        }
        // A line's depot is a depot building no other line has (step N8a).
        if (line.depot.IsValid()) {
            const Building* depot = city.FindBuilding(line.depot);
            if (depot == nullptr || !IsDepot(*depot)) {
                return fail(std::format("Metro line {}'s depot {} is no depot building", index,
                                        line.depot.value));
            }
            for (std::size_t other = 0; other != index; ++other) {
                if (city.lines[other].depot == line.depot) {
                    return fail(std::format("Metro lines {} and {} share depot {}", other, index,
                                            line.depot.value));
                }
            }
        }
        // A cycle move names a segment of this guideway before its continuity
        // and its stops can be read.
        for (std::size_t step = 0; step != line.cycle.size(); ++step) {
            if (line.cycle[step].segment >= segmentCount) {
                return fail(std::format(
                    "Metro line {}'s cycle move {} names segment {}, which the "
                    "guideway does not have", index, step,
                    line.cycle[step].segment));
            }
        }
        // A stop lies on a move of the cycle and within it, and the stops come
        // in cycle order: a train reaches them in the order they are saved.
        for (std::size_t stop = 0; stop != line.stops.size(); ++stop) {
            const LineStop& step = line.stops[stop];
            if (step.move >= line.cycle.size()) {
                return fail(std::format(
                    "Metro line {}'s stop {} stands at cycle move {}, which "
                    "the line does not have", index, stop, step.move));
            }
            if (step.atMm >
                guideway.segments[line.cycle[step.move].segment].lengthMm) {
                return fail(std::format(
                    "Metro line {}'s stop {} stands {} mm along a {} mm move",
                    index, stop, step.atMm,
                    guideway.segments[line.cycle[step.move].segment].lengthMm));
            }
            if (stop > 0) {
                const LineStop& previous = line.stops[stop - 1u];
                if (step.move < previous.move ||
                    (step.move == previous.move &&
                     step.atMm <= previous.atMm)) {
                    return fail(std::format(
                        "Metro line {}'s stop {} is not later in the "
                        "cycle than stop {}", index, stop, stop - 1u));
                }
            }
        }
        // Where the cycle may go on: a move leaves the node it arrives at
        // through the other side than it arrived by (see Guideway.hpp), and
        // `NextMoves` lists exactly those moves; the one exception is a
        // reversal stop, a saved stop with no platform that stands at the
        // far end of the move - the node the two moves meet - where the driver
        // changes ends and the train continues back over the segment it came
        // in on.
        const auto continues = [&](std::size_t step, std::size_t next) {
            const TrackMove& here = line.cycle[step];
            const auto onward = NextMoves(guideway, here);
            if (std::ranges::find(onward, line.cycle[next]) != onward.end()) {
                return true;
            }
            if (line.cycle[next] != Reversed(here)) {
                return false;
            }
            return std::ranges::any_of(line.stops, [&](const LineStop& stop) {
                return stop.move == step && stop.platform == kNoPlatform &&
                       stop.atMm == guideway.segments[here.segment].lengthMm;
            });
        };
        for (std::size_t step = 0; step + 1u != line.cycle.size(); ++step) {
            if (!continues(step, step + 1u)) {
                return fail(std::format(
                    "Metro line {}'s cycle move {} neither continues into move "
                    "{} nor reverses there", index, step, step + 1u));
            }
        }
        // The cycle is a round trip: it ends at the node its first move starts
        // at, so a train standing at the line's first platform got there the
        // way the timetable says it did.
        if (!continues(line.cycle.size() - 1u, 0u)) {
            return fail(std::format(
                "Metro line {}'s cycle does not end where it began: move "
                "{} does not meet move 0", index, line.cycle.size() - 1u));
        }
    }
    return {};
}

}  // namespace mechapunk::sim
