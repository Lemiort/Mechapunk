// REQ-075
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
#include <functional>
#include <optional>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Timetable.hpp"
#include "mechapunk/sim/TrackLaying.hpp"

namespace mechapunk::sim {

namespace {

// On the roof, across the line from its middle on the depot's side.
constexpr double kCurveRadiusDepotMm = 8500.0;
// The throat and the sidings are measured across the line from the street's
// centre line: 4400 mm more than before, how far the street line moved
// (6.6 m to 11 m). The curve radius, the inset and the spacing are measured
// along the plot and stay.
constexpr double kThroatMm = 15400.0;
constexpr double kSidingsFromMm = 23400.0;
constexpr double kSidingsToMm = 50900.0;
constexpr double kSidingInsetMm = 2500.0;
constexpr double kSidingSpacingMm = 4200.0;

using Step = std::array<std::int32_t, 2>;

}  // namespace

std::array<double, 2> PlotCenterMm(const City& city, const Building& building) {
    // A building stands on its lot (task X, step X5b1): the middle of the
    // lot's rectangle, in millimetres. Every building has a frontage (task
    // X, step X7c3: validation fails one without), so the lot is always
    // there to take; `LotRect` throws for a frontage that is no edge of the
    // city.
    const LandRect lot = LotRect(city, building.frontage, building.lotWidth,
                                 building.lotDepth);
    return {((lot.x0 + lot.x1) / 2.0) * 1000.0,
            ((lot.z0 + lot.z1) / 2.0) * 1000.0};
}

std::optional<Frontage> DepotFrontageAt(const City& city, const LandMap& land,
                                        std::uint32_t line, NodeId node) {
    // The line's axis as Metro derives it: a level 0 line is a row, the
    // others columns.
    const LineAxis axis =
        city.lines.at(line).level == 0 ? LineAxis::Row : LineAxis::Column;
    // Only the edges along the line's axis, so the depot faces the street
    // its trains run on (a row line's edges have equal z, a column line's
    // equal x).
    const std::function<bool(const CityEdge&)> alongLine =
        [&axis, &city](const CityEdge& edge) {
            // Not where the line dives below the centre: no track branches off
            // a ramp or a tunnel. REQ-314
            const bool alongX = axis == LineAxis::Row;
            const std::int32_t deck = kLevelDeckMm[alongX ? 0 : 1];
            if (DeckAt(city, city.nodes[edge.from.value], alongX) != deck ||
                DeckAt(city, city.nodes[edge.to.value], alongX) != deck) {
                return false;
            }
            return axis == LineAxis::Row
                       ? city.nodes[edge.from.value].z ==
                             city.nodes[edge.to.value].z
                       : city.nodes[edge.from.value].x ==
                             city.nodes[edge.to.value].x;
        };
    // The lot a depot is raised with: a building's default lot, which
    // neither generation nor the metro authority gives a depot one of its
    // own.
    const Building depot{};
    return FindFrontage(city, land, node, depot.lotWidth, depot.lotDepth, 0,
                        alongLine);
}

std::optional<DepotPlace> FindDepotPlace(const City& city, const LandMap& land, std::uint32_t line) {
    const CityNode& first =
        city.nodes[city.stations[city.lines.at(line).stations.front()].node.value];
    std::optional<DepotPlace> best;
    std::int64_t nearest = 0;
    for (const CityNode& at : city.nodes) {
        const std::int64_t distance = std::abs(static_cast<std::int64_t>(at.x) - first.x) +
                                      std::abs(static_cast<std::int64_t>(at.z) - first.z);
        if (!OnLineStreet(city, line, at.id) || (best && distance >= nearest)) {
            continue;
        }
        const std::optional<Frontage> found = DepotFrontageAt(city, land, line, at.id);
        if (found && DepotTrackFits(city, line, at.id, *found)) {
            best = DepotPlace{.node = at.id, .frontage = *found};
            nearest = distance;
        }
    }
    return best;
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

namespace {

// Lays the depot track of `line` into `depot` in `guideway` and `lines`
// (the city's own, or copies to try a plot), reading the rest of `city`.
void Lay(const City& city, Guideway& guideway, std::vector<TransitLine>& lines, std::uint32_t line,
         const Building& depot) {
    TransitLine& saved = lines.at(line);
    saved.fromDepot.clear();
    if (saved.cycle.empty()) {
        return;
    }
    // The frame: the first station's middle, and the way its up track leaves.
    const std::uint32_t platformNode = guideway.segments.at(saved.cycle.front().segment).from.node;
    const TrackPoint start = guideway.nodes.at(platformNode);
    const TrackPoint next = guideway.nodes.at(guideway.segments.at(saved.cycle.front().segment).to.node);
    Step along{(next.x > start.x) - (next.x < start.x), (next.z > start.z) - (next.z < start.z)};
    if ((along[0] != 0) == (along[1] != 0)) {
        return;  // The cycle does not leave the station along a street.
    }
    Step left{along[1], -along[0]};
    const CityNode& station = city.nodes.at(city.stations.at(saved.stations.front()).node.value);
    double ox = station.x * 1000.0;
    double oz = station.z * 1000.0;
    std::int32_t deck = start.y;
    // A line that turns may have its depot on another of its streets: then the
    // frame is that street's, at the depot's intersection, along the line's
    // outbound track there (the moves before its first reversal).
    const CityNode& entrance = city.nodes.at(depot.entrance.value);
    const auto acrossOf = [&](double x, double z) { return ((x - ox) * left[0]) + ((z - oz) * left[1]); };
    const bool onFirstStreet = std::abs(acrossOf(entrance.x * 1000.0, entrance.z * 1000.0)) <= 100.0;
    if (!onFirstStreet) {
        bool found = false;
        for (const TrackMove& move : saved.cycle) {
            const TrackSegment& piece = guideway.segments[move.segment];
            if (&move != saved.cycle.data() &&
                std::ranges::any_of(saved.stops, [&](const LineStop& stop) {
                    return stop.platform == kNoPlatform && stop.move < static_cast<std::uint32_t>(&move - saved.cycle.data());
                })) {
                break;  // Past the first reversal.
            }
            const TrackPoint& a = guideway.nodes[move.forward ? piece.from.node : piece.to.node];
            const TrackPoint& b = guideway.nodes[move.forward ? piece.to.node : piece.from.node];
            const Step d{(b.x > a.x) - (b.x < a.x), (b.z > a.z) - (b.z < a.z)};
            if (piece.metersPerMinute == kCurveMetersPerMinute || (d[0] != 0) == (d[1] != 0)) {
                continue;
            }
            const Step l{d[1], -d[0]};
            const double offset = ((entrance.x * 1000.0 - a.x) * l[0]) + ((entrance.z * 1000.0 - a.z) * l[1]);
            if (std::abs(offset - kTrackOffsetMm) <= 100.0) {
                along = d;
                left = l;
                ox = entrance.x * 1000.0;
                oz = entrance.z * 1000.0;
                deck = a.y;
                found = true;
                break;
            }
        }
        if (!found) {
            return;  // The depot stands on none of the line's outbound streets.
        }
    }
    const auto point = [&](double meters, double across) {
        return TrackPoint{.x = static_cast<std::int32_t>(std::lround(ox + (along[0] * meters) + (left[0] * across))),
                          .y = deck,
                          .z = static_cast<std::int32_t>(std::lround(oz + (along[1] * meters) + (left[1] * across)))};
    };
    // Where the depot stands, in the frame.
    const auto plot = PlotCenterMm(city, depot);
    const double corner = ((entrance.x * 1000.0 - ox) * along[0]) + ((entrance.z * 1000.0 - oz) * along[1]);
    const double offsetAlong = ((plot[0] - entrance.x * 1000.0) * along[0]) + ((plot[1] - entrance.z * 1000.0) * along[1]);
    const double offsetAcross = ((plot[0] - entrance.x * 1000.0) * left[0]) + ((plot[1] - entrance.z * 1000.0) * left[1]);
    const double at = corner + offsetAlong;
    const double alongSign = at < corner ? -1.0 : 1.0;
    const double acrossSign = offsetAcross < 0.0 ? -1.0 : 1.0;
    // A frontage lot's width runs along its street (task X, step X5b1), so
    // the half along the line is the lot's width half.
    const double half = depot.lotWidth * 500.0;
    const double lead = at + (alongSign * (half - kSidingInsetMm));
    // The one line's count, not everybody's timetable: this is asked for every
    // corner a depot might stand at.
    // REQ-273
    const std::uint32_t trains = std::max<std::uint32_t>(1, Timetable::TrainsFor(guideway, lines.at(line)));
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
    // The same with the ramps and the tunnel of the centre, which the way to the
    // first platform may lead through. REQ-314
    std::vector<std::uint32_t> upWay;
    const auto beside = [&](const TrackPoint& p) {
        const double across = ((p.x - ox) * left[0]) + ((p.z - oz) * left[1]);
        return std::abs(across + kTrackOffsetMm) <= 50.0;
    };
    for (std::uint32_t segment = 0; segment != guideway.segments.size(); ++segment) {
        const TrackSegment& piece = guideway.segments[segment];
        if (piece.metersPerMinute != kCurveMetersPerMinute && beside(guideway.nodes[piece.from.node]) &&
            beside(guideway.nodes[piece.to.node])) {
            upWay.push_back(segment);
            if (guideway.nodes[piece.from.node].y == deck && guideway.nodes[piece.to.node].y == deck) {
                upTrack.push_back(segment);
            }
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
                jointNode = SplitSegment(guideway, lines, segment, joint);
                upTrack.push_back(static_cast<std::uint32_t>(guideway.segments.size() - 1));  // Its second part.
                upWay.push_back(upTrack.back());
                break;
            }
        }
    }
    if (!jointNode && !onFirstStreet) {
        return;
    }
    if (!jointNode) {
        // Beside the line but on none of its level pieces: over a ramp, where no
        // track can branch off. REQ-314
        bool before = false;
        bool after = false;
        for (const TrackMove& move : saved.cycle) {
            const TrackPoint& p = guideway.nodes[guideway.segments[move.segment].from.node];
            if (std::abs(((p.x - ox) * left[0]) + ((p.z - oz) * left[1]) + kTrackOffsetMm) <= 50.0) {
                const double m = ((p.x - ox) * along[0]) + ((p.z - oz) * along[1]);
                before = before || m < junction;
                after = after || m > junction;
            }
        }
        if (before && after) {
            return;
        }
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
        upWay.push_back(extension.back());
    }
    // From the joint back along the outbound moves of the cycle that reach it,
    // to the first platform; or, past the end of the up track, each step the
    // piece from the current node that brings it nearer the station.
    std::vector<TrackMove> toPlatform;
    for (std::uint32_t move = 0; move < saved.cycle.size(); ++move) {
        const TrackSegment& piece = guideway.segments[saved.cycle[move].segment];
        if ((saved.cycle[move].forward ? piece.to.node : piece.from.node) == *jointNode) {
            for (std::uint32_t back = move + 1; back-- > 0;) {
                toPlatform.push_back(Reversed(saved.cycle[back]));
            }
            break;
        }
        if (std::ranges::any_of(saved.stops, [&](const LineStop& stop) {
                return stop.platform == kNoPlatform && stop.move == move;
            })) {
            break;
        }
    }
    if (toPlatform.empty() && !onFirstStreet) {
        return;
    }
    for (std::uint32_t current = toPlatform.empty() ? *jointNode : platformNode; current != platformNode;) {
        const TrackPoint& here = guideway.nodes[current];
        const double m = ((here.x - ox) * along[0]) + ((here.z - oz) * along[1]);
        std::optional<TrackMove> step;
        std::uint32_t reached = current;
        for (const std::uint32_t segment : upWay) {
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

}  // namespace

void LayDepotTrack(City& city, std::uint32_t line) {
    const TransitLine& saved = city.lines.at(line);
    const Building* depot = saved.depot.IsValid() ? city.FindBuilding(saved.depot) : nullptr;
    if (depot == nullptr) {
        city.lines.at(line).fromDepot.clear();
        return;
    }
    const Building copy = *depot;
    Lay(city, city.guideway, city.lines, line, copy);
}

bool DepotTrackFits(const City& city, std::uint32_t line, NodeId node,
                    const Frontage& frontage) {
    Guideway guideway = city.guideway;
    std::vector<TransitLine> lines = city.lines;
    // A depot raised now: the newest building at its intersection, on the
    // frontage its caller found for it (task X, step X7c3): a depot stands
    // on its frontage's lot, and there is no corner plot to fall back to.
    EntityId newest;
    for (const Building& building : city.buildings) {
        newest = std::max(newest, building.id);
    }
    const Building depot{.id = EntityId{newest.value + 1},
                         .entrance = node,
                         .floors = 1,
                         .frontage = frontage};
    Lay(city, guideway, lines, line, depot);
    return !lines.at(line).fromDepot.empty();
}

}  // namespace mechapunk::sim
