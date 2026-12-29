// REQ-314
// Straight track along a street that dives and climbs: see `LayRun` in
// TrackLaying.hpp. The heights at crossings come from `DeckAt` (Centre.hpp).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

namespace {

// A stretch at one height, in millimetres from the run's start.
struct Level {
    std::int32_t from{}, to{}, y{};
};

// A vertical curve between level track and a slope: a parabola, which a cubic
// Bézier draws exactly. `levelFirst`: it starts level and ends on the slope.
TrackSegment Ease(const Guideway& guideway, std::uint32_t from, std::uint32_t to, bool levelFirst) {
    TrackSegment segment = Straight(guideway, {.node = from, .side = NodeSide::A}, {.node = to, .side = NodeSide::B});
    const TrackPoint& a = guideway.nodes[from];
    const TrackPoint& b = guideway.nodes[to];
    const std::int32_t third = (b.y - a.y) / 3;
    segment.control1.y = levelFirst ? a.y : a.y + (2 * third);
    segment.control2.y = levelFirst ? b.y - (2 * third) : b.y;
    segment.lengthMm = LayLength(a, segment.control1, segment.control2, b);
    return segment;
}

}  // namespace

std::vector<std::uint32_t> LayRun(const City& city, Guideway& guideway, std::uint32_t from,
                                  std::uint32_t to) {
    const TrackPoint a = guideway.nodes[from];
    const TrackPoint b = guideway.nodes[to];
    const bool alongX = std::abs(b.x - a.x) > std::abs(b.z - a.z);
    const std::int32_t reach = alongX ? b.x - a.x : b.z - a.z;
    const std::int32_t length = std::abs(reach);
    const std::int32_t sign = reach < 0 ? -1 : 1;

    std::vector<Level> levels{{.from = 0, .to = 0, .y = a.y}};
    if (city.centre) {
        for (const CityNode& node : city.nodes) {
            const std::int32_t across = std::abs(alongX ? (node.z * 1000) - a.z : (node.x * 1000) - a.x);
            const std::int32_t along = sign * (alongX ? (node.x * 1000) - a.x : (node.z * 1000) - a.z);
            if (across <= kTrackOffsetMm && along >= 0 && along <= length) {
                levels.push_back({.from = std::max(0, along - kLevelAtCrossingMm),
                                  .to = std::min(length, along + kLevelAtCrossingMm),
                                  .y = DeckAt(city, node, alongX)});
            }
        }
    }
    levels.push_back({.from = length, .to = length, .y = b.y});
    std::ranges::stable_sort(levels, {}, &Level::from);

    std::vector<std::uint32_t> run;
    std::uint32_t at = from;
    const auto add = [&](TrackSegment segment) {
        guideway.segments.push_back(segment);
        run.push_back(static_cast<std::uint32_t>(guideway.segments.size() - 1U));
        at = segment.to.node;
    };
    const auto straightTo = [&](std::uint32_t node) {
        add(Straight(guideway, {.node = at, .side = NodeSide::A}, {.node = node, .side = NodeSide::B}));
    };
    const auto nodeAt = [&](std::int32_t along, std::int32_t y) {
        TrackPoint point = a;
        (alongX ? point.x : point.z) += sign * along;
        point.y = y;
        guideway.nodes.push_back(point);
        return static_cast<std::uint32_t>(guideway.nodes.size() - 1U);
    };
    for (std::size_t index = 1; index != levels.size(); ++index) {
        const Level& low = levels[index - 1];
        const Level& high = levels[index];
        if (low.y == high.y) {
            continue;  // Level on: no node needed.
        }
        // Rise over the length less one ease: each ease climbs half its share.
        const std::int32_t slope = high.from - low.to;
        const std::int32_t ease = std::min(kRampEaseMm, slope / 3);
        const std::int32_t climb = high.y - low.y;
        const auto eased = static_cast<std::int32_t>(
            std::lround(static_cast<double>(climb) * ease / (2.0 * (slope - ease))));
        if (low.to > 0) {
            straightTo(nodeAt(low.to, low.y));
        }
        const std::uint32_t steepFrom = nodeAt(low.to + ease, low.y + eased);
        add(Ease(guideway, at, steepFrom, true));
        straightTo(nodeAt(high.from - ease, high.y - eased));
        add(Ease(guideway, at, high.from == length ? to : nodeAt(high.from, high.y), false));
    }
    if (at != to) {
        straightTo(to);
    }
    return run;
}

}  // namespace mechapunk::sim
