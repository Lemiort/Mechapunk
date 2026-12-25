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
    if (!paused_) {
        // One not drawn in the picture before has no step to take.
        gait.step = gait.picture + 1 == picture_
                        ? glm::distance(position, gait.place) / scale
                        : 0.0F;
        gait.walked += gait.step;
    }
    gait.place = position;
    gait.picture = picture_;
    const float seconds = RobotClipTime(
        act, id,
        {.walked = gait.walked,
         .metresPerPicture = gait.step,
         .seconds = seconds_,
         .clipSeconds = store_->ClipSeconds()[*clip],
         .stride = store_->WalkStride()});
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
    crowds.Submit(queue);
    for (const RobotToDraw& robot : selected_) {
        crowds.SubmitHighlighted(queue, robot);
    }
}

}  // namespace mechapunk
