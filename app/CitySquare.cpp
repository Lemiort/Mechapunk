// REQ-311
// The visitors of the central square in the city: their ways between the
// street and their seats and groups (SquareSpots.hpp), and their figures, which
// are always to be seen, as the square is under the open sky.

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "CityView.hpp"
#include "CityViewInternal.hpp"
#include "RobotCast.hpp"
#include "SquareCrowd.hpp"
#include "SquareSpots.hpp"

namespace mechapunk {

glm::vec3 CityView::SquareMiddle() const {
    return (NodePosition(city_.centre->corners[0]) + NodePosition(city_.centre->corners[3])) * 0.5F;
}

const RoomPlan* CityView::SquarePlan() {
    const sim::Building* square = city_.centre ? city_.FindBuilding(city_.centre->square) : nullptr;
    if (square == nullptr) {
        return nullptr;
    }
    if (squarePlan_.room != square->rooms.front().id) {
        squarePlan_ = {.room = square->rooms.front().id};
        for (const SquareSpot& spot : SquareSpots()) {
            squarePlan_.spots.push_back({.position = spot.position,
                                         .yawDegrees = spot.yawDegrees,
                                         .pose = spot.seated ? Pose::Sitting : Pose::Standing,
                                         .item = {},
                                         .approach = {}});
        }
    }
    return &squarePlan_;
}

SquareCorner CityView::CornerOf(const sim::Building& square) const {
    return square.entrance == city_.centre->corners[2] ? SquareCorner::SouthWest : SquareCorner::SouthEast;
}

void CityView::GatherCrowd(const WorldFrame& frame, std::span<const RobotFrame* const> near, double renderTick) {
    const RoomPlan* square = SquarePlan();
    if (square == nullptr) {
        return;
    }
    std::vector<SquareGuest> guests;
    std::vector<SquareLeaver> leavers;
    for (const RobotFrame* at : near) {
        const RobotFrame& robot = *at;
        if (robot.location != square->room) {
            continue;
        }
        if (robot.activity == sim::RobotActivity::Walking) {
            leavers.push_back({.id = robot.id.value, .leftAt = static_cast<double>(robot.departedAt)});
        } else if (const auto spot = spots_.Find(robot.id.value, square->room)) {
            guests.push_back({.id = robot.id.value, .spot = *spot, .leavesAt = static_cast<double>(robot.nextActionAt)});
        }
    }
    std::optional<SquareMusic> music;
    if (frame.performance) {
        music = {.performer = frame.performance->performer.value,
                 .startedAt = static_cast<double>(frame.performance->startedAt)};
    }
    crowd_.Update(guests, leavers, music, CornerOf(*city_.FindBuilding(city_.centre->square)), renderTick);
}

CityView::RoomWays CityView::SquareWays(const sim::Building& square) const {
    const SquareCorner corner = CornerOf(square);
    const glm::vec3 middle = SquareMiddle();
    RoomWays ways;
    for (std::size_t spot = 0; spot < SquareSpots().size(); ++spot) {
        Walk walk;
        for (const glm::vec3& point : SquareWay(spot, corner)) {
            walk.push_back({.position = middle + (point * kS), .spread = 0.0F, .building = {}, .floor = 0});
        }
        ways.fromSpot.push_back(std::move(walk));
    }
    return ways;
}

void CityView::SubmitSquareRobots(std::span<const RobotFrame* const> near, double renderTick, const Selection& selection) {
    const RoomPlan* square = SquarePlan();
    if (square == nullptr) {
        return;
    }
    const glm::vec3 middle = SquareMiddle();
    for (const RobotFrame* at : near) {
        const RobotFrame& robot = *at;
        if (robot.location != square->room || robot.activity == sim::RobotActivity::Walking) {
            continue;
        }
        const std::optional<SquareFigure> figure = crowd_.Where(robot.id.value, renderTick);
        if (!figure) {
            continue;
        }
        const glm::vec3 origin = middle + (figure->position * kS);
        if (cast != nullptr) {
            const RobotAct act = figure->walking ? RobotAct::Walking
                                 : figure->seated ? RobotAct::Sitting
                                                  : RobotAct::Standing;
            // REQ-368: who plays music there does nothing else.
            RobotOutfit outfit = OutfitOf(robot);
            outfit.task = act == RobotAct::Standing && !figure->performs ? RobotTask::Idle : RobotTask::None;
            outfit.leavesAt = static_cast<double>(robot.nextActionAt);
            cast->Add(robot.id.value, act, origin, figure->yawDegrees, kS, robot.id == selection.robot, outfit);
        }
        robotMarkers_.push_back(
            {.id = robot.id, .position = origin + glm::vec3{0.0F, 0.9F * kS, 0.0F}, .radius = 0.6F * kS});
    }
}

}  // namespace mechapunk
