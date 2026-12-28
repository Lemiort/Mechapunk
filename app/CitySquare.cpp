// REQ-311
// The visitors of the central square in the city: their ways between the
// street and their seats and groups (SquareSpots.hpp), and their figures, which
// are always to be seen, as the square is under the open sky.

#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "CityView.hpp"
#include "CityViewInternal.hpp"
#include "RobotCast.hpp"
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

CityView::RoomWays CityView::SquareWays(const sim::Building& square) const {
    const SquareCorner corner =
        square.entrance == city_.centre->corners[2] ? SquareCorner::SouthWest : SquareCorner::SouthEast;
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

void CityView::SubmitSquareRobots(const WorldFrame& frame, const Selection& selection) {
    const RoomPlan* square = SquarePlan();
    if (square == nullptr) {
        return;
    }
    const glm::vec3 middle = SquareMiddle();
    for (const RobotFrame& robot : frame.robots) {
        if (robot.location != square->room || robot.activity == sim::RobotActivity::Walking) {
            continue;
        }
        const auto taken = spots_.Find(robot.id.value, square->room);
        if (!taken) {
            continue;
        }
        const Spot& spot = square->spots.at(*taken);
        const glm::vec3 origin = middle + (spot.position * kS);
        if (cast != nullptr) {
            cast->Add(robot.id.value, spot.pose == Pose::Sitting ? RobotAct::Sitting : RobotAct::Standing, origin,
                      spot.yawDegrees, kS, robot.id == selection.robot);
        }
        robotMarkers_.push_back(
            {.id = robot.id, .position = origin + glm::vec3{0.0F, 0.9F * kS, 0.0F}, .radius = 0.6F * kS});
    }
}

}  // namespace mechapunk
