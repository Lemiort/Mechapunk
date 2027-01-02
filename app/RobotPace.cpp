// REQ-363
// See RobotPace.hpp.

#include "RobotPace.hpp"

#include <algorithm>

namespace mechapunk {

void RobotPace::NewPicture(double tick, sim::EntityId open, std::uint32_t floor) {
    // Who is inside depends on what is open.
    if (open != open_ || floor != floor_) {
        seen_.clear();
    }
    const double passed = tick - tick_;
    // The faster the city runs, the fewer pictures a robot is carried for.
    period_ = passed > 0.0 ? std::clamp<std::uint64_t>(static_cast<std::uint64_t>(std::min(kCarried / passed, 1e3)), 1, kPictures)
                           : kPictures;
    tick_ = tick;
    open_ = open;
    floor_ = floor;
    ++picture_;
}

const RobotPace::Seen* RobotPace::Recall(sim::EntityId robot) const {
    const auto found = seen_.find(robot.value);
    if (found == seen_.end() || tick_ < found->second.tick || tick_ - found->second.tick > kCarried) {
        return nullptr;
    }
    return &found->second;
}

void RobotPace::Note(sim::EntityId robot, const RobotPlacement* placed, bool steady, double since) {
    if (placed != nullptr && !steady) {
        seen_.erase(robot.value);
        return;
    }
    Seen next{.tick = tick_, .gone = placed == nullptr, .since = since};
    if (placed != nullptr) {
        next.placed = *placed;
        // From where it was a moment ago, which holds for one a train carries
        // too; on first sight, from its walk.
        const Seen* before = Recall(robot);
        if (before != nullptr && !before->gone && tick_ > before->tick) {
            next.velocity = (placed->position - before->placed.position) / static_cast<float>(tick_ - before->tick);
        } else if (before != nullptr && !before->gone) {
            next.velocity = before->velocity;
        } else {
            next.velocity = placed->direction * placed->speed;
        }
    }
    seen_.insert_or_assign(robot.value, next);
}

RobotPlacement RobotPace::Carried(const Seen& seen) const {
    RobotPlacement placed = seen.placed;
    placed.position += seen.velocity * static_cast<float>(tick_ - seen.tick);
    return placed;
}

const TrainPose& RobotPace::Train(std::uint32_t line, std::uint32_t run, double tick, const std::function<TrainPose()>& pose) {
    if (tick != trainsAt_) {
        trains_.clear();
        trainsAt_ = tick;
    }
    const auto [found, added] = trains_.try_emplace((std::uint64_t{line} << 32U) | run);
    if (added) {
        found->second = pose();
    }
    return found->second;
}

}  // namespace mechapunk
