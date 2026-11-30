// Edits to a laid guideway that keep every line's moves pointing at the
// right segments (task N): erasing segments, which renumbers the rest, and
// splitting one in two at a node, which renumbers nothing.

#include <algorithm>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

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
        // A depot way over an erased segment goes; the line lays it again.
        const bool broken = std::ranges::any_of(line.fromDepot, [&](const std::vector<TrackMove>& way) {
            return std::ranges::any_of(way, [&](const TrackMove& move) { return segmentTo.at(move.segment) == kGone; });
        });
        if (broken) {
            line.fromDepot.clear();
        }
        for (auto& way : line.fromDepot) {
            for (TrackMove& move : way) {
                move.segment = segmentTo.at(move.segment);
            }
        }
    }
    guideway.nodes = std::move(nodes);
    guideway.segments = std::move(kept);
    guideway.crossings = std::move(crossings);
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
        // A depot way over the split segment runs over both parts.
        for (auto& way : line.fromDepot) {
            std::vector<TrackMove> split;
            for (const TrackMove& step : way) {
                if (step.segment != segment) {
                    split.push_back(step);
                } else if (step.forward) {
                    split.push_back(step);
                    split.push_back({.segment = second, .forward = true});
                } else {
                    split.push_back({.segment = second, .forward = false});
                    split.push_back(step);
                }
            }
            way = std::move(split);
        }
    }
    return middle;
}

}  // namespace mechapunk::sim
