// The navigation debug lines (the City panel's "Navigation" box): what the
// robots' walks are made of, drawn over the scene by LabLines in main.cpp.
// Blue: the street graph RoutePlanner walks. Green: the walk of each robot
// drawn this frame (white for the selected one). Yellow: the open floor's
// ways out of its rooms, with a magenta cross at each spot they start from.
// Cyan: each platform's stairs. Orange: the way each metro line's trains
// run, its cycle of moves, with the run on into each tail where they turn
// (kTurnInMeters); violet: the trains' ways in and out of their depots;
// light grey, lower: every piece of track laid, where a train could ride.
// Nothing here changes what is drawn or simulated.

#include "CityView.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "CityViewInternal.hpp"

namespace mechapunk {
namespace {

constexpr vec3 kStreetLine{0.3F, 0.5F, 1.0F};
constexpr vec3 kWayLine{1.0F, 0.85F, 0.2F};
constexpr vec3 kSpotLine{1.0F, 0.2F, 0.9F};
constexpr vec3 kStairLine{0.2F, 0.9F, 1.0F};
// Lines a little over what they trace, so the ground does not cover them
// where they are not drawn through it.
constexpr vec3 kLift{0.0F, 0.05F * kS, 0.0F};
constexpr float kCrossMeters = 0.25F;
constexpr vec3 kTrainLine{1.0F, 0.35F, 0.0F};
constexpr vec3 kDepotLine{0.75F, 0.3F, 1.0F};
// Every piece of track, whether a timetable runs it or not: where a train
// could ride, switches, dead ends and depot sidings included.
constexpr vec3 kTrackLine{0.85F, 0.85F, 0.85F};
constexpr vec3 kTrackLift{0.0F, 0.6F * kS, 0.0F};
// Train paths at a car's floor over the rails, clear of the deck and rails.
constexpr vec3 kTrainLift{0.0F, 1.2F * kS, 0.0F};
// Train paths are sampled this often along curves.
constexpr double kTrainSampleMm = 2000.0;

// A pose on the guideway (meters) in the view.
vec3 TrackPoint(const sim::TrackPose& pose) {
    return vec3{static_cast<float>(pose.x), static_cast<float>(pose.y), static_cast<float>(pose.z)} * kS;
}

}  // namespace

void CityView::AddNavigationWalk(const Walk& walk, vec3 color) {
    for (std::size_t index = 1; index < walk.size(); ++index) {
        navLines_.push_back({.position = walk[index - 1].position + kLift, .color = color});
        navLines_.push_back({.position = walk[index].position + kLift, .color = color});
    }
}

void CityView::AddTrainPaths() {
    const sim::Guideway& guideway = city_.guideway;
    const auto path = [&](const std::vector<sim::TrackMove>& moves, vec3 color, vec3 lift) {
        for (const sim::TrackMove& move : moves) {
            const double length = static_cast<double>(guideway.segments.at(move.segment).lengthMm);
            const auto steps = static_cast<int>(std::max(1.0, std::ceil(length / kTrainSampleMm)));
            vec3 last = TrackPoint(sim::PoseAt(guideway, move, 0.0));
            for (int step = 1; step <= steps; ++step) {
                const vec3 next = TrackPoint(sim::PoseAt(guideway, move, length * step / steps));
                navLines_.push_back({.position = last + lift, .color = color});
                navLines_.push_back({.position = next + lift, .color = color});
                last = next;
            }
        }
    };
    std::vector<sim::TrackMove> every;
    for (std::uint32_t segment = 0; segment < guideway.segments.size(); ++segment) {
        every.push_back({.segment = segment, .forward = true});
    }
    path(every, kTrackLine, kTrackLift);
    for (const sim::TransitLine& line : city_.lines) {
        path(line.cycle, kTrainLine, kTrainLift);
        for (const auto& way : line.fromDepot) {
            path(way, kDepotLine, kTrainLift);
        }
        // Where its trains turn they run on past the crossover into the tail.
        for (const sim::LineStop& stop : line.stops) {
            if (stop.platform != sim::kNoPlatform || stop.move >= line.cycle.size()) {
                continue;
            }
            const sim::TrackMove move = line.cycle[stop.move];
            const sim::TrackPose end = sim::PoseAt(
                guideway, move, static_cast<double>(guideway.segments.at(move.segment).lengthMm));
            const vec3 from = TrackPoint(end);
            const vec3 to = from + (vec3{static_cast<float>(end.dx), static_cast<float>(end.dy),
                                         static_cast<float>(end.dz)} *
                                    static_cast<float>(sim::kTurnInMeters * kS));
            navLines_.push_back({.position = from + kTrainLift, .color = kTrainLine});
            navLines_.push_back({.position = to + kTrainLift, .color = kTrainLine});
        }
    }
}

void CityView::AddNavigation(sim::EntityId building, std::uint32_t floor) {
    const auto line = [&](vec3 from, vec3 to, vec3 color) {
        navLines_.push_back({.position = from + kLift, .color = color});
        navLines_.push_back({.position = to + kLift, .color = color});
    };
    for (const sim::CityEdge& edge : city_.edges) {
        line(NodePosition(edge.from), NodePosition(edge.to), kStreetLine);
    }
    AddTrainPaths();
    for (std::uint32_t platform = 0; platform < city_.guideway.platforms.size(); ++platform) {
        for (const float end : {-1.0F, 1.0F}) {
            const Stairs stairs = StairsOf(platform, end);
            line(stairs.bottom, stairs.top, kStairLine);
        }
    }
    if (!building.IsValid()) {
        return;
    }
    // The open floor's ways out: only their legs on that floor.
    const auto onFloor = [&](const WalkPoint& point) {
        return point.building == building && point.floor == floor;
    };
    const auto way = [&](const Walk& walk) {
        for (std::size_t index = 1; index < walk.size(); ++index) {
            if (onFloor(walk[index - 1]) && onFloor(walk[index])) {
                line(walk[index - 1].position, walk[index].position, kWayLine);
            }
        }
    };
    const float cross = kCrossMeters * kS;
    for (const auto& [room, ways] : roomWays_) {
        way(ways.fromDoor);
        for (const Walk& walk : ways.fromSpot) {
            way(walk);
            if (!walk.empty() && onFloor(walk.front())) {
                const vec3 spot = walk.front().position;
                line(spot - vec3{cross, 0.0F, 0.0F}, spot + vec3{cross, 0.0F, 0.0F}, kSpotLine);
                line(spot - vec3{0.0F, 0.0F, cross}, spot + vec3{0.0F, 0.0F, cross}, kSpotLine);
            }
        }
    }
}

}  // namespace mechapunk
