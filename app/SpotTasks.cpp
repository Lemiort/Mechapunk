// REQ-366 REQ-367
// See SpotTasks.hpp.
#include "SpotTasks.hpp"

#include <cmath>

#include <glm/trigonometric.hpp>

namespace mechapunk {
namespace {

RobotTask TaskAt(Ornament ornament, Pose pose) {
    if (pose == Pose::Sitting) {
        return ornament == Ornament::Desk                                                  ? RobotTask::Desk
               : ornament == Ornament::CafeTable || ornament == Ornament::BarCounter ? RobotTask::Table
                                                                                      : RobotTask::None;
    }
    switch (ornament) {
        case Ornament::Machine:
            return RobotTask::Machine;
        case Ornament::Workbench:
            return RobotTask::Bench;
        case Ornament::ShopCounter:
        case Ornament::BarCounter:
        case Ornament::FoodCounter:
            return RobotTask::Counter;
        case Ornament::Bed:
        case Ornament::BedSingle:
        case Ornament::HospitalBed:
            return RobotTask::Bed;
        case Ornament::ArcadeCabinet:
            return RobotTask::Arcade;
        case Ornament::ShopShelf:
            return RobotTask::Shelf;
        default:
            return RobotTask::None;
    }
}

}  // namespace

void FindTasks(std::span<Spot> spots, std::span<const KitPiece* const> furniture) {
    for (Spot& spot : spots) {
        if (spot.pose == Pose::Lying) {
            continue;
        }
        const float yaw = glm::radians(spot.yawDegrees);
        for (float ahead = 0.3F; ahead < 0.85F && spot.task == RobotTask::None; ahead += 0.1F) {
            const float x = spot.position.x + (std::sin(yaw) * ahead);
            const float z = spot.position.z + (std::cos(yaw) * ahead);
            for (const KitPiece* piece : furniture) {
                const RobotTask task = TaskAt(piece->ornament, spot.pose);
                const float front = glm::radians(static_cast<float>(piece->facing % 4U) * 90.0F);
                if (task == RobotTask::Desk && std::cos(yaw - front) > -0.5F) {
                    continue;  // A visitor's chair.
                }
                if (task != RobotTask::None && x >= piece->minimum.x && x <= piece->maximum.x && z >= piece->minimum.z &&
                    z <= piece->maximum.z) {
                    spot.task = task;
                    break;
                }
            }
        }
    }
}

}  // namespace mechapunk
