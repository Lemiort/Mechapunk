#pragma once

// Where a robot's right hand is in each moment of a clip, for what hangs from
// it: the crowds' poses are only on the graphics card.
// REQ-347

#include <span>
#include <string_view>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Animation.hpp"
#include "RobotMotion.hpp"

namespace mechapunk {

// Where a bag hangs: in the robot's fist.
inline constexpr std::string_view kRobotFist = "mixamorig:RightHandMiddle1";

// A joint's way through a clip, in the robot's own metres, at even steps from
// its beginning to its end; empty when the skeleton has no such joint.
[[nodiscard]] std::vector<glm::vec3> JointWay(const Skeleton& skeleton, const AnimationClip& clip, std::string_view joint);

// Where on the way it is at a time of a clip so long.
[[nodiscard]] glm::vec3 OnJointWay(std::span<const glm::vec3> way, float seconds, float clipSeconds);

// Where a robot at the origin, facing +z, has the bottom of the bag it carries: hanging from
// its fist, beside its leg; on the floor beside its seat while it sits, the
// place it sits at being `raised` over that floor.
[[nodiscard]] glm::vec3 BagPlace(RobotAct act, glm::vec3 fist, float raised = 0.0F);

}  // namespace mechapunk
