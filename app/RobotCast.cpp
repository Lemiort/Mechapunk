// REQ-282
#include "RobotCast.hpp"

#include <cmath>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "MeshInstanceRenderer.hpp"
#include "RobotPictures.hpp"
#include "RobotStore.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk {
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
        uniforms_.clear();
        directory_ = std::move(directory);
    }
    drawn_.clear();
    selected_.clear();
}

void RobotCast::Add(std::uint64_t id, RobotAct act, glm::vec3 position,
                    float yawDegrees, float scale, bool selected, bool uniform) {
    if (store_ == nullptr || store_->Crowds() == nullptr ||
        directory_ == nullptr) {
        return;
    }
    auto& looks = uniform ? uniforms_ : looks_;
    auto found = looks.find(id);
    if (found == looks.end()) {
        const auto info = directory_->find(id);
        if (info == directory_->end()) {
            return;
        }
        const auto& worn = info->second.worn;
        found = looks.emplace(id, uniform ? store_->Looks()->LookOf(sim::InCourierUniform(worn))
                                          : store_->Looks()->LookOf(worn))
                    .first;
    }
    const auto clip = store_->ClipIndex(RobotClipName(act));
    if (found->second.empty() || !clip) {
        return;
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
    drawn_.push_back({.id = id,
                      .look = found->second,
                      .place = position + (forward * (RobotClipShift(act) * scale)),
                      .heading = heading,
                      .clip = static_cast<std::uint32_t>(*clip),
                      .clipSeconds = seconds,
                      .scale = scale});
    if (selected) {
        selected_.push_back(drawn_.back());
    }
}

std::vector<InstanceGroupCommand> RobotCast::Outlined() const {
    if (store_ == nullptr || store_->Crowds() == nullptr) {
        return {};
    }
    return store_->Crowds()->Outlined();
}

void RobotCast::Submit(RenderQueue& queue, const Camera& camera, const ShadowReach& reach) {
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
    store_->Pictures()->Update(heights_);
    for (std::vector<RobotToDraw>* robots : {&drawn_, &selected_}) {
        for (RobotToDraw& robot : *robots) {
            const glm::vec3 center = robot.place + (robot.scale * view.sphereCenter);
            const glm::vec3 radius{robot.scale * view.sphereRadius};
            robot.needed = reach.Needs({.min = center - radius, .max = center + radius});
        }
    }
    crowds.Update(drawn_, cameraPosition, pixelsPerUnit);
    crowds.UpdateOutlined(selected_, cameraPosition, pixelsPerUnit);
    crowds.Submit(queue);
}

}  // namespace mechapunk
