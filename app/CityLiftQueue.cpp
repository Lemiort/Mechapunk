// REQ-362
// The places before the doors of a ride, in the world (LiftQueue.hpp).

#include "CityView.hpp"
#include "CityViewInternal.hpp"
#include "LiftQueue.hpp"

namespace mechapunk {

glm::vec3 CityView::LiftPlaceOf(std::uint64_t robot, const sim::RouteStep& step, const glm::vec3& doors) {
    const sim::Building* building = city_.FindBuilding(step.building);
    const auto shape = shapes_.find(step.building.value);
    if (building == nullptr || shape == shapes_.end()) {
        return doors;
    }
    const InteriorReplan& replan = ReplanOf(*building);
    const std::uint32_t floor = step.fromFloor;
    // Only the open building is read with its furniture, and only there is
    // anybody seen to wait.
    if (floor >= replan.floorRead.size() || replan.reads.at(replan.floorRead.at(floor)).pieces.empty()) {
        return doors;
    }
    // Nobody stands closer than in a full room (REQ-358).
    constexpr float kApart = 0.4F * kS;
    return liftQueue_.Take(step.building, floor, step.car, robot, doors, kApart, [&] {
        std::vector<glm::vec3> places = LiftWaitPlaces(replan.reads.at(replan.floorRead.at(floor)), floor, step.car);
        for (glm::vec3& place : places) {
            place = ToWorld(shape->second, floor, place);
        }
        return places;
    });
}

}  // namespace mechapunk
