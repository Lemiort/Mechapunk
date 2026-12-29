// REQ-277
#include "RobotCrowds.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <ranges>
#include <stdexcept>
#include <utility>

#include <glm/geometric.hpp>

namespace mechapunk {
namespace {

// A quaternion's components are int16, where this is 1.
constexpr float kQuaternionOne = 32767.0F;

constexpr std::array<std::string_view, 13> kAccessories{
    "Cat-ear headset", "Chest harness",    "Detective fedora",
    "Diva feather pin", "Glow choker",     "LED mask",
    "Neon kasa hat",    "Neon visor",      "Opera gloves",
    "Street beanie",    "Thigh holster",   "Body_LeftHand",
    "Body_RightHand"};

constexpr std::array<std::string_view, 5> kSmallGarments{
    "Detective belt", "Detective tie", "Diva brooch", "Monk rope belt",
    "Utility belt"};

GroupInstance Instance(const RobotToDraw& robot, float scale) {
    const float half = 0.5F * robot.heading;
    return {.position = robot.place,
            .scale = scale,
            .rotation = {0,
                         static_cast<std::int16_t>(
                             std::lround(std::sin(half) * kQuaternionOne)),
                         0,
                         static_cast<std::int16_t>(
                             std::lround(std::cos(half) * kQuaternionOne))},
            .clip = robot.clip,
            .startSeconds = robot.clipSeconds};
}

}  // namespace

RobotPartTier RobotPartTierOf(std::string_view design) {
    if (design.starts_with("Body_Torso")) {
        return RobotPartTier::Chest;
    }
    if (design.starts_with("Body_Ears") || design.starts_with("Body_Jaw") ||
        std::ranges::find(kSmallGarments, design) != kSmallGarments.end()) {
        return RobotPartTier::Small;
    }
    // The hands come in one design per style.
    if (std::ranges::any_of(kAccessories, [design](std::string_view name) {
            return design == name ||
                   (name.starts_with("Body_") && design.starts_with(name));
        })) {
        return RobotPartTier::Extremity;
    }
    return RobotPartTier::Body;
}

std::size_t SharedFitOf(std::string_view part, std::span<const std::string> fits) {
    const std::string_view wanted = part == "NetrunnerBodysuit"  ? "Standard_underStreetSneakers_underTechwearTrousers"
                                    : part == "TechwearTrousers" ? "Standard"
                                                                 : "";
    const auto found = std::ranges::find(fits, wanted);
    return found == fits.end() ? 0 : static_cast<std::size_t>(found - fits.begin());
}

bool RobotPartDrawn(RobotPartTier tier, float heightPixels) {
    switch (tier) {
        case RobotPartTier::Chest:
            return true;
        case RobotPartTier::Body:
            return heightPixels >= kRobotBodyPixels;
        case RobotPartTier::Extremity:
            return heightPixels >= kRobotExtremityPixels;
        case RobotPartTier::Small:
            return heightPixels >= kRobotSmallPixels;
    }
    return true;
}

float RobotHeightPixels(const RobotView& view, const glm::vec3& place) {
    const float distance =
        glm::length(place + view.scale * view.sphereCenter -
                    view.cameraPosition) -
        view.scale * view.sphereRadius;
    if (distance <= 0.0F) {
        return std::numeric_limits<float>::max();
    }
    return view.scale * view.boundsHeight * view.pixelsPerUnit / distance;
}

RobotCrowdLists::RobotCrowdLists(std::span<const RobotPartShape> parts)
    : parts_(parts.begin(), parts.end()) {
    std::size_t crowds = 0;
    for (const RobotPartShape& part : parts_) {
        firstCrowd_.push_back(crowds);
        crowds += part.fitCount;
    }
    lists_.resize(crowds);
}

std::size_t RobotCrowdLists::CrowdOf(const RobotPiece& piece) const {
    if (piece.fit >= parts_.at(piece.part).fitCount) {
        throw std::out_of_range("The robot part has no such fit");
    }
    return firstCrowd_[piece.part] + piece.fit;
}

void RobotCrowdLists::Fill(std::span<const RobotToDraw> robots,
                           const RobotView& view) {
    for (std::vector<GroupInstance>& list : lists_) {
        list.clear();
    }
    needed_.assign(lists_.size(), false);
    order_.resize(robots.size());
    std::iota(order_.begin(), order_.end(), std::size_t{0});
    const auto byId = [robots](std::size_t index) { return robots[index].id; };
    if (!std::ranges::is_sorted(robots, {}, &RobotToDraw::id)) {
        std::ranges::sort(order_, {}, byId);
    }
    for (const std::size_t index : order_) {
        const RobotToDraw& robot = robots[index];
        RobotView sized = view;
        sized.scale *= robot.scale;
        const float height = RobotHeightPixels(sized, robot.place);
        const GroupInstance instance = Instance(robot, sized.scale);
        for (const RobotPiece& piece : robot.look) {
            const RobotPartTier tier = parts_[piece.part].tier;
            // Chests stay: a dot is chosen by its number in the chests' crowd.
            const bool shares = height < kRobotOwnFitPixels && tier != RobotPartTier::Chest;
            const std::size_t own = CrowdOf(piece);
            const std::size_t crowd = shares ? firstCrowd_[piece.part] + parts_[piece.part].sharedFit : own;
            if ((robot.needed || tier == RobotPartTier::Chest) && RobotPartDrawn(tier, height)) {
                lists_[crowd].push_back(instance);
                needed_[crowd] = needed_[crowd] || robot.needed;
            }
        }
    }
    for (std::size_t crowd = 0; crowd < lists_.size(); ++crowd) {
        if (!needed_[crowd]) {
            lists_[crowd].clear();
        }
    }
}

RobotCrowds::RobotCrowds(std::shared_ptr<Material> material, ModelData standIn,
                         const AnimationSet& animations)
    : material_(material) {
    standIn_ = std::make_unique<Mesh>(
        gsl_lite::not_null<std::shared_ptr<Material>>(std::move(material)),
        std::move(standIn));
    clips_ = std::make_unique<BakedClips>(animations, *standIn_);
}

void RobotCrowds::Add(RobotCrowdPart part) {
    shapes_.push_back({part.tier, part.fits.size(), part.sharedFit});
    for (ModelData& fit : part.fits) {
        meshes_.push_back(std::make_unique<Mesh>(
            gsl_lite::not_null<std::shared_ptr<Material>>(part.material),
            std::move(fit)));
        const std::array<std::shared_ptr<const Material>, 1> materials{
            part.material};
        groups_.emplace_back(*meshes_.back(), materials, *clips_);
    }
    lists_.reset();
    outlinedLists_.reset();
}

RobotView RobotCrowds::ViewFrom(const glm::vec3& cameraPosition,
                                float pixelsPerUnit, float scale) const {
    const InstanceGroup& shared = groups_.front();
    return {.cameraPosition = cameraPosition,
            .pixelsPerUnit = pixelsPerUnit,
            .sphereCenter = shared.GetSphereCenter(),
            .sphereRadius = shared.GetSphereRadius(),
            .boundsHeight = shared.GetBoundsHeight(),
            .scale = scale};
}

void RobotCrowds::Update(std::span<const RobotToDraw> robots,
                         const glm::vec3& cameraPosition,
                         float pixelsPerUnit, float scale) {
    if (groups_.empty()) {
        return;
    }
    if (!lists_) {
        lists_ = std::make_unique<RobotCrowdLists>(shapes_);
    }
    lists_->Fill(robots, ViewFrom(cameraPosition, pixelsPerUnit, scale));
    for (std::size_t crowd = 0; crowd < groups_.size(); ++crowd) {
        groups_[crowd].Update(lists_->List(crowd));
    }
}

void RobotCrowds::UpdateOutlined(std::span<const RobotToDraw> robots,
                                 const glm::vec3& cameraPosition,
                                 float pixelsPerUnit, float scale) {
    if (groups_.empty()) {
        return;
    }
    if (!outlinedLists_) {
        outlinedLists_ = std::make_unique<RobotCrowdLists>(shapes_);
    }
    outlinedLists_->Fill(robots,
                         ViewFrom(cameraPosition, pixelsPerUnit, scale));
    for (std::size_t crowd = 0; crowd < groups_.size(); ++crowd) {
        const std::span<const GroupInstance> list =
            outlinedLists_->List(crowd);
        auto found = outlined_.find(crowd);
        if (found == outlined_.end()) {
            if (list.empty()) {
                continue;
            }
            found = outlined_
                        .try_emplace(crowd, *meshes_[crowd],
                                     std::array{material_},
                                     *clips_)
                        .first;
        }
        // One that had the robot selected before is emptied.
        found->second.Update(list);
    }
}

void RobotCrowds::Submit(RenderQueue& queue) const {
    // Each instance carries its own time in the clip.
    for (const InstanceGroup& group : groups_) {
        if (group.GetInstanceCount() > 0) {
            queue.SubmitInstances(group, 0.0F);
        }
    }
}

std::vector<InstanceGroupCommand> RobotCrowds::Outlined() const {
    std::vector<InstanceGroupCommand> crowds;
    for (const InstanceGroup& group : outlined_ | std::views::values) {
        if (group.GetInstanceCount() > 0) {
            crowds.push_back({.group = group, .seconds = 0.0F});
        }
    }
    return crowds;
}

}  // namespace mechapunk
