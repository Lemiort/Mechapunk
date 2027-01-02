// REQ-347
#include "RobotHand.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/matrix.hpp>

namespace mechapunk {
namespace {

constexpr float kStepSeconds = 1.0F / 30.0F;
// The bag's height to its handle (Props.cpp), and half its width.
constexpr float kBagDrop = 0.46F;
constexpr float kBagAside = 0.07F;

}  // namespace

std::vector<glm::vec3> JointWay(const Skeleton& skeleton, const AnimationClip& clip, std::string_view joint) {
    const auto found = std::ranges::find_if(skeleton.joints, [&](const SkinJoint& each) { return skeleton.nodes[each.node].name == joint; });
    if (found == skeleton.joints.end()) {
        return {};
    }
    const auto index = static_cast<std::size_t>(found - skeleton.joints.begin());
    const glm::vec4 bound = glm::inverse(found->inverseBind) * glm::vec4{0.0F, 0.0F, 0.0F, 1.0F};
    const int steps = std::max(1, static_cast<int>(std::ceil(clip.durationSeconds / kStepSeconds)));
    std::vector<glm::vec3> way;
    for (int step = 0; step <= steps; ++step) {
        const float seconds = clip.durationSeconds * static_cast<float>(step) / static_cast<float>(steps);
        way.emplace_back(ComputeJointMatrices(skeleton, SampleClip(skeleton, clip, seconds))[index] * bound);
    }
    return way;
}

glm::vec3 OnJointWay(std::span<const glm::vec3> way, float seconds, float clipSeconds) {
    if (way.empty()) {
        return {};
    }
    const float part = clipSeconds > 0.0F ? std::clamp(seconds / clipSeconds, 0.0F, 1.0F) : 0.0F;
    const float at = part * static_cast<float>(way.size() - 1);
    const auto from = static_cast<std::size_t>(at);
    return glm::mix(way[from], way[std::min(from + 1, way.size() - 1)], at - static_cast<float>(from));
}

glm::vec3 BagPlace(RobotAct act, glm::vec3 fist, float raised) {
    if (act == RobotAct::Sitting || act == RobotAct::TalkingSeated || act == RobotAct::Typing) {
        return {-0.42F, -raised, 0.1F - RobotClipShift(act)};
    }
    return fist - glm::vec3{kBagAside, kBagDrop, 0.0F};
}

}  // namespace mechapunk
