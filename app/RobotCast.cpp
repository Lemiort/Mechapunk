// REQ-282
#include "RobotCast.hpp"

#include <cmath>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "MeshInstanceRenderer.hpp"
#include "RobotPictures.hpp"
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

void RobotCast::Submit(RenderQueue& queue, const Camera& camera) {
    if (store_ == nullptr || store_->Crowds() == nullptr ||
        store_->Crowds()->CrowdCount() == 0) {
        return;
    }
    RobotCrowds& crowds = *store_->Crowds();
    const glm::vec3& cameraPosition = camera.GetPos();
    const float pixelsPerUnit =
        LodSettings::FromCamera(camera, 1.0F).pixelsPerUnit;
    // REQ-283
    const RobotView view = crowds.ViewFrom(cameraPosition, pixelsPerUnit);
    const glm::mat4 viewProjection = camera.GetViewProjectionMatrix();
    heights_.assign(store_->PartCount(), 0.0F);
    TallestWearers(drawn_, view, viewProjection, heights_);
    TallestWearers(selected_, view, viewProjection, heights_);
    store_->Pictures()->Update(heights_);
    crowds.Update(drawn_, cameraPosition, pixelsPerUnit);
    crowds.UpdateHighlighted(selected_, cameraPosition, pixelsPerUnit);
    crowds.Submit(queue);
}

}  // namespace mechapunk
