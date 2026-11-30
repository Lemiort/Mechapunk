// N8b (task N): a line's depot track, laid by the simulation. A depot is a
// one-floor building on the line's street whose roof holds a shed: one siding
// per train across the line, a throat where they meet, a lead track on to the
// line and a curve of 8.5 m onto its up track, joined there by a switch. The
// geometry is the one the view drew before (CityDepots.cpp), measured in the
// frame of the line's first station: `along` the way its up track leaves the
// station, `left` across it (the up track runs 1.8 m to the right).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

namespace {

// Plots around an intersection, in the view's order, and how far their middles
// stand from it: half a street, a pavement and half a building.
constexpr std::array<std::array<int, 2>, 4> kQuadrants{{{1, 1}, {-1, 1}, {1, -1}, {-1, -1}}};
constexpr double kPlotOffsetXMm = 19600.0;
constexpr double kPlotOffsetZMm = 17600.0;
// A building's footprint: 26 m along x, 22 m along z.
constexpr double kFootprintXMm = 26000.0;
constexpr double kFootprintZMm = 22000.0;
// On the roof, across the line from its middle on the depot's side.
constexpr double kCurveRadiusDepotMm = 8500.0;
constexpr double kThroatMm = 11000.0;
constexpr double kSidingsFromMm = 19000.0;
constexpr double kSidingsToMm = 46500.0;
constexpr double kSidingInsetMm = 2500.0;
constexpr double kSidingSpacingMm = 4200.0;

using Step = std::array<std::int32_t, 2>;

}  // namespace

std::array<double, 2> PlotCenterMm(const City& city, const Building& building) {
    std::size_t slot = 0;
    for (const Building& other : city.buildings) {
        if (other.entrance == building.entrance && other.id < building.id) {
            ++slot;
        }
    }
    const auto quadrant = kQuadrants.at(slot % kQuadrants.size());
    const double ring = slot < kQuadrants.size() ? 1.0 : 3.0;
    const CityNode& node = city.nodes.at(building.entrance.value);
    return {(node.x * 1000.0) + (quadrant[0] * kPlotOffsetXMm * ring),
            (node.z * 1000.0) + (quadrant[1] * kPlotOffsetZMm * ring)};
}

void TakeUpDepotTrack(City& city, std::uint32_t line) {
    TransitLine& saved = city.lines.at(line);
    Guideway& guideway = city.guideway;
    std::vector<bool> inCycle(guideway.segments.size(), false);
    for (const TransitLine& each : city.lines) {
        for (const TrackMove& move : each.cycle) {
            inCycle[move.segment] = true;
        }
    }
    // The track laid for the depot: each way's siding, its link to the throat,
    // the lead and the curve; and the junction the curve met.
    std::vector<std::uint32_t> erase;
    std::optional<std::uint32_t> joint;
    for (const auto& way : saved.fromDepot) {
        for (std::size_t step = 0; step < way.size() && step < 4; ++step) {
            if (!std::ranges::contains(erase, way[step].segment)) {
                erase.push_back(way[step].segment);
            }
        }
        if (way.size() >= 4) {
            joint = guideway.segments[way[3].segment].to.node;
        }
    }
    saved.fromDepot.clear();
    if (joint) {
        // What else meets the junction off any cycle: the straight laid on to it
        // past the end of the up track (erased), or the two halves of a stub the
        // junction split (joined again).
        std::vector<std::uint32_t> rest;
        for (std::uint32_t segment = 0; segment != guideway.segments.size(); ++segment) {
            const TrackSegment& piece = guideway.segments[segment];
            if ((piece.from.node == *joint || piece.to.node == *joint) && !std::ranges::contains(erase, segment)) {
                rest.push_back(segment);
            }
        }
        const auto offCycle = [&](std::uint32_t segment) { return !inCycle[segment]; };
        if (rest.size() == 1 && offCycle(rest[0])) {
            erase.push_back(rest[0]);
        } else if (rest.size() == 2 && std::ranges::all_of(rest, offCycle)) {
            const bool firstEnds = guideway.segments[rest[0]].to.node == *joint;
            const std::uint32_t first = firstEnds ? rest[0] : rest[1];
            const std::uint32_t second = firstEnds ? rest[1] : rest[0];
            if (guideway.segments[first].to.node == *joint && guideway.segments[second].from.node == *joint) {
                guideway.segments[first] =
                    Straight(guideway, guideway.segments[first].from, guideway.segments[second].to);
                erase.push_back(second);
            }
        }
    }
    EraseSegments(guideway, city.lines, erase);
}

void LayDepotTrack(City& city, std::uint32_t line) {
    TransitLine& saved = city.lines.at(line);
    saved.fromDepot.clear();
    const Building* depot = saved.depot.IsValid() ? city.FindBuilding(saved.depot) : nullptr;
    if (depot == nullptr || saved.cycle.empty()) {
        return;
    }
    Guideway& guideway = city.guideway;
    // The frame: the first station's middle, and the way its up track leaves.
    const TrackSegment& first = guideway.segments.at(saved.cycle.front().segment);
    const TrackPoint& start = guideway.nodes.at(first.from.node);
    const TrackPoint& next = guideway.nodes.at(first.to.node);
    const Step along{(next.x > start.x) - (next.x < start.x), (next.z > start.z) - (next.z < start.z)};
    if ((along[0] != 0) == (along[1] != 0)) {
        return;  // The cycle does not leave the station along a street.
    }
    const Step left{along[1], -along[0]};
    const CityNode& station = city.nodes.at(city.stations.at(saved.stations.front()).node.value);
    const double ox = station.x * 1000.0;
    const double oz = station.z * 1000.0;
    const std::int32_t deck = start.y;
    const auto point = [&](double meters, double across) {
        return TrackPoint{.x = static_cast<std::int32_t>(std::lround(ox + (along[0] * meters) + (left[0] * across))),
                          .y = deck,
                          .z = static_cast<std::int32_t>(std::lround(oz + (along[1] * meters) + (left[1] * across)))};
    };
    // Where the depot stands, in the frame.
    const CityNode& entrance = city.nodes.at(depot->entrance.value);
    const auto plot = PlotCenterMm(city, *depot);
    const double corner = ((entrance.x * 1000.0 - ox) * along[0]) + ((entrance.z * 1000.0 - oz) * along[1]);
    const double offsetAlong = ((plot[0] - entrance.x * 1000.0) * along[0]) + ((plot[1] - entrance.z * 1000.0) * along[1]);
    const double offsetAcross = ((plot[0] - entrance.x * 1000.0) * left[0]) + ((plot[1] - entrance.z * 1000.0) * left[1]);
    const double at = corner + offsetAlong;
    const double alongSign = at < corner ? -1.0 : 1.0;
    const double acrossSign = offsetAcross < 0.0 ? -1.0 : 1.0;
    const double half = (along[0] != 0 ? kFootprintXMm : kFootprintZMm) * 0.5;
    const double lead = at + (alongSign * (half - kSidingInsetMm));
    const std::uint32_t trains = [&] {
        const Timetable table(guideway, city.lines);
        return std::max<std::uint32_t>(1, table.ProfileOf(line).trains);
    }();
    // The junction on the up track, and the up track's straight pieces through it.
    const double junction = lead - (alongSign * kCurveRadiusDepotMm);
    const TrackPoint joint = point(junction, -static_cast<double>(kTrackOffsetMm));
    const auto onSegment = [&](std::uint32_t segment, const TrackPoint& p) {
        const TrackSegment& piece = guideway.segments[segment];
        if (piece.metersPerMinute == kCurveMetersPerMinute) {
            return false;
        }
        const TrackPoint& a = guideway.nodes[piece.from.node];
        const TrackPoint& b = guideway.nodes[piece.to.node];
        const double dx = b.x - a.x;
        const double dz = b.z - a.z;
        const double length = std::hypot(dx, dz);
        const double t = (((p.x - a.x) * dx) + ((p.z - a.z) * dz)) / (length * length);
        const double across = std::abs(((p.x - a.x) * dz) - ((p.z - a.z) * dx)) / length;
        return a.y == p.y && across <= 50.0 && t >= 0.0 && t <= 1.0;
    };
    // The up track's pieces of this line beside the first station's street:
    // its cycle's straight moves and the stubs off them, on the right of along.
    std::vector<std::uint32_t> upTrack;
    const auto beside = [&](const TrackPoint& p) {
        const double across = ((p.x - ox) * left[0]) + ((p.z - oz) * left[1]);
        return std::abs(across + kTrackOffsetMm) <= 50.0 && p.y == deck;
    };
    for (std::uint32_t segment = 0; segment != guideway.segments.size(); ++segment) {
        const TrackSegment& piece = guideway.segments[segment];
        if (piece.metersPerMinute != kCurveMetersPerMinute && beside(guideway.nodes[piece.from.node]) &&
            beside(guideway.nodes[piece.to.node])) {
            upTrack.push_back(segment);
        }
    }
    // The junction's node: an end of a piece, a node splitting the piece it
    // lies on, or - past the end of the up track - a new node with a straight
    // on from the up track's last node there.
    std::optional<std::uint32_t> jointNode;
    for (std::uint32_t node = 0; node != guideway.nodes.size() && !jointNode; ++node) {
        const TrackPoint& there = guideway.nodes[node];
        if (std::abs(there.x - joint.x) <= 50 && std::abs(there.z - joint.z) <= 50 && there.y == deck) {
            jointNode = node;
        }
    }
    std::vector<std::uint32_t> extension;
    if (!jointNode) {
        for (const std::uint32_t segment : upTrack) {
            if (onSegment(segment, joint)) {
                jointNode = SplitSegment(guideway, city.lines, segment, joint);
                upTrack.push_back(static_cast<std::uint32_t>(guideway.segments.size() - 1));  // Its second part.
                break;
            }
        }
    }
    if (!jointNode) {
        // Past the end of the up track: on from its last node toward the joint.
        std::optional<std::uint32_t> endNode;
        double best = 0.0;
        for (const std::uint32_t segment : upTrack) {
            for (const std::uint32_t node : {guideway.segments[segment].from.node, guideway.segments[segment].to.node}) {
                const TrackPoint& p = guideway.nodes[node];
                const double m = ((p.x - ox) * along[0]) + ((p.z - oz) * along[1]);
                const double toward = (junction - m) * (junction < 0.0 ? -1.0 : 1.0);
                if (toward > 0.0 && (!endNode || toward < best)) {
                    endNode = node;
                    best = toward;
                }
            }
        }
        if (!endNode || best > 400000.0) {
            return;  // The up track does not run past the depot's street.
        }
        guideway.nodes.push_back(joint);
        jointNode = static_cast<std::uint32_t>(guideway.nodes.size() - 1);
        guideway.segments.push_back(Straight(guideway, {.node = *jointNode, .side = NodeSide::A},
                                             {.node = *endNode, .side = NodeSide::B}));
        extension.push_back(static_cast<std::uint32_t>(guideway.segments.size() - 1));
        upTrack.push_back(extension.back());
    }
    // From the joint along the up track to the first platform: each step the
    // piece from the current node that brings it nearer the station.
    const std::uint32_t platformNode = first.from.node;
    std::vector<TrackMove> toPlatform;
    for (std::uint32_t current = *jointNode; current != platformNode;) {
        const TrackPoint& here = guideway.nodes[current];
        const double m = ((here.x - ox) * along[0]) + ((here.z - oz) * along[1]);
        std::optional<TrackMove> step;
        std::uint32_t reached = current;
        for (const std::uint32_t segment : upTrack) {
            const TrackSegment& piece = guideway.segments[segment];
            const bool forward = piece.from.node == current;
            if (!forward && piece.to.node != current) {
                continue;
            }
            const std::uint32_t other = forward ? piece.to.node : piece.from.node;
            const TrackPoint& there = guideway.nodes[other];
            const double n = ((there.x - ox) * along[0]) + ((there.z - oz) * along[1]);
            if (std::abs(n) < std::abs(m)) {
                step = TrackMove{.segment = segment, .forward = forward};
                reached = other;
                break;
            }
        }
        if (!step || toPlatform.size() > guideway.segments.size()) {
            return;  // No way along the up track: leave the depot unjoined.
        }
        toPlatform.push_back(*step);
        current = reached;
    }
    // The side of the joint the curve arrives at: the other one than the side
    // the train leaves by.
    NodeSide leaves = NodeSide::A;
    if (!toPlatform.empty()) {
        const TrackSegment& out = guideway.segments[toPlatform.front().segment];
        leaves = toPlatform.front().forward ? out.from.side : out.to.side;
    }
    const NodeSide arrives = leaves == NodeSide::A ? NodeSide::B : NodeSide::A;
    // The curve, the lead and the throat.
    const auto node = [&](const TrackPoint& p) {
        guideway.nodes.push_back(p);
        return static_cast<std::uint32_t>(guideway.nodes.size() - 1);
    };
    const auto straight = [&](std::uint32_t from, std::uint32_t to) {
        guideway.segments.push_back(Straight(guideway, {.node = from, .side = NodeSide::A},
                                             {.node = to, .side = NodeSide::B}));
        return static_cast<std::uint32_t>(guideway.segments.size() - 1);
    };
    const std::uint32_t curveEnd =
        node(point(lead, -static_cast<double>(kTrackOffsetMm) + (acrossSign * kCurveRadiusDepotMm)));
    const std::uint32_t throat = node(point(lead, acrossSign * kThroatMm));
    const std::uint32_t leadTrack = straight(throat, curveEnd);
    const Step outOfDepot{static_cast<std::int32_t>(-acrossSign) * left[0], static_cast<std::int32_t>(-acrossSign) * left[1]};
    const Step ontoLine{static_cast<std::int32_t>(-alongSign) * along[0], static_cast<std::int32_t>(-alongSign) * along[1]};
    guideway.segments.push_back(QuarterArc(guideway, {.node = curveEnd, .side = NodeSide::A},
                                           {.node = *jointNode, .side = arrives},
                                           static_cast<std::int32_t>(kCurveRadiusDepotMm), outOfDepot, ontoLine));
    const auto curve = static_cast<std::uint32_t>(guideway.segments.size() - 1);
    // One siding per train, squeezed when there are many, from the lead end
    // of the building back toward its other end.
    const double spacing = trains > 1 ? std::min(kSidingSpacingMm, 2.0 * (half - kSidingInsetMm) /
                                                                        static_cast<double>(trains - 1))
                                       : 0.0;
    for (std::uint32_t train = 0; train != trains; ++train) {
        const double siding = lead - (alongSign * spacing * train);
        const std::uint32_t end = node(point(siding, acrossSign * kSidingsToMm));
        const std::uint32_t switchNode = node(point(siding, acrossSign * kSidingsFromMm));
        std::vector<TrackMove> way{{.segment = straight(end, switchNode), .forward = true},
                                   {.segment = straight(switchNode, throat), .forward = true},
                                   {.segment = leadTrack, .forward = true},
                                   {.segment = curve, .forward = true}};
        way.insert(way.end(), toPlatform.begin(), toPlatform.end());
        saved.fromDepot.push_back(std::move(way));
    }
    (void)extension;
}

}  // namespace mechapunk::sim
