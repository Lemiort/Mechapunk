// The navigation debug lines (the City panel's "Navigation" box): what the
// robots' walks are made of, drawn over the scene by LabLines in main.cpp.
// Blue: the street graph RoutePlanner walks. Green: the walk of each robot
// drawn this frame (white for the selected one). Yellow: the open floor's
// ways out of its rooms, with a magenta cross at each spot they start from.
// Cyan: each platform's stairs. Nothing here changes what is drawn or
// simulated.

#include "CityView.hpp"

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

}  // namespace

void CityView::AddNavigationWalk(const Walk& walk, vec3 color) {
    for (std::size_t index = 1; index < walk.size(); ++index) {
        navLines_.push_back({.position = walk[index - 1].position + kLift, .color = color});
        navLines_.push_back({.position = walk[index].position + kLift, .color = color});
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
