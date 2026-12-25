// REQ-282
#include "RobotCast.hpp"

#include <cmath>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "RobotStore.hpp"

namespace mechapunk {
namespace {

constexpr float kSelectedScale = 1.2F;

}  // namespace

void RobotCast::Begin(float frameSeconds, bool paused,
                      std::shared_ptr<const RobotDirectory> directory) {
    // A paused city keeps its clock and every walker's step, so nobody moves.
    paused_ = paused;
    frameSeconds_ = frameSeconds;
    if (!paused) {
        seconds_ += frameSeconds;
    }
    ++picture_;
    if (directory != directory_) {
        looks_.clear();
        directory_ = std::move(directory);
    }
    drawn_.clear();
    selected_.clear();
}

bool RobotCast::Add(std::uint64_t id, RobotAct act, glm::vec3 position,
                    float yawDegrees, float scale, bool selected) {
    if (store_ == nullptr || store_->Crowds() == nullptr ||
        directory_ == nullptr) {
        return false;
    }
    auto found = looks_.find(id);
    if (found == looks_.end()) {
        const auto info = directory_->find(id);
        if (info == directory_->end()) {
            return false;
        }
        found =
            looks_.emplace(id, store_->Looks()->LookOf(info->second.worn))
                .first;
    }
    const auto clip = store_->ClipIndex(RobotClipName(act));
    if (found->second.empty() || !clip) {
        return false;
    }
    if (selected) {
        scale *= kSelectedScale;
    }
    const float heading = glm::radians(yawDegrees);
    const glm::vec3 forward{std::sin(heading), 0.0F, std::cos(heading)};
    Gait& gait = gaits_[id];
    const float clipSeconds = store_->ClipSeconds()[*clip];
    // One not drawn in the picture before has no step to take.
    if (!paused_ && act == RobotAct::Walking &&
        gait.picture + 1 == picture_) {
        gait.rounds += RobotWalkRounds(
            glm::distance(position, gait.place) / scale, store_->WalkStride(),
            frameSeconds_, clipSeconds);
    }
    gait.place = position;
    gait.picture = picture_;
    const float seconds = RobotClipTime(
        act, id,
        {.rounds = gait.rounds,
         .seconds = seconds_,
         .clipSeconds = clipSeconds});
    (selected ? selected_ : drawn_)
        .push_back({.id = id,
                    .look = found->second,
                    .place = position +
                             (forward * (RobotClipShift(act) * scale)),
                    .heading = heading,
                    .clip = static_cast<std::uint32_t>(*clip),
                    .clipSeconds = seconds,
                    .scale = scale});
    return true;
}

void RobotCast::Submit(RenderQueue& queue, const glm::vec3& cameraPosition,
                       float pixelsPerUnit) {
    if (store_ == nullptr || store_->Crowds() == nullptr) {
        return;
    }
    RobotCrowds& crowds = *store_->Crowds();
    crowds.Update(drawn_, cameraPosition, pixelsPerUnit);
    crowds.UpdateHighlighted(selected_, cameraPosition, pixelsPerUnit);
    crowds.Submit(queue);
}

}  // namespace mechapunk
